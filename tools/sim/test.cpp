// Tests des C++-Simulators (nur PC): bz run //tools/sim:test
//
// Quelle der eingefrorenen Werte war der fruehere JS-Simulator (pflege_sim.html, sim-core,
// und dessen Node-Tests), den die C++-Fassung bitgleich nachrechnete; seit der Haeufchen-Grenze
// und dem Schmutz je Haeufchen (S8) sind Hashes und Fingerabdruecke aus der C++-Fassung
// neu eingefroren. Die neutralen Fingerabdruecke rechnen mit den Werten vor dem Balancing
// (setPreBalancing); die Hashes der Standardwerte sind seit Paket A (Balancing), der Regel
// "Licht aus bis Taghell", den Regeln aus Runde J und den Standardwerten Fragerunde K
// (Schwierigkeit, Jugend Hunger/Spieltrieb) neu eingefroren. Der Heil-Buff wirkt seit
// N1 genau medizin_dauer Minuten (vorher eine Minute zu kurz); das hat auch die neutralen
// Fingerabdruecke und Hashes neu eingefroren. Bereiche:
//   test.cpp         Zufallsgenerator (mulberry32, seedFor), JS-Mathematik (Math.round,
//                    Math.log, Math.cos), Zahlformat (String(x), toFixed), Parameter-Schema,
//                    eingefrorene Fingerabdruecke und Hashes aller Kennzahlen
//   test_config.cpp  Laden und Normalisieren (YAML, Uhrzeiten, alte Schluessel, Migration)
//   test_rules.cpp   Regeln, Laeufe, Statistik und Beispiel-Laeufe
//   test_regler.cpp  Regeln aus Runde G als Regler (S9): mittlere Zone, Heil-Buff, Haeufchen
//                    nachts, Spass in der Schonzeit, Licht an, Mindestdauer der Betreuung,
//                    Licht aus bis Taghell; Regeln aus Runde J (Betreuung, Langeweile bei
//                    Muedigkeit, Medizin-Ablehnung, Medizin nachts, Wieder-Einschlafen,
//                    unruhige Nacht im Nickerchen) und Heil-Buff-Dauer (N1)
//   test_console.cpp Konsolen-Protokoll (Zahlen, Befehle, time run), Test-Kind ueber das
//                    Protokoll (gleich dem direkten Lauf), Replay
// Exit-Code 0 = alles gruen, 1 = mindestens ein Fehler.
//
// Eingefrorene Hashes (Kennzahlen aller drei Profile, Seed 1, 100 Laeufe):
//   neutrale Werte Normal 100/100/100  8f7b3482   (= alte simulation.schwierigkeit 100)
//   neutrale Werte Schwer 110/110/110  0112da9b
//   neutrale Werte Ultra 125/125/125   fcf4bf72
//   Standardwerte (Stufe Normal)       fb41d700   (baby portion 75 %; c133cbd7 with 50 %; egg time 2-4 min)
//   Standardwerte, Stufe "Alle" (Leicht / Normal / Schwer / Ultra), Seed 7, 20 Laeufe:
//     885a8421 / 7022f84f / b8a32e01 / f9f8aaea (baby portion 75 %)
// Before the medicine rework (setBeforeMedicineRework(), the rules are unchanged): 9dd13c1d (50 %: a2b4369d) and "Alle"
// 91a312b3 / 8041a156 / 3b8234f3 / c8d145a5 (50 %: Normal/Schwer/Ultra c4e18029 / bdb86942 / e850fecb).
// The neutral values pin the egg time to 15-30 min and the portions to 100 % (neutralCfg).
// Refrozen after the sleep rules (light is a room state, cleaning never wakes, medicine always wakes, waking costs fun): all seven
// hashes changed; before e6e70833 / 0a9e12ad / 7155121c / f2e48005 / 110aadf2 e809b221 6b36f116 (the light window moved into the kid
// model without changing a hash; the care rules changed them).
// Refrozen again after "an executed cleaning wakes a sleeping pet" (Pet::clean wakes like bath; a refused cleaning still does not): all
// seven hashes and the fingerprints of the profiles active and normal changed (lazy unchanged); before d4cf6041 / e5fa2874 / 911bf772 /
// 28bf6d4c / cd93934c c587e412 af9f31bc.
// Refrozen after "the end of the life span waits in the daycare" (Pet::alive, PoC 5): only lives whose end fell into a daycare are
// longer now (the angel comes with the return, endMinute > total). Measured with a temporary counter of such lives: 1 of the 100
// lives of the neutral Normal run (profile normal: lifeDays 8.2458 -> 8.2459, minPerDay 35.3972 -> 35.397, looksPerDay 15.5943 ->
// 15.5942; deaths and eventsPerDay unchanged), 14 of the 100 lives of the default values; none in the three Alle levels, the
// neutral Schwer and Ultra runs and the profiles active and lazy of the neutral Normal run (their hashes did not move). Hashes:
// neutral Normal be32dc85 -> 8f7b3482, default values 92eb579e -> a2b4369d.

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <utility>

#include "src/core/rng/jsmath.h"
#include "src/core/rng/rng.h"
#include "tools/sim/config.h"
#include "tools/sim/jsfmt.h"
#include "tools/sim/sim.h"
#include "tools/sim/test_util.h"

namespace tama {
namespace test {

namespace {

long g_passed = 0, g_failed = 0;
int g_cases = 0, g_failedCases = 0;
int g_caseFailed = 0;
constexpr int kMaxReport = 20;  // je Fall hoechstens so viele Fehlerzeilen

}  // namespace

void check(bool ok, const std::string& what) {
    if (ok) {
        g_passed++;
        return;
    }
    g_failed++;
    g_caseFailed++;
    if (g_caseFailed <= kMaxReport) std::printf("     FAIL %s\n", what.c_str());
    else if (g_caseFailed == kMaxReport + 1) std::printf("     ... (weitere Fehler nicht gezeigt)\n");
}

void runCase(const std::string& name, const std::function<void()>& fn) {
    g_caseFailed = 0;
    g_cases++;
    fn();
    if (g_caseFailed) g_failedCases++;
    std::printf("%s %s\n", g_caseFailed ? "FAIL" : "ok  ", name.c_str());
    std::fflush(stdout);
}

void note(const std::string& text) { std::printf("     %s\n", text.c_str()); }

void setPreBalancing(SimConfig& c) {
    const std::pair<const char*, double> old[] = {{"hp.verhungern_unter", 10},
                                                  {"hp.langeweile_unter", 10},
                                                  {"hygiene.dreckig_unter", 20},
                                                  {"hp.mittel_unter", 0},
                                                  {"hp.mittel_faktor", 25},
                                                  {"hp.mittel_erholung", 0},
                                                  {"hp.medizin_modus", 0},
                                                  {"hp.krankheit_verlust", 60},
                                                  {"aktionen.spielen_ab_hp", 80},
                                                  {"aktionen.spielen_krank_spass", 0},
                                                  {"aktionen.spielen_krank_fitness", 100},
                                                  {"allein.max_pro_tag", 360},
                                                  {"schlaf.haeufchen_nacht_max", 0},
                                                  {"schlaf.schonzeit_haeufchen", 0},
                                                  {"schlaf.schonzeit_spass_modus", 0},
                                                  {"schlaf.schonzeit_spass", 25},
                                                  {"schlaf.aufwachen_licht", 1},
                                                  {"betreuung.modus", 0},
                                                  {"betreuung.abbau", 50},
                                                  {"betreuung.satt_min", 40},
                                                  {"betreuung.fitness_min", 40},
                                                  {"betreuung.spass_min", 10},
                                                  {"betreuung.max_dauer", 8},
                                                  {"hp.langeweile_muede_pause", 0},
                                                  {"hp.medizin_ablehnen", 0},
                                                  {"schlaf.unruhig_nickerchen", 0},
                                                  {"schlaf.wecken_spass", 0},
                                                  {"schlaf.wieder_einschlafen_aus", 0},
                                                  {"schlaf.wieder_einschlafen_an", 0},
                                                  {"schwierigkeit.normal.abbau", 100},
                                                  {"schwierigkeit.normal.hp_verlust", 100},
                                                  {"schwierigkeit.normal.krankheit", 100},
                                                  {"schwierigkeit.schwer.abbau", 110},
                                                  {"schwierigkeit.schwer.hp_verlust", 165},
                                                  {"schwierigkeit.schwer.krankheit", 200},
                                                  {"schwierigkeit.ultra.abbau", 115},
                                                  {"schwierigkeit.ultra.hp_verlust", 200},
                                                  {"schwierigkeit.ultra.krankheit", 200},
                                                  {"alter.jugend.hunger", 200},
                                                  {"alter.jugend.spieltrieb", 200}};
    for (const auto& e : old) sim::setNum(c, e.first, e.second);
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        const std::string p = std::string("profile.") + schema::kProfileKeys[pk] + ".verhalten.";
        sim::setNum(c, p + "licht_morgen", 0);
        sim::setNum(c, p + "nacht_licht", 0);
    }
}

void totals(long& passed, long& failed, int& cases, int& failedCases) {
    passed = g_passed;
    failed = g_failed;
    cases = g_cases;
    failedCases = g_failedCases;
}

bool contains(const std::string& s, const std::string& sub) { return s.find(sub) != std::string::npos; }
bool startsWith(const std::string& s, const std::string& prefix) { return s.compare(0, prefix.size(), prefix) == 0; }
bool anyContains(const std::vector<std::string>& v, const std::string& sub) {
    for (const std::string& s : v) {
        if (contains(s, sub)) return true;
    }
    return false;
}
std::string join(const std::vector<std::string>& v, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < v.size(); i++) out += (i ? sep : "") + v[i];
    return out;
}
std::string num(double x) { return js::numberToString(x); }

std::string cfgJson(const SimConfig& c) { return sim::configToValue(c).toJson(); }
std::string getText(const SimConfig& c, const std::string& path) {
    return *sim::findParam(path)->text(const_cast<SimConfig&>(c));
}

namespace {

bool same(double a, double b) { return std::memcmp(&a, &b, sizeof a) == 0; }

void testRng() {
    struct M {
        uint32_t seed;
        uint32_t v[5];
    };
    const M ms[] = {
        {0u, {1144304738u, 1416247u, 958946056u, 627933444u, 2007157716u}},
        {1u, {2693262067u, 11749833u, 2265367787u, 4213581821u, 4159151403u}},
        {42u, {2581720956u, 1925393290u, 3661312704u, 2876485805u, 750819978u}},
        {4294967295u, {3850105811u, 813802916u, 3073704848u, 4054706436u, 3630262831u}},
        {123456789u, {1107202814u, 4169434471u, 3372958138u, 885470128u, 1301683845u}},
    };
    for (const M& m : ms) {
        rng::Mulberry32 r(m.seed);
        for (int i = 0; i < 5; i++) {
            const double x = r.next();
            check(same(x, m.v[i] / 4294967296.0), "mulberry32(" + std::to_string(m.seed) + ")[" + std::to_string(i) + "]");
        }
    }
    struct S {
        double base;
        int32_t run;
        uint32_t seed;
    };
    const S ss[] = {{1, 0, 1238791538u},    {1, 1, 1901295881u},         {1, 99, 3818798741u},
                    {9999, 0, 264861395u},  {9999, 499, 3426636585u},    {-1, 3, 4286310851u},
                    {4294967301.0, 7, 2723142028u}, {1.7, 2, 1365844148u}};
    for (const S& s : ss) {
        check(rng::seedFor(s.base, s.run) == s.seed, "seedFor(" + num(s.base) + ", " + std::to_string(s.run) + ")");
    }
}

void testMath() {
    struct R {
        double x, r;
        bool negZero;
    };
    const R rs[] = {{0.5, 1, false},
                    {-0.5, 0, true},
                    {1.5, 2, false},
                    {2.5, 3, false},
                    {-1.5, -1, false},
                    {-2.5, -2, false},
                    {0.49999999999999994, 0, false},
                    {-0.49999999999999994, 0, true},
                    {4503599627370495.5, 4503599627370496.0, false},
                    {-0.2, 0, true},
                    {123.456, 123, false}};
    for (const R& r : rs) {
        const double v = js::round(r.x);
        check(v == r.r && (v != 0 || std::signbit(v) == r.negZero), "Math.round(" + num(r.x) + ")");
    }
    const double logs[][2] = {{1e-300, -690.7755278982137},
                              {1e-10, -23.025850929940457},
                              {0.1, -2.3025850929940455},
                              {0.5, -0.6931471805599453},
                              {0.7, -0.35667494393873245},
                              {0.9999999999999999, -1.1102230246251565e-16},
                              {0.999, -0.0010005003335835344},
                              {0.000025, -10.596634733096073},
                              {0.3333333333333333, -1.0986122886681098}};
    for (const auto& l : logs) check(same(js::log(l[0]), l[1]), "Math.log(" + num(l[0]) + ")");
    const double coss[][2] = {{0, 1},
                              {0.1, 0.9950041652780257},
                              {1, 0.5403023058681398},
                              {2, -0.4161468365471424},
                              {3, -0.9899924966004454},
                              {3.141592653589793, -1},
                              {4, -0.6536436208636119},
                              {5, 0.28366218546322625},
                              {6, 0.9601702866503661},
                              {6.283185307179586, 1},
                              {6.2831853, 1},
                              {0.7853981633974483, 0.7071067811865476},
                              {2.356194490192345, -0.7071067811865475}};
    for (const auto& c : coss) check(same(js::cos(c[0]), c[1]), "Math.cos(" + num(c[0]) + ")");
}

void testFormat() {
    struct F {
        double x;
        int d;
        const char* s;
    };
    const F fs[] = {{1.005, 2, "1.00"},   {1.45, 1, "1.4"},       {2.5, 0, "3"},          {-2.5, 0, "-3"},
                    {0.000001, 4, "0.0000"}, {123.456, 4, "123.4560"}, {-0.0001, 2, "-0.00"}, {17.01575, 4, "17.0158"},
                    {1e21, 2, "1e+21"},   {0.5, 0, "1"},          {8.55405, 4, "8.5541"}, {-0.0, 1, "0.0"}};
    for (const F& f : fs) check(js::toFixed(f.x, f.d) == f.s, "toFixed(" + num(f.x) + ", " + std::to_string(f.d) + ")");
    struct N {
        double x;
        const char* s;
    };
    const N ns[] = {{0, "0"},
                    {-0.0, "0"},
                    {0.1, "0.1"},
                    {1e21, "1e+21"},
                    {1e-7, "1e-7"},
                    {1.23e-18, "1.23e-18"},
                    {0.3333333333333333, "0.3333333333333333"},
                    {100, "100"},
                    {1.5e300, "1.5e+300"},
                    {-0.000001, "-0.000001"},
                    {9007199254740992.0, "9007199254740992"},
                    {5e-324, "5e-324"}};
    for (const N& n : ns) check(js::numberToString(n.x) == n.s, std::string("String(") + n.s + ")");
}

// Schema: eindeutige Pfade, Standardwerte im Bereich und auf der Schrittweite (wie snap() im JS).
void testSchema() {
    std::set<std::string> seen;
    for (int i = 0; i < schema::kParamCount; i++) {
        const schema::Param& e = schema::kParams[i];
        check(seen.insert(e.path).second, std::string("doppelt: ") + e.path);
        if (e.type == schema::Type::Text) {
            check(e.defText && *e.defText, std::string(e.path) + ": Text ohne Standard");
            continue;
        }
        check(e.def >= e.min && e.def <= e.max, std::string(e.path) + ": Standard ausserhalb");
        double r = e.min + js::round((e.def - e.min) / e.step) * e.step;
        r = std::fmin(e.max, std::fmax(e.min, r));
        const double snapped = js::stringToNumber(js::toFixed(r, e.decimals));
        check(snapped == e.def, std::string(e.path) + ": Standard nicht auf Schrittweite");
        check(e.step > 0 && e.min < e.max, std::string(e.path) + ": Bereich/Schritt");
    }
}

// neutralCfg() der frueheren JS-Tests: unruhige Nacht und allein wie die alte Regel,
// Stufenfaktoren (Portion, Hygiene) 100, Baby-Hunger 150, HP-Verluste 5/3/3/3/3, Normal 100/100/100;
// die Regler aus Runde G und die uebrigen Werte von Paket A wie vor dem Balancing (setPreBalancing).
void setAll(SimConfig& c, const char* const* paths, int n, double v) {
    for (int i = 0; i < n; i++) sim::setNum(c, paths[i], v);
}

SimConfig neutralCfg() {
    SimConfig c;
    setPreBalancing(c);
    sim::setNum(c, "schwierigkeit.stufe", 0);
    const char* const lv[] = {"schwierigkeit.normal.abbau", "schwierigkeit.normal.hp_verlust", "schwierigkeit.normal.krankheit"};
    setAll(c, lv, 3, 100);
    sim::setNum(c, "hp.verlust_hunger", 5);
    const char* const loss[] = {"hp.verlust_muede", "hp.verlust_langeweile", "hp.verlust_haeufchen", "hp.verlust_dreckig"};
    setAll(c, loss, 4, 3);
    const char* const ln[] = {"schlaf.unruhig.satt", "schlaf.unruhig.spass", "schlaf.unruhig.hygiene", "schlaf.unruhig.fitness",
                              "schlaf.unruhig.hp_verlust"};
    setAll(c, ln, 5, 100);
    sim::setNum(c, "schlaf.unruhig.hp_boden", 0);
    sim::setNum(c, "allein.hp_verlust", 100);
    sim::setNum(c, "allein.hp_boden", 0);
    const char* const st[] = {"baby", "kind", "jugend", "erwachsen", "alt"};
    for (const char* s : st) {
        sim::setNum(c, std::string("alter.") + s + ".portion", 100);
        sim::setNum(c, std::string("alter.") + s + ".hygiene", 100);
    }
    sim::setNum(c, "alter.baby.hunger", 150);
    // Egg time as before the shortened default (2-4 min): the neutral fingerprints stay comparable with the frozen hashes.
    sim::setNum(c, "alter.ei_min", 15);
    sim::setNum(c, "alter.ei_max", 30);
    return c;
}

struct Fp {
    double deaths, lifeDays, minPerDay, eventsPerDay, looksPerDay;
};

void checkFingerprint(const sim::LevelResult& lr, const Fp* fp, const std::string& what) {
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        const Value& s = lr.profiles[pk].summary;
        const std::string name = what + " " + schema::kProfileKeys[pk];
        check(s.get("deaths")->asNum() == fp[pk].deaths, name + ": deaths = " + num(s.get("deaths")->asNum()) + ", soll " + num(fp[pk].deaths));
        const char* const keys[] = {"lifeDays", "minPerDay", "eventsPerDay", "looksPerDay"};
        const double want[] = {fp[pk].lifeDays, fp[pk].minPerDay, fp[pk].eventsPerDay, fp[pk].looksPerDay};
        for (int k = 0; k < 4; k++) {
            const double got = js::stringToNumber(js::toFixed(s.get(keys[k])->asNum(), 4));
            check(got == want[k], name + ": " + keys[k] + " = " + num(got) + ", soll " + num(want[k]));
        }
    }
}

sim::JobResult run(const SimConfig& c) {
    sim::JobOptions opt;
    opt.traces = false;
    return sim::runJob(c, opt);
}

void testNeutralNormal() {
    SimConfig c = neutralCfg();
    check(c.sim.simulation.seed == 1 && c.sim.simulation.laeufe == 100, "Seed 1, 100 Laeufe");
    const sim::JobResult r = run(c);
    // Fingerabdruck des Modells vor unruhiger Nacht, allein gelassen und den neuen Stufenfaktoren;
    // neu aufgenommen beim wartenden Haeufchen (Haeufchen nach Mahlzeit) und bei Haeufchen-Grenze
    // und Schmutz je Haeufchen (S8: Standardwerte der Haeufchen-Regeln, nicht neutralisiert) sowie
    // beim Bugfix der Heil-Buff-Dauer (N1: wirkt genau hp.medizin_dauer Minuten statt eine Minute
    // weniger; kein Regler, darum auch in den neutralen Werten; vorher abd0b2f4)
    // refrozen after the sleep rules (see the head of the file); before {0, 17.0158, 59.9156, 10.6488, 46.86}, {75, 8.7261, 34.6832,
    // 9.3975, 15.5565}, {100, 1.6229, 9.5157, 4.677, 4.422}
    // refrozen after "an executed cleaning wakes" (see the head of the file); before {0, 17.0158, 60.2441, 10.6906, 46.8124},
    // {75, 8.6742, 35.7057, 9.5508, 15.615}, {100, 1.6178, 9.4779, 4.6422, 4.4114}
    // refrozen after "the end waits in the daycare" (see the head of the file); before profile normal {79, 8.2458, 35.3972, 9.5643, 15.5943}
    const Fp fp[] = {{0, 17.0158, 59.9012, 10.6512, 46.7741}, {79, 8.2459, 35.397, 9.5643, 15.5942}, {100, 1.6178, 9.4779, 4.6422, 4.4114}};
    checkFingerprint(r.levels[0], fp, "Neutral Normal");
    const std::string h = sim::summaryHash(r.levels[0]);
    check(h == "8f7b3482", "Neutral Normal: Hash " + h + ", soll 8f7b3482");
}

void testNeutralLevels() {
    struct L {
        const char* key;
        int level;
        double pct;
        const char* hash;
        bool hasFp;
    };
    // seit dem Bugfix der Heil-Buff-Dauer (N1) neu eingefroren; vorher d1c1d548 / 89eefcfc
    // refrozen after the sleep rules (see the head of the file); before 0a9e12ad / 7155121c
    // refrozen after "an executed cleaning wakes" (see the head of the file); before e5fa2874 / 911bf772 and {0, 17.0158, 60.6962,
    // 11.1247, 46.8335}, {89, 7.1452, 36.0339, 9.9452, 15.4809}, {100, 1.3184, 9.169, 4.949, 4.4426}
    const L ls[] = {{"schwer", 1, 110, "0112da9b", true}, {"ultra", 2, 125, "fcf4bf72", false}};
    const Fp schwer[] = {{0, 17.0158, 60.4009, 11.0529, 46.8759}, {86, 7.5364, 35.7774, 9.8854, 15.5786}, {100, 1.3184, 9.169, 4.949, 4.4426}};
    for (const L& l : ls) {
        SimConfig c = neutralCfg();
        sim::setNum(c, "schwierigkeit.stufe", l.level);
        for (const char* f : {"abbau", "hp_verlust", "krankheit"}) {
            sim::setNum(c, std::string("schwierigkeit.") + l.key + "." + f, l.pct);
        }
        const sim::JobResult r = run(c);
        if (l.hasFp) checkFingerprint(r.levels[0], schwer, l.key);
        const std::string h = sim::summaryHash(r.levels[0]);
        check(h == l.hash, std::string(l.key) + ": Hash " + h + ", soll " + l.hash);
    }
}

// The defaults before the medicine rework: a sick pet refuses the pill on a strong deficit, the buff only stops the HP loss while a
// deficit exists, the random illness costs 60 % of the HP and is rare on Normal, Schwer and Ultra (100 %), Ultra HP loss 85 %. The rule
// code is unchanged, so these values must still give the hashes frozen before.
void setBeforeMedicineRework(SimConfig& c) {
    const std::pair<const char*, double> old[] = {{"hp.medizin_ablehnen", 1},
                                                  {"hp.medizin_modus", 1},
                                                  {"hp.krankheit_verlust", 60},
                                                  {"schwierigkeit.normal.krankheit", 100},
                                                  {"schwierigkeit.schwer.krankheit", 100},
                                                  {"schwierigkeit.ultra.krankheit", 100},
                                                  {"schwierigkeit.ultra.hp_verlust", 85}};
    for (const auto& e : old) sim::setNum(c, e.first, e.second);
}

void testDefaultHashes() {
    {
        // Neu eingefroren mit den Standardwerten Fragerunde K (Schwierigkeit Normal 80/70/100,
        // Schwer 120/85/100, Ultra 165/85/100; Jugend Hunger 130 %, Spieltrieb 150 %); vorher
        // f9028a9e bzw. 5b3e9649/3d31f320/954bea0c (Standardwerte Runde J und N1), davor
        // 92e3c1f1 bzw. db85e4e7/5b5cddb2/9d447b3e. Refrozen for the egg time 2-4 min (alter.ei_min/ei_max
        // defaults; before 4aad6d0b and 75c912bf/0d6b1d47/c8205975 with 15-30 min).
        // refrozen after "an executed cleaning wakes" (see the head of the file); before 28bf6d4c; then after "the end waits in the
        // daycare" (14 lives of the 100 end later); before 92eb579e; then after the baby portion 75 % (before a2b4369d, which the
        // explicit portion 50 % still gives); then after the medicine rework (before 9dd13c1d, which the values before it still give)
        const struct {
            double portion;
            bool beforeRework;
            const char* want;
        } cases[] = {{50, true, "a2b4369d"}, {75, true, "9dd13c1d"}, {50, false, "c133cbd7"}, {75, false, "fb41d700"}};
        for (const auto& k : cases) {
            SimConfig c;
            sim::setNum(c, "alter.baby.portion", k.portion);
            if (k.beforeRework) setBeforeMedicineRework(c);
            const std::string h = sim::summaryHash(run(c).levels[0]);
            check(h == k.want, std::string(k.beforeRework ? "Werte vor dem Medizin-Umbau" : "Standardwerte") + ", Baby-Portion " +
                                   num(k.portion) + ": Hash " + h + ", soll " + k.want);
        }
        check(SimConfig{}.bal.alter.baby.portion == 75, "Standard-Portion des Babys 75 %");
    }
    {
        // Leicht, Normal, Schwer, Ultra; default values, egg time 2-4 min, sleep rules, executed cleaning wakes (before cd93934c /
        // c587e412 / af9f31bc). With the baby portion 50 % Normal, Schwer and Ultra still give the hashes from before it (with the values
        // before the medicine rework, which also give the other old hashes).
        const struct {
            double portion;
            bool beforeRework;
            const char* want[4];
        } cases[] = {{50, true, {nullptr, "c4e18029", "bdb86942", "e850fecb"}},
                     {75, true, {"91a312b3", "8041a156", "3b8234f3", "c8d145a5"}},
                     {75, false, {"885a8421", "7022f84f", "b8a32e01", "f9f8aaea"}}};
        const int order[] = {game::kLevelEasy, 0, 1, 2};
        for (const auto& k : cases) {
            SimConfig c;
            if (k.beforeRework) setBeforeMedicineRework(c);
            sim::setNum(c, "schwierigkeit.stufe", 3);
            sim::setNum(c, "simulation.laeufe", 20);
            sim::setNum(c, "simulation.seed", 7);
            sim::setNum(c, "alter.baby.portion", k.portion);
            const sim::JobResult r = run(c);
            check(r.all && r.levels.size() == 4, "Alle: vier Stufen");
            for (size_t l = 0; l < r.levels.size() && l < 4; l++) {
                check(r.levels[l].level == order[l], "Alle: Reihenfolge Leicht, Normal, Schwer, Ultra");
                if (!k.want[l]) continue;
                const std::string h = sim::summaryHash(r.levels[l]);
                check(h == k.want[l], "Alle, Stufe " + std::to_string(order[l]) + ", Baby-Portion " + num(k.portion) + ": Hash " + h +
                                          ", soll " + k.want[l]);
            }
        }
    }
}

}  // namespace
}  // namespace test
}  // namespace tama

int main() {
    using namespace tama::test;
    const auto t0 = std::chrono::steady_clock::now();
    runCase("Zufallsgenerator: mulberry32 und seedFor wie im JS", testRng);
    runCase("JS-Mathematik: Math.round, Math.log, Math.cos bitgleich", testMath);
    runCase("Zahlformat: String(x) und toFixed wie im JS", testFormat);
    runCase("Schema: eindeutige Pfade, Standardwerte im Bereich und auf Schrittweite", testSchema);
    configCases();
    runCase("Neutrale Werte: Fingerabdruck der Kennzahlen unveraendert (Seed 1, 100 Laeufe), Hash 8f7b3482", testNeutralNormal);
    runCase("Schwierigkeit: Fingerabdruck Schwer 110/110/110 (0112da9b) und Ultra 125/125/125 (fcf4bf72)", testNeutralLevels);
    runCase("Standardwerte: Hash mit Baby-Portion 75 % (und 50 %); Stufe Alle (Seed 7, 20 Laeufe) je Stufe", testDefaultHashes);
    ruleCases();
    reglerCases();
    consoleCases();
    saveCases();
    offCases();
    easyCases();
    long passed = 0, failed = 0;
    int cases = 0, failedCases = 0;
    totals(passed, failed, cases, failedCases);
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("\n%d Faelle (%d fehlgeschlagen), %ld Pruefungen ok, %ld fehlgeschlagen, %.1f s\n", cases, failedCases, passed,
                failed, s);
    return failed ? 1 : 0;
}
