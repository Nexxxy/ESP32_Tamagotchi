// Tests: Laden und Normalisieren der Konfiguration (YAML-Leser, normalize, alte Schluessel,
// Migration der alten Schwierigkeit und der Einmalkosten je Haeufchen, Uhrzeiten). Dieselben Faelle prueft der Node-Test der
// Seite (tools/html-helper/pflege_sim.test.js) fuer normalize() im JS: Seite und
// pflege_sim.exe muessen eine Datei gleich lesen.

#include <algorithm>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "tools/sim/config.h"
#include "tools/sim/sim.h"
#include "tools/sim/test_util.h"
#include "tools/sim/yaml.h"

namespace tama {
namespace test {

namespace {

const char* const kStages[] = {"baby", "kind", "jugend", "erwachsen", "alt"};

// Standardwerte als Eingabe-Baum wie Y.parse(configToYaml(defaults())).data im JS
// (Uhrzeiten als "HH:MM").
Value defaultData() {
    const SimConfig d;
    Value v = sim::configToValue(d);
    for (int i = 0; i < schema::kParamCount; i++) {
        const schema::Param& e = schema::kParams[i];
        if (e.type == schema::Type::Time) v.setPath(e.path, Value::string(sim::hhmm(sim::getNum(d, e.path))));
    }
    return v;
}

// Kopie ohne die Pfade in drop (ganze Unterbaeume).
Value without(const Value& o, const std::set<std::string>& drop, const std::string& prefix = "") {
    if (!o.isObj()) return o;
    Value out = Value::object();
    for (const std::string& k : o.keys()) {
        const std::string path = prefix.empty() ? k : prefix + "." + k;
        if (drop.count(path)) continue;
        out.set(k, without(*o.get(k), drop, path));
    }
    return out;
}

// Kleine Rechnung (10 Laeufe) mit der Konfiguration: Laeufe des Profils Normal.
double smallRunCount(const SimConfig& cfg) {
    SimConfig c = cfg;
    sim::setNum(c, "simulation.laeufe", 10);
    sim::JobOptions opt;
    opt.traces = false;
    const sim::JobResult r = sim::runJob(c, opt);
    if (r.levels.empty()) return -1;
    return r.levels[0].profiles[1].summary.get("runs")->asNum();
}

void testYamlBasics() {
    sim::LoadResult a = sim::configFromYaml("");
    check(a.errors.empty() && a.warnings.empty() && a.empty, "leere YAML-Datei");
    check(cfgJson(a.cfg) == cfgJson(SimConfig{}), "leere Datei: Standardwerte");
    yaml::ParseResult y = yaml::parse("a:\n\t b: 1\n- x\nc: [1]\n");
    check(y.errors.size() == 3, "YAML-Fehler: Tab, Liste, Flow");
    // Standardwerte -> Eingabe-Baum -> normalize == Standardwerte, ohne Meldungen
    sim::LoadResult r = sim::configFromValue(defaultData());
    check(r.errors.empty() && r.warnings.empty(), "Standardwerte: Meldungen " + join(r.warnings));
    check(cfgJson(r.cfg) == cfgJson(SimConfig{}), "Standardwerte: Roundtrip");
}

void testNormalize() {
    const sim::LoadResult r = sim::configFromYaml(
        "version: 1\n"
        "simulation:\n"
        "  laeufe: 9999        # zu gross\n"
        "  start_uhrzeit: \"7:40\"\n"
        "schwierigkeit:\n"
        "  stufe: Ultra\n"
        "  schwer:\n"
        "    abbau: 112        # Schritt 5\n"
        "tagesabschnitte:\n"
        "  mittag_ab: \"06:00\"\n"
        "zeitaufwand:\n"
        "  fuettern: \"2,5\"\n"
        "quatsch: 1\n"
        "profile:\n"
        "  aktiv:\n"
        "    name: \"Lisa\"\n"
        "    extra: 3\n");
    check(r.errors.empty(), "keine Fehler");
    check(r.cfg.sim.simulation.laeufe == 500, "laeufe geklemmt auf 500");
    check(r.cfg.bal.schwierigkeit.schwer.abbau == 110, "schwer.abbau auf 110 gerundet");
    check(r.cfg.bal.schwierigkeit.stufe == 2, "Stufe als Wort");
    check(r.cfg.sim.simulation.start_uhrzeit == 7 * 60 + 45, "7:40 auf 07:45 gerundet");
    check(r.cfg.sim.zeitaufwand.fuettern == 2.5, "\"2,5\" als 2.5");
    check(getText(r.cfg, "profile.aktiv.name") == "Lisa", "Profilname");
    check(r.cfg.sim.tagesabschnitte.mittag_ab >= r.cfg.sim.tagesabschnitte.schule_ab, "Ordnung nicht erzwungen");
    const std::string w = join(r.warnings, "\n");
    check(contains(w, "quatsch") && contains(w, "profile.aktiv.extra"), "unbekannte Schluessel nicht gemeldet");
    check(contains(w, "geklemmt") && contains(w, "gerundet"), "Klemmen/Runden nicht gemeldet");
    // Seed klemmen, Zahl als Uhrzeit, Schritt 0.5, alte Schwierigkeit, unbekannter Schluessel
    const sim::LoadResult b = sim::configFromYaml(
        "version: 1\n"
        "simulation:\n"
        "  seed: 12000\n"
        "  start_uhrzeit: 6.30\n"
        "  schwierigkeit: 112\n"
        "zeitaufwand:\n"
        "  licht: 0.7\n"
        "foo: 1\n");
    check(b.errors.empty(), "YAML ohne Fehler");
    check(b.cfg.sim.simulation.seed == 9999, "seed geklemmt");
    check(b.cfg.sim.simulation.start_uhrzeit == 390, "6.30 als Uhrzeit");
    check(b.cfg.sim.zeitaufwand.licht == 0.5, "licht auf 0.5 gerundet");
    check(b.cfg.bal.schwierigkeit.stufe == 1, "alte Schwierigkeit 112 -> Schwer");
    check(anyContains(b.warnings, "Unbekannter Schlüssel „foo“ – ignoriert."), "unbekannter Schluessel gemeldet");
}

void testWindow() {
    auto at = [](const std::string& t) { return sim::configFromYaml("schlaf:\n  unruhig:\n    ab: \"" + t + "\"\n"); };
    check(at("02:00").cfg.bal.schlaf.unruhig.ab == 2 * 60, "Wert im Fenster veraendert");
    check(at("07:00").cfg.bal.schlaf.unruhig.ab == 7 * 60, "Fensterende (= aus) veraendert");
    const sim::LoadResult r12 = at("12:00"), r16 = at("16:00");
    check(r12.cfg.bal.schlaf.unruhig.ab == 7 * 60, "12:00 nicht auf 07:00 geklemmt");
    check(r16.cfg.bal.schlaf.unruhig.ab == 18 * 60, "16:00 nicht auf 18:00 geklemmt");
    check(std::regex_search(join(r16.warnings, "\n"), std::regex("schlaf\\.unruhig\\.ab.*geklemmt")), "Klemmen nicht gemeldet");
}

// Neue Schluessel (unruhige Nacht, allein gelassen, Stufenfaktoren, Haeufchen-Uhr, Haeufchen nach Mahlzeit)
std::vector<std::string> newPaths() {
    const std::regex stage("^alter\\.[a-z]+\\.(portion|haeufchen_alle|hygiene)$");
    std::vector<std::string> out;
    for (int i = 0; i < schema::kParamCount; i++) {
        const std::string p = schema::kParams[i].path;
        if (startsWith(p, "schlaf.unruhig.") || startsWith(p, "allein.") || std::regex_match(p, stage) ||
            p == "hygiene.haeufchen_streuung" || p == "hygiene.haeufchen_nach_mahlzeit") {
            out.push_back(p);
        }
    }
    return out;
}

void testOldWithoutNewKeys() {
    std::vector<std::string> np = newPaths();
    check(np.size() == 7 + 4 + 15 + 2, "Anzahl neuer Schluessel: " + std::to_string(np.size()));
    // alte Datei nachbauen: Standardwerte ohne die neuen Schluessel, Baby-Hunger 150
    std::set<std::string> drop = {"schlaf.unruhig", "allein", "hygiene.haeufchen_streuung", "hygiene.haeufchen_nach_mahlzeit"};
    for (const char* k : kStages) {
        for (const char* f : {"portion", "haeufchen_alle", "hygiene"}) drop.insert(std::string("alter.") + k + "." + f);
    }
    Value data = without(defaultData(), drop);
    data.setPath("alter.baby.hunger", Value::number(150));
    const sim::LoadResult r = sim::configFromValue(data);
    check(r.errors.empty(), "Fehler beim Laden");
    check(r.warnings.size() == 1, "mehr als die Fehlend-Warnung: " + join(r.warnings));
    check(!r.warnings.empty() && contains(r.warnings[0], "28 Schlüssel fehlten"), "Fehlend-Warnung: " + join(r.warnings));
    SimConfig want;
    sim::setNum(want, "alter.baby.hunger", 150);
    check(cfgJson(r.cfg) == cfgJson(want), "Konfiguration");
    SimConfig tmp;
    std::vector<std::string> missing = sim::normalize(data, tmp).missing;
    std::sort(missing.begin(), missing.end());
    std::sort(np.begin(), np.end());
    check(missing == np, "fehlende Pfade: " + join(missing, ", "));
    check(smallRunCount(r.cfg) == 10, "Simulation mit alter Konfiguration");
}

// Regler aus Runde G (S9, dazu ruhiges Spiel, Erholung bei mittlerer Zone, Betreuung "sinkt
// langsam" und Kontroll-Blick): fehlen sie in
// einer alten Datei, gelten die Standardwerte (= alte Regeln).
const char* const kRoundG[] = {"hp.mittel_unter",           "hp.mittel_faktor",           "hp.medizin_modus",
                               "schlaf.schonzeit_spass_modus", "schlaf.schonzeit_spass",  "schlaf.haeufchen_nacht_max",
                               "schlaf.schonzeit_haeufchen", "betreuung.min_dauer",       "profile.aktiv.verhalten.licht_morgen",
                               "profile.normal.verhalten.licht_morgen", "profile.faul.verhalten.licht_morgen",
                               "hp.mittel_erholung",         "aktionen.spielen_krank_spass", "aktionen.spielen_krank_fitness",
                               "betreuung.modus",            "betreuung.abbau",            "profile.aktiv.verhalten.nacht_licht",
                               "profile.normal.verhalten.nacht_licht", "profile.faul.verhalten.nacht_licht"};

void testOldWithoutRoundG() {
    std::set<std::string> drop;
    for (const char* k : kRoundG) {
        check(sim::findParam(k) != nullptr, std::string(k) + ": nicht im Schema");
        drop.insert(k);
    }
    const sim::LoadResult r = sim::configFromValue(without(defaultData(), drop));
    check(r.errors.empty(), "Fehler beim Laden");
    check(r.warnings.size() == 1 && contains(r.warnings[0], "19 Schlüssel fehlten"), "Fehlend-Warnung: " + join(r.warnings));
    check(cfgJson(r.cfg) == cfgJson(SimConfig{}), "Konfiguration (neue Schluessel mit Standardwerten)");
    // Standardwerte: Paket A aus dem Balancing (alle neuen Regeln an), Mindestdauer der Betreuung 60 min
    const SimConfig d;
    check(d.bal.hp.mittel_unter == 50 && d.bal.hp.mittel_faktor == 25 && d.bal.hp.medizin_modus == 0 &&
              d.bal.schlaf.schonzeit_spass_modus == 1 && d.bal.schlaf.schonzeit_spass == 50 && d.bal.schlaf.haeufchen_nacht_max == 1 &&
              d.bal.schlaf.schonzeit_haeufchen == 1 && d.bal.betreuung.min_dauer == 60,
          "Standardwerte der Regler");
    check(d.bal.hp.verhungern_unter == 20 && d.bal.hp.langeweile_unter == 20 && d.bal.hygiene.dreckig_unter == 20 &&
              d.bal.schlaf.aufwachen_licht == 3 && d.bal.allein.max_pro_tag == 0,
          "Standardwerte: Schwellen 20/20/20, Aufwachen nach 3 min Licht, Allein-Schutz aus");
    check(d.bal.hp.mittel_erholung == 1 && d.bal.aktionen.spielen_ab_hp == 50 && d.bal.aktionen.spielen_krank_spass == 50 &&
              d.bal.aktionen.spielen_krank_fitness == 50,
          "Standardwerte: Erholung laeuft weiter, Spielen ab 50 HP, ruhiges Spiel 50 %/50 %");
    check(d.sim.profile.aktiv.verhalten.licht_morgen == 100 && d.sim.profile.normal.verhalten.licht_morgen == 90 &&
              d.sim.profile.faul.verhalten.licht_morgen == 50,
          "Licht an am Morgen: Standard 100/90/50");
    check(d.bal.betreuung.modus == 1 && d.bal.betreuung.abbau == 50 && d.bal.betreuung.satt_min == 40 &&
              d.bal.betreuung.fitness_min == 50 && d.bal.betreuung.spass_min == 0 && d.bal.betreuung.max_dauer == 10 &&
              d.sim.profile.aktiv.verhalten.nacht_licht == 100 && d.sim.profile.normal.verhalten.nacht_licht == 100 &&
              d.sim.profile.faul.verhalten.nacht_licht == 100,
          "Standardwerte: Betreuung sinkt langsam (Abbau 50 %, Untergrenzen 40/50/0, hoechstens 10 h), Kontroll-Blick 100 %");
    // Auswahl als Wort
    const sim::LoadResult w = sim::configFromYaml(
        "hp:\n  medizin_modus: \"nur Stillstand\"\n  mittel_erholung: \"läuft weiter\"\nschlaf:\n  schonzeit_haeufchen: ruhen\n"
        "betreuung:\n  modus: \"sinkt langsam\"\n");
    check(w.cfg.bal.hp.medizin_modus == 1 && w.cfg.bal.schlaf.schonzeit_haeufchen == 1 && w.cfg.bal.hp.mittel_erholung == 1 &&
              w.cfg.bal.betreuung.modus == 1,
          "Auswahl als Wort: " + join(w.warnings));
    check(smallRunCount(r.cfg) == 10, "Simulation mit alter Konfiguration");
}

void testOldPoopModel() {
    // alte Datei: Haeufchen je Mahlzeit (haeufchen_nach, %-Faktor je Stufe) statt Haeufchen-Uhr
    std::set<std::string> drop = {"hygiene.haeufchen_streuung", "hygiene.haeufchen_nach_mahlzeit"};
    for (const char* k : kStages) drop.insert(std::string("alter.") + k + ".haeufchen_alle");
    Value data = without(defaultData(), drop);
    data.setPath("hygiene.haeufchen_nach", Value::number(60));
    for (const char* k : kStages) data.setPath(std::string("alter.") + k + ".haeufchen", Value::number(std::string(k) == "baby" ? 50 : 100));
    const sim::LoadResult r = sim::configFromValue(data);
    check(r.errors.empty(), "Fehler beim Laden");
    check(cfgJson(r.cfg) == cfgJson(SimConfig{}), "Konfiguration (neue Schluessel mit Standardwerten)");
    const std::string w = join(r.warnings, "\n");
    check(contains(w, "Unbekannter Schlüssel „hygiene.haeufchen_nach“ – ignoriert"), "haeufchen_nach nicht gemeldet: " + w);
    for (const char* k : kStages) {
        check(contains(w, std::string("Unbekannter Schlüssel „alter.") + k + ".haeufchen“ – ignoriert"), std::string(k) + ": %-Faktor nicht gemeldet");
    }
    check(contains(w, "7 Schlüssel fehlten"), "Fehlend-Warnung: " + w);
    check(smallRunCount(r.cfg) == 10, "Simulation mit alter Konfiguration");
}

void testMigratePoopCost() {
    // alte Datei: Einmalkosten je Haeufchen (haeufchen_kosten) statt Grenze und Schmutz je Haeufchen
    Value data = without(defaultData(), {"hygiene.haeufchen_max", "hygiene.haeufchen_abbau"});
    data.setPath("hygiene.haeufchen_kosten", Value::number(20));
    const sim::LoadResult r = sim::configFromValue(data);
    check(r.errors.empty(), "Fehler beim Laden");
    check(cfgJson(r.cfg) == cfgJson(SimConfig{}), "Konfiguration (neue Schluessel mit Standardwerten)");
    const std::string hint =
        "hygiene.haeufchen_kosten: alte Regel (einmaliger Hygiene-Verlust je Häufchen) – ignoriert; jetzt kostet jedes liegende "
        "Häufchen laufend Hygiene (hygiene.haeufchen_abbau: 10 Pkt./h). Beim Speichern entfällt der alte Schlüssel.";
    check(std::find(r.warnings.begin(), r.warnings.end(), hint) != r.warnings.end(), "Hinweis fehlt: " + join(r.warnings));
    check(!anyContains(r.warnings, "Unbekannter Schlüssel „hygiene.haeufchen_kosten“"), "als unbekannt gemeldet");
    check(r.warnings.size() == 2 && contains(join(r.warnings), "2 Schlüssel fehlten"), "Fehlend-Warnung: " + join(r.warnings));
    check(!contains(cfgJson(r.cfg), "haeufchen_kosten"), "alter Schluessel wird wieder geschrieben");
    check(smallRunCount(r.cfg) == 10, "Simulation mit alter Konfiguration");
    // gesetzter neuer Wert im Hinweis; der alte Wert zaehlt nicht (auch ungueltig nur der Hinweis)
    const sim::LoadResult b = sim::configFromYaml("hygiene:\n  haeufchen_kosten: quatsch\n  haeufchen_abbau: 25\n");
    check(b.cfg.bal.hygiene.haeufchen_abbau == 25, "haeufchen_abbau");
    bool found = false;
    for (const std::string& w : b.warnings) found = found || (startsWith(w, "hygiene.haeufchen_kosten: alte Regel") && contains(w, "(hygiene.haeufchen_abbau: 25 Pkt./h)"));
    check(found, "Hinweis mit gesetztem Wert: " + join(b.warnings));
    check(!anyContains(b.warnings, "quatsch"), "alter Wert gemeldet");
}

void testLevelDefaults() {
    const SimConfig d;
    const auto& s = d.bal.schwierigkeit;
    check(s.stufe == 0, "Standard-Stufe Normal");
    // Standardwerte Fragerunde K: Schwierigkeit vor allem ueber den Abbau, HP-Verlust 70/85/85 %,
    // Krankheit 300 % auf Normal, Schwer und Ultra (100 % auf Leicht), Ultra HP-Verlust 90 %; Jugend Hunger 130 %, Spieltrieb 150 %
    check(s.normal.abbau == 80 && s.normal.hp_verlust == 70 && s.normal.krankheit == 300, "Normal 80/70/300");
    check(s.schwer.abbau == 120 && s.schwer.hp_verlust == 85 && s.schwer.krankheit == 300, "Schwer 120/85/300");
    check(s.ultra.abbau == 165 && s.ultra.hp_verlust == 90 && s.ultra.krankheit == 300, "Ultra 165/90/300");
    check(d.bal.alter.jugend.hunger == 130 && d.bal.alter.jugend.spieltrieb == 150, "Jugend Hunger 130, Spieltrieb 150");
    check(s.leicht.abbau == 50 && s.leicht.hp_verlust == 50 && s.leicht.krankheit == 100, "Leicht 50/50/100");
    check(d.bal.alter.baby.portion == 75, "Baby-Portion 75 %");
    for (const char* stage : kStages) {
        const schema::Param* e = sim::findParam(std::string("alter.") + stage + ".portion");
        check(e && e->step == 5 && (std::string(stage) == "baby" || e->def == 100), std::string(stage) + ": Portion, Schritt 5, sonst 100");
    }
    for (const schema::Level& l : schema::kLevels) {
        const std::string k = std::string("schwierigkeit.") + l.key + ".";
        const struct {
            const char* f;
            double max;
        } fs[] = {{"abbau", 200}, {"hp_verlust", 300}, {"krankheit", 300}};
        for (const auto& f : fs) {
            const schema::Param* e = sim::findParam(k + f.f);
            check(e && e->min == 50 && e->max == f.max && e->step == 5, k + f.f + ": Bereich");
        }
    }
    // alte Datei ohne die Faktoren von Leicht: Standardwerte, gemeldet wie andere neue Schluessel
    Value data = without(defaultData(), {"schwierigkeit.leicht.abbau", "schwierigkeit.leicht.hp_verlust", "schwierigkeit.leicht.krankheit"});
    const sim::LoadResult old = sim::configFromValue(data);
    check(old.errors.empty() && cfgJson(old.cfg) == cfgJson(d), "alte Datei ohne die Faktoren von Leicht: Standardwerte");
    check(old.warnings.size() == 1 && contains(old.warnings[0], "3 Schlüssel fehlten"), "Fehlend-Warnung: " + join(old.warnings));
    // 300 ist erlaubt, darueber wird geklemmt
    const sim::LoadResult r = sim::configFromYaml("schwierigkeit:\n  ultra:\n    hp_verlust: 300\n    krankheit: 350\n");
    check(r.cfg.bal.schwierigkeit.ultra.hp_verlust == 300, "300 erlaubt");
    check(r.cfg.bal.schwierigkeit.ultra.krankheit == 300, "350 geklemmt");
}

void testMigration() {
    auto old = [](double pct) {
        Value data = without(defaultData(), {"schwierigkeit"});
        data.setPath("simulation.schwierigkeit", Value::number(pct));
        return sim::configFromValue(data);
    };
    const struct {
        double pct;
        int stufe;
        const char* name;
    } cases[] = {{100, 0, "Normal"}, {110, 1, "Schwer"}, {125, 2, "Ultra"}, {117, 1, "Schwer"}, {150, 2, "Ultra"}, {104, 0, "Normal"}};
    for (const auto& c : cases) {
        const std::string p = num(c.pct);
        const sim::LoadResult r = old(c.pct);
        check(r.errors.empty(), p + ": Fehler");
        check(r.cfg.bal.schwierigkeit.stufe == c.stufe, p + ": Stufe");
        check(r.warnings.size() == 1, p + ": genau ein Hinweis erwartet: " + join(r.warnings));
        if (r.warnings.empty()) continue;
        const std::string& w = r.warnings[0];
        check(!contains(w, "Unbekannter Schlüssel"), p + ": als unbekannt gemeldet");
        check(startsWith(w, "simulation.schwierigkeit: " + p + " %") && contains(w, std::string("Stufe ") + c.name), p + ": Hinweis " + w);
        const bool exact = c.pct == 100 || c.pct == 110 || c.pct == 125;
        check(contains(w, "nächstliegende") == !exact, p + ": „nächstliegende“ falsch: " + w);
        // uebernommen werden die Standardwerte der Zielstufe (nicht der alte Faktor), der Hinweis nennt sie
        const std::string k = std::string("schwierigkeit.") + schema::findLevel(c.stufe)->key + ".";
        const std::string stdText = "deren Standardwerten Abbau " + num(sim::findParam(k + "abbau")->def) + " %, HP-Verlust " +
                                    num(sim::findParam(k + "hp_verlust")->def) + " %, Krankheit " +
                                    num(sim::findParam(k + "krankheit")->def) + " %";
        check(contains(w, stdText), p + ": Faktoren im Hinweis: " + w);
        SimConfig want;
        sim::setNum(want, "schwierigkeit.stufe", c.stufe);
        check(cfgJson(r.cfg) == cfgJson(want), p + ": Konfiguration");
    }
    // in der Datei gesetzte Faktoren der Zielstufe bleiben; der Hinweis nennt die tatsaechlich geltenden
    const sim::LoadResult part = sim::configFromYaml("simulation:\n  schwierigkeit: 110\nschwierigkeit:\n  schwer:\n    hp_verlust: 120\n");
    check(part.cfg.bal.schwierigkeit.stufe == 1, "teilweise gesetzt: Stufe");
    const auto& sw = part.cfg.bal.schwierigkeit.schwer;
    // Abbau und Krankheit: Standardwerte (Schwer 120/85/300)
    check(sw.abbau == 120 && sw.hp_verlust == 120 && sw.krankheit == 300, "teilweise gesetzt: Faktoren");
    check(anyContains(part.warnings, "mit den Faktoren Abbau 120 %, HP-Verlust 120 %, Krankheit 300 %"),
          "teilweise gesetzt: Hinweis " + join(part.warnings));
    // neue Stufe hat Vorrang; alter Schluessel nur als Hinweis
    const sim::LoadResult both = sim::configFromYaml("simulation:\n  schwierigkeit: 125\nschwierigkeit:\n  stufe: schwer\n");
    check(both.cfg.bal.schwierigkeit.stufe == 1, "Vorrang schwierigkeit.stufe");
    bool ign = false;
    for (const std::string& w : both.warnings) ign = ign || std::regex_search(w, std::regex("simulation\\.schwierigkeit.*ignoriert"));
    check(ign, "Hinweis bei beiden Schluesseln");
    check(!anyContains(both.warnings, "Unbekannter"), "als unbekannt gemeldet");
    // ungueltiger alter Wert
    const sim::LoadResult bad = sim::configFromYaml("simulation:\n  schwierigkeit: hoch\n");
    check(bad.cfg.bal.schwierigkeit.stufe == 0, "ungueltig -> Standard");
    check(anyContains(bad.warnings, "ungültiger Wert"), "ungueltiger Wert nicht gemeldet");
    // Stufe als Wort, Zahl und ausserhalb
    check(sim::configFromYaml("schwierigkeit:\n  stufe: \"ultra\"\n").cfg.bal.schwierigkeit.stufe == 2, "Wort ultra");
    check(sim::configFromYaml("schwierigkeit:\n  stufe: 1\n").cfg.bal.schwierigkeit.stufe == 1, "Zahl 1");
    const sim::LoadResult out = sim::configFromYaml("schwierigkeit:\n  stufe: 5\n");
    check(out.cfg.bal.schwierigkeit.stufe == 4, "Stufe 5 geklemmt");
    check(std::find(out.warnings.begin(), out.warnings.end(),
                    "schwierigkeit.stufe: 5 liegt außerhalb 0 (Normal)–4 (Leicht) – geklemmt auf 4 (Leicht).") != out.warnings.end(),
          "Klemmen nicht gemeldet: " + join(out.warnings));
    check(sim::configFromYaml("schwierigkeit:\n  stufe: leicht\n").cfg.bal.schwierigkeit.stufe == 4, "Wort leicht");
}

void testLevelAllLoad() {
    check(schema::kLevelCount == 4 && schema::kLevelAll == 3, "vier Stufen, „Alle“ = 3");
    const int order[] = {4, 0, 1, 2};
    const char* const keys[] = {"leicht", "normal", "schwer", "ultra"};
    for (int i = 0; i < 4 && i < schema::kLevelCount; i++) {
        check(schema::kLevels[i].number == order[i] && std::string(schema::kLevels[i].key) == keys[i],
              "Reihenfolge und Nummern: " + std::string(keys[i]));
    }
    check(!schema::findLevel(schema::kLevelAll) && !schema::findLevel(5), "Alle und unbekannte Nummern sind keine Stufe");
    check(!game::validLevel(schema::kLevelAll), "Alle ist auf dem Geraet keine Spielstufe");
    const schema::Param* e = sim::findParam("schwierigkeit.stufe");
    check(e && e->min == 0 && e->max == 4 && e->def == 0, "Bereich und Standard Normal");
    check(e && e->choiceCount == 5 && std::string(e->choices[3]) == "Alle" && std::string(e->choices[0]) == "Normal" &&
              std::string(e->choices[4]) == "Leicht",
          "fuenf Moeglichkeiten");
    for (const char* raw : {"3", "\"alle\"", "Alle", "ALLE"}) {
        const sim::LoadResult r = sim::configFromYaml(std::string("schwierigkeit:\n  stufe: ") + raw + "\n");
        check(r.cfg.bal.schwierigkeit.stufe == 3, raw);
        check(!anyContains(r.warnings, "schwierigkeit.stufe"), std::string(raw) + ": Warnung " + join(r.warnings));
    }
    // die Migration der alten Einstellung bildet weiterhin nur auf 0-2 ab
    check(sim::configFromYaml("simulation:\n  schwierigkeit: 400\n").cfg.bal.schwierigkeit.stufe == 2, "Migration nie auf Alle");
    check(sim::configFromYaml("simulation:\n  schwierigkeit: 10\n").cfg.bal.schwierigkeit.stufe == 0, "Migration nie auf Leicht");
}

void testClock() {
    struct T {
        std::string v, w;
    };
    auto t = [](const std::string& raw) {
        const sim::LoadResult r = sim::configFromYaml("tagesabschnitte:\n  morgen_ab: " + raw + "\n");
        std::vector<std::string> ws;
        for (const std::string& w : r.warnings) {
            if (contains(w, "morgen_ab")) ws.push_back(w);
        }
        return T{sim::hhmm(r.cfg.sim.tagesabschnitte.morgen_ab), join(ws)};
    };
    T x = t("6.30");
    check(x.v == "06:30", "6.30");
    check(contains(x.w, "Zahl 6.3 als Uhrzeit 06:30 gelesen"), "6.30 ohne Hinweis: " + x.w);
    x = t("7");
    check(x.v == "07:00", "7");
    check(contains(x.w, "als Uhrzeit 07:00 gelesen"), "7 ohne Hinweis: " + x.w);
    check(t("6.15").v == "06:15", "6.15");
    x = t("\"6,3\"");
    check(x.v == "06:30" && contains(x.w, "als Uhrzeit 06:30"), "\"6,3\": " + x.v + " " + x.w);
    x = t("\"6.30\"");
    check(x.v == "06:30" && x.w.empty(), "\"6.30\" (gequotet, ohne Hinweis): " + x.w);
    x = t("\"07:15\"");
    check(x.v == "07:15" && x.w.empty(), "\"07:15\": " + x.w);
    x = t("390");
    check(x.v == "06:30" && contains(x.w, "Minuten seit Mitternacht"), "390 Minuten: " + x.w);
    // ungueltig: Standard + Warnung
    const struct {
        const char* raw;
        const char* why;
    } bad[] = {{"\"7:75\"", "Minute"}, {"\"24:00\"", "Stunde"}, {"6.75", "Minute"},     {"25.30", "Stunde"},
               {"6.305", "Nachkommastellen"}, {"-1", nullptr},   {"abc", nullptr}};
    for (const auto& b : bad) {
        const T y = t(b.raw);
        check(y.v == "06:30", std::string(b.raw) + ": nicht Standard");
        check(contains(y.w, "Standard 06:30 verwendet"), std::string(b.raw) + ": keine Warnung: " + y.w);
        if (b.why) check(contains(y.w, "keine gültige Uhrzeit") && contains(y.w, b.why), std::string(b.raw) + ": Grund fehlt: " + y.w);
    }
    // Schonzeit-Ende als Zahl: 7.00 -> 07:00
    check(sim::hhmm(sim::configFromYaml("schlaf:\n  schonzeit_bis: 7.00\n").cfg.bal.schlaf.schonzeit_bis) == "07:00", "schonzeit_bis 7.00");
}

void testEmptyAndForbidden() {
    const std::string seedEmpty = "simulation.seed: kein Wert – Standard 1 verwendet.";
    sim::LoadResult r = sim::configFromYaml("simulation:\n  seed:\n  laeufe: 20\n");
    check(r.cfg.sim.simulation.seed == 1, "seed leer -> Standard");
    check(std::find(r.warnings.begin(), r.warnings.end(), seedEmpty) != r.warnings.end(), "seed leer: " + join(r.warnings));
    check(!anyContains(r.warnings, "object Object"), "[object Object] in Warnung");
    r = sim::configFromYaml("simulation:\n  seed: \"\"\n");
    check(std::find(r.warnings.begin(), r.warnings.end(), seedEmpty) != r.warnings.end(), "seed \"\": " + join(r.warnings));
    r = sim::configFromYaml("simulation:\n  seed: ~\n");
    check(std::find(r.warnings.begin(), r.warnings.end(), seedEmpty) != r.warnings.end(), "seed ~: " + join(r.warnings));
    r = sim::configFromYaml("simulation:\n  seed:\n    x: 1\n");
    bool sec = false;
    for (const std::string& w : r.warnings) sec = sec || startsWith(w, "simulation.seed: Abschnitt statt Wert");
    check(sec, "seed als Abschnitt: " + join(r.warnings));
    r = sim::configFromYaml("simulation:\n  schwierigkeit:\n");
    bool oldEmpty = false;
    for (const std::string& w : r.warnings) {
        oldEmpty = oldEmpty || std::regex_search(w, std::regex("^simulation\\.schwierigkeit .*: kein Wert – ignoriert"));
    }
    check(oldEmpty, "alte Schwierigkeit leer: " + join(r.warnings));
    // __proto__ / constructor / prototype: ignoriert mit Warnung
    const yaml::ParseResult p =
        yaml::parse("__proto__:\n  simulation:\n    seed: 42\nconstructor: 3\na:\n  prototype:\n    b: 1\n  c: 2\nversion: 1\n");
    check(p.errors.empty(), "Fehler");
    std::vector<int> lines;
    bool allMsg = true;
    for (const yaml::Message& m : p.warnings) {
        lines.push_back(m.line);
        allMsg = allMsg && contains(m.msg, "nicht erlaubt – ignoriert");
    }
    check(lines == std::vector<int>({1, 4, 6}), "Warnzeilen");
    check(allMsg, "Warntext");
    check(p.data.keys() == std::vector<std::string>({"a", "version"}), "Schluessel");
    check(p.data.get("a") && p.data.get("a")->toJson() == "{\"c\":2}", "Unterschluessel");
    r = sim::configFromYaml("__proto__:\n  simulation:\n    seed: 42\nversion: 1\n");
    check(r.cfg.sim.simulation.seed == 1, "__proto__ hat Seed gesetzt");
    bool proto = false;
    for (const std::string& w : r.warnings) proto = proto || startsWith(w, "Zeile 1: Schlüssel „__proto__“ ist nicht erlaubt");
    check(proto, "__proto__ nicht gemeldet: " + join(r.warnings));
    // version: "1" ist gleichwertig zu 1; andere Versionen mit verstaendlichem Hinweis
    bool ver = false;
    for (const std::string& w : sim::configFromYaml("version: \"1\"\nsimulation:\n  seed: 3\n").warnings) ver = ver || startsWith(w, "version");
    check(!ver, "version \"1\" gemeldet");
    const std::vector<std::string> w2 = sim::configFromYaml("version: 2\n").warnings;
    check(std::find(w2.begin(), w2.end(), "version: Version „2“ unbekannt – gelesen als Version 1.") != w2.end(), "version 2");
    const std::vector<std::string> w0 = sim::configFromYaml("version:\nsimulation:\n  seed: 3\n").warnings;
    check(std::find(w0.begin(), w0.end(), "version: kein Wert – gelesen als Version 1.") != w0.end(), "version leer");
}

void testYamlParser() {
    const yaml::ParseResult p = yaml::parse("a:\n  b: \"x # kein Kommentar\" # Kommentar\n  c: 'it''s'\n  d: -1.5\n  e: true\n");
    check(p.data.toJson() == "{\"a\":{\"b\":\"x # kein Kommentar\",\"c\":\"it's\",\"d\":-1.5,\"e\":true}}", "Daten: " + p.data.toJson());
    check(yaml::parse("a:\n  - 1\n").errors.size() == 1, "Liste nicht gemeldet");
    check(yaml::parse("a:\n\tb: 1\n").errors.size() == 1, "Tab nicht gemeldet");
    // '' in einfach gequoteten Strings: kein Kommentar-Anfang danach, Kommentar dahinter wird entfernt
    const yaml::ParseResult q = yaml::parse("a: 'it''s # kein Kommentar' # Kommentar\nb: 'x''' # k\nc: '''' # k\n");
    check(q.errors.empty(), "Fehler bei ''");
    check(q.data.toJson() == "{\"a\":\"it's # kein Kommentar\",\"b\":\"x'\",\"c\":\"'\"}", "Daten: " + q.data.toJson());
}

}  // namespace

void configCases() {
    runCase("YAML: leere Datei, Fehler bei Tab/Liste/Flow, Standardwerte-Roundtrip", testYamlBasics);
    runCase("normalize: klemmen, runden, Uhrzeit, Ordnung, unbekannte Schluessel", testNormalize);
    runCase("normalize: \"Unruhig ab\" wird ins Schonzeit-Fenster geklemmt", testWindow);
    runCase("Rueckwaertskompatibel: alte sim-config ohne neue Schluessel laedt mit Standardwerten", testOldWithoutNewKeys);
    runCase("Rueckwaertskompatibel: alte sim-config ohne die Regler aus Runde G laedt mit Standardwerten", testOldWithoutRoundG);
    runCase("Rueckwaertskompatibel: altes Haeufchen-Modell laedt, alte Schluessel ignoriert", testOldPoopModel);
    runCase("Migration: alte hygiene.haeufchen_kosten (Einmalkosten) ignoriert mit Hinweis, neue Schluessel Standard",
            testMigratePoopCost);
    runCase("Schwierigkeit: Standardfaktoren je Stufe und Reglerbereiche", testLevelDefaults);
    runCase("Migration: alte simulation.schwierigkeit -> Stufe (100/110/125/117) mit Hinweis", testMigration);
    runCase("Stufe „Alle“ (3): laden als Zahl und Wort, Schema", testLevelAllLoad);
    runCase("Uhrzeiten: Zahl als H.MM, ungueltige Stunden/Minuten, Minuten seit Mitternacht", testClock);
    runCase("Parser/normalize: leere Werte, verbotene Schluessel, version als Text", testEmptyAndForbidden);
    runCase("YAML-Parser: Kommentare, Quotes, Fehler bei Listen/Tabs", testYamlParser);
}

}  // namespace test
}  // namespace tama
