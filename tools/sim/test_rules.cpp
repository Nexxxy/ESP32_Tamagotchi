// Tests: Regeln, Laeufe, Statistik und Beispiel-Laeufe des Simulators (uebernommen aus den
// frueheren Node-Tests des JS-Rechenkerns). Die Pruefungen rechnen die Regeln aus dem
// Beispiel-Lauf (Trace: Werte und Zustand je Minute, Aktionen, Haeufchen, Planungen der
// Haeufchen-Uhr, unruhige Naechte) nach. Zustandsbits je Minute: 0-2 Zustand (0 wach,
// 1 Nachtschlaf, 2 Nickerchen, 3 Betreuung, 4 Ei), 8 Licht, 16 krank, 32 Heil-Buff,
// 64 unruhige Nacht, 128 allein gelassen. Aktions-Codes: 0-7 Aktionen des Kindes
// (0 Fuettern, 6 Betreuung), 8 Kuchen, 9 Zufallskrankheit, 10 Geweckt.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "src/core/game/game.h"
#include "src/core/rng/jsmath.h"
#include "src/core/rng/rng.h"
#include "tools/sim/config.h"
#include "tools/sim/jsfmt.h"
#include "tools/sim/sim.h"
#include "tools/sim/test_life.h"
#include "tools/sim/test_util.h"

namespace tama {
namespace test {

namespace {

constexpr int kAktiv = 0, kNormal = 1, kFaul = 2;
const char* const kStages[] = {"baby", "kind", "jugend", "erwachsen", "alt"};
const char* profileName(int pk) { return schema::kProfileKeys[pk]; }

// Regeln und Kind-Modelle einer Konfiguration (JS: compile(cfg, pk) je Profil).
struct Compiled {
    game::Rules R;
    sim::KidRules K[schema::kProfileCount];
    explicit Compiled(const SimConfig& c) {
        game::compile(c.bal, R);
        for (int pk = 0; pk < schema::kProfileCount; pk++) sim::compileKid(c, R, pk, K[pk]);
    }
};

// Ein Leben mit Beispiel-Lauf (JS: simulateRun(cfg, pk, seed, { trace: true, agg })).
sim::Trace simulate(const Compiled& C, int pk, uint32_t seed, sim::Agg* agg = nullptr) {
    sim::Trace tr;
    sim::Agg scratch;
    sim::runLife(C.R, C.K[pk], seed, agg ? *agg : scratch, &tr);
    return tr;
}

uint32_t seed(int run) { return rng::seedFor(1, run); }

std::string runName(int pk, int r) { return std::string(profileName(pk)) + " Lauf " + std::to_string(r); }

// Stress-Konfiguration fuer die Boden-Tests: keine Zufallskrankheit, Kuchen kostet kein HP.
SimConfig stressCfg(const std::vector<std::pair<const char*, double>>& edits) {
    SimConfig c;
    sim::setNum(c, "hp.krankheit_chance", 0);
    sim::setNum(c, "aktionen.kuchen_hp", 0);
    for (const auto& e : edits) sim::setNum(c, e.first, e.second);
    return c;
}

int mode(const sim::Trace& tr, int t) { return tr.state[static_cast<size_t>(t)] & 7; }
int minuteOfDay(const sim::Trace& tr, int t) { return (static_cast<int>(tr.startMin) + t) % 1440; }

// HP faellt in den Abschnitten mit gesetztem Zustandsbit nie unter min(HP beim Eintritt, Boden).
// Zaehlt Abschnitte (n) und davon solche mit HP am Boden (hit).
void checkFloor(const sim::Trace& tr, int bit, double boden, const std::string& what, int& n, int& hit) {
    for (int j = 0; j < tr.len; j++) {
        if (!(tr.state[static_cast<size_t>(j)] & bit)) continue;
        const int s = j;
        while (j < tr.len && (tr.state[static_cast<size_t>(j)] & bit)) j++;
        const int e = j;
        if (s == 0) {
            check(false, what + ": ab Minute 0");
            continue;
        }
        const double floor = std::min<double>(tr.hp[static_cast<size_t>(s - 1)], boden);  // HP beim Eintritt
        double lo = std::numeric_limits<double>::infinity();
        for (int k = s; k < e; k++) {
            const double hp = tr.hp[static_cast<size_t>(k)];
            if (hp < floor - 1e-3) {
                check(false, what + ": HP " + num(hp) + " < Boden " + num(floor) + " (Minute " + std::to_string(k) + ", Eintritt " +
                                 std::to_string(s) + ")");
                break;
            }
            lo = std::min(lo, hp);
        }
        n++;
        if (floor > 0 && lo <= floor + 0.01) hit++;
    }
}

/* ------------------------------------------------------------------ Schwierigkeit */

void testLevelFactors() {
    SimConfig c;
    sim::setNum(c, "schwierigkeit.stufe", 1);
    sim::setNum(c, "schwierigkeit.schwer.abbau", 150);
    sim::setNum(c, "schwierigkeit.schwer.hp_verlust", 80);
    sim::setNum(c, "schwierigkeit.schwer.krankheit", 200);
    for (const char* k : {"leicht", "normal", "ultra"}) {
        for (const char* f : {"abbau", "hp_verlust", "krankheit"}) sim::setNum(c, std::string("schwierigkeit.") + k + "." + f, 50);
    }
    game::Rules K, K0;
    game::compile(c.bal, K);
    game::compile(SimConfig{}.bal, K0);
    auto near = [](double a, double b, const std::string& what) { check(std::fabs(a - b) < 1e-12, what + ": " + num(a) + " statt " + num(b)); };
    const Balance& b = c.bal;
    near(K.rSatt, 1.5 / b.abbau.satt, "Satt-Abbau");
    near(K.rFit, 1.5 / b.abbau.fitness, "Fitness-Abbau");
    near(K.rSpass, 1.5 / b.abbau.spass, "Spass-Abbau");
    near(K.rHyg, 1.5 / b.abbau.hygiene, "Hygiene-Abbau");
    near(K.poopDrain, 1.5 * b.hygiene.haeufchen_abbau / 60, "Schmutz je Haeufchen");
    check(K.poopMax == K0.poopMax && K.poopMax == static_cast<int>(b.hygiene.haeufchen_max), "Haeufchen hoechstens");
    near(K.loss[game::kCauseHunger], 0.8 * b.hp.verlust_hunger / 60, "HP-Verlust Hunger");
    near(K.loss[game::kCauseDirt], 0.8 * b.hp.verlust_dreckig / 60, "HP-Verlust Schmutz");
    // Schwer 200 % against the default Normal factor of 300 %
    for (int s = 1; s <= game::kStageCount; s++) near(K.krankP[s], K0.krankP[s] * 200 / 300, "Krankheit Stufe " + std::to_string(s));
    // unberuehrt: Kuchen-HP, Wecken, Aktionswirkungen, Erholung
    const struct {
        const char* name;
        double a, b;
    } same[] = {{"kuchenHp", K.kuchenHp, K0.kuchenHp},    {"weckFit", K.weckFit, K0.weckFit},       {"fishSatt", K.fishSatt, K0.fishSatt},
                {"playSpass", K.playSpass, K0.playSpass}, {"playCost", K.playCost, K0.playCost},    {"sauberHyg", K.sauberHyg, K0.sauberHyg},
                {"badenHyg", K.badenHyg, K0.badenHyg},    {"heal", K.heal, K0.heal},                {"medHp", K.medHp, K0.medHp}};
    for (const auto& x : same) check(x.a == x.b, x.name);
    // Standard (Normal 80 %, Standardwerte Fragerunde K)
    check(K0.rSatt == 0.8 / SimConfig{}.bal.abbau.satt, "Normal 80 %");
    check(K.level == 1 && K0.level == 0, "gerechnete Stufe");
}

void testLevelAllCompile() {
    // Einzelrechnung mit „Alle“ (ohne Job) nimmt die Normal-Faktoren
    SimConfig c;
    sim::setNum(c, "schwierigkeit.stufe", 3);
    game::Rules K, K0;
    game::compile(c.bal, K);
    game::compile(SimConfig{}.bal, K0);
    check(K.rSatt == K0.rSatt && K.poopDrain == K0.poopDrain && K.loss[0] == K0.loss[0] && K.krankP[1] == K0.krankP[1],
          "compile mit Alle = Normal");
    check(K.level == 0, "gerechnete Stufe Normal");
}

/* ------------------------------------------------------------------ Job */

std::string traceJson(const sim::Trace& t) {
    std::string s;
    sim::appendTraceJson(s, t);
    return s;
}

struct Counted {
    sim::JobResult job;
    long calls = 0, done = 0, total = 0;
};

Counted runCounted(const SimConfig& c, bool traces) {
    Counted out;
    sim::JobOptions opt;
    opt.traces = traces;
    opt.progress = [&out](long d, long t) {
        out.calls++;
        out.done = d;
        out.total = t;
    };
    out.job = sim::runJob(c, opt);
    return out;
}

void testJobAll() {
    SimConfig c;
    sim::setNum(c, "simulation.laeufe", 20);
    sim::setNum(c, "schwierigkeit.stufe", 3);
    const Counted all = runCounted(c, true);
    const sim::JobResult& job = all.job;
    check(all.total == 20 * 4 * 3, "Fortschritt deckt alle Stufen ab: " + std::to_string(all.total));
    check(all.done == all.total, "done != total");
    check(all.calls >= 100, "Fortschritt: zu wenige Meldungen " + std::to_string(all.calls));
    check(job.all && job.levels.size() == 4, "vier Stufen");
    if (job.levels.size() != 4) return;
    // Reihenfolge Leicht, Normal, Schwer, Ultra (Nummern 4, 0, 1, 2)
    const int order[] = {4, 0, 1, 2};
    for (int i = 0; i < 4; i++) check(job.levels[static_cast<size_t>(i)].level == order[i], "Reihenfolge der Stufen");
    const Value cmp = sim::comparison(c, job);
    const Value* lv = cmp.isObj() ? cmp.get("levels") : nullptr;
    check(lv && lv->items().size() == 4, "Vergleich: vier Stufen");
    if (!lv || lv->items().size() != 4) return;
    // Standardwerte Fragerunde K, Leicht mit eigenen Faktoren
    const char* const factors[] = {"{\"abbau\":50,\"hp_verlust\":50,\"krankheit\":100}",
                                   "{\"abbau\":80,\"hp_verlust\":70,\"krankheit\":300}",
                                   "{\"abbau\":120,\"hp_verlust\":85,\"krankheit\":300}",
                                   "{\"abbau\":165,\"hp_verlust\":90,\"krankheit\":300}"};
    for (int i = 0; i < 4; i++) {
        const Value& l = lv->items()[static_cast<size_t>(i)];
        const std::string what = "Stufe " + std::to_string(order[i]);
        check(l.get("stufe")->asNum() == order[i], "Vergleich: " + what);
        check(l.get("factors")->toJson() == factors[i], "Faktoren " + what + ": " + l.get("factors")->toJson());
    }
    for (int i = 0; i < 4; i++) {
        SimConfig ci = c;
        sim::setNum(ci, "schwierigkeit.stufe", order[i]);
        const sim::JobResult single = runCounted(ci, true).job;
        const sim::LevelResult& res = job.levels[static_cast<size_t>(i)];
        const sim::LevelResult& one = single.levels[0];
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            const std::string what = "Stufe " + std::to_string(order[i]) + " " + profileName(pk);
            const sim::ProfileResult &a = res.profiles[pk], &b = one.profiles[pk];
            check(a.summary.toJson() == b.summary.toJson(), what);
            check(lv->items()[static_cast<size_t>(i)].get("profiles")->get(profileName(pk))->toJson() == b.summary.toJson(),
                  what + " (Vergleich)");
            check(a.hasFirst && a.first.len > 0, what + ": Beispiel-Lauf fehlt");
            check(a.deathRun == b.deathRun, what + ": Todes-Lauf");
            check(traceJson(a.first) == traceJson(b.first), what + ": Beispiel-Lauf");
            check(a.hasDeath == b.hasDeath && (!a.hasDeath || traceJson(a.death) == traceJson(b.death)), what + ": Todes-Beispiel");
        }
        check(sim::summaryHash(res) == sim::summaryHash(one), "Stufe " + std::to_string(order[i]) + ": Hash");
    }
    // eine Stufe: kein Vergleich, nur diese Stufe
    SimConfig c1 = c;
    sim::setNum(c1, "schwierigkeit.stufe", 1);
    const Counted j1 = runCounted(c1, false);
    check(sim::comparison(c1, j1.job).isNull(), "eine Stufe: kein Vergleich");
    check(j1.total == 20 * 3, "eine Stufe: total");
    check(j1.job.levels.size() == 1 && j1.job.levels[0].level == 1, "eine Stufe: levels");
}

/* ------------------------------------------------------------------ Unruhige Nacht, allein */

void testRestlessFloor() {
    const SimConfig c = stressCfg({{"schlaf.unruhig.hp_boden", 40},
                                   {"schlaf.unruhig.hp_verlust", 200},
                                   {"schlaf.unruhig.satt", 200},
                                   {"schlaf.unruhig.spass", 200},
                                   {"schlaf.unruhig.hygiene", 200}});
    const std::unique_ptr<Compiled> C(new Compiled(c));
    int n = 0, hit = 0;
    for (int pk : {kNormal, kFaul}) {
        for (int r = 0; r < 40; r++) {
            const sim::Trace tr = simulate(*C, pk, seed(r));
            checkFloor(tr, 64, 40, runName(pk, r), n, hit);
            for (int j = 0; j < tr.len; j++) {
                if ((tr.state[static_cast<size_t>(j)] & 64) && mode(tr, j) != 0) {
                    check(false, runName(pk, r) + ": unruhige Nacht, aber Tier nicht wach (Minute " + std::to_string(j) + ")");
                    break;
                }
            }
        }
    }
    note(std::to_string(n) + " unruhige Naechte, davon " + std::to_string(hit) + " mit HP am Boden");
    check(n >= 10 && hit >= 1, "Test ohne Aussagekraft");
}

void testAlone() {
    // Allein-Schutz ist standardmaessig aus (Schutz je Tag 0): hier mit dem alten Tagesbudget 360 min.
    // Ohne Kontroll-Blick (alter Wert 0): dessen Licht aus am Ende ist eine Aktion ohne Blick, die
    // Pruefung unten nimmt jede Aktion als Blick.
    const SimConfig c = stressCfg({{"allein.hp_boden", 30},
                                   {"allein.hp_verlust", 200},
                                   {"allein.max_pro_tag", 360},
                                   {"profile.normal.verhalten.nacht_licht", 0},
                                   {"profile.faul.verhalten.nacht_licht", 0}});
    const int ab = static_cast<int>(c.bal.allein.ab), max = static_cast<int>(c.bal.allein.max_pro_tag);
    const std::unique_ptr<Compiled> C(new Compiled(c));
    int n = 0, hit = 0;
    for (int pk : {kNormal, kFaul}) {
        for (int r = 0; r < 40; r++) {
            const sim::Trace tr = simulate(*C, pk, seed(r));
            const std::string what = runName(pk, r);
            checkFloor(tr, 128, 30, what, n, hit);
            std::map<int, int> perDay;
            for (int j = 0; j < tr.len; j++) {
                const int st = tr.state[static_cast<size_t>(j)];
                if (!(st & 128)) continue;
                // Zustand im Trace = Ende der Minute (Abgabe in die Betreuung kommt nach der Allein-Pruefung):
                // in Betreuung sicher nur, wenn schon die Minute davor in Betreuung endete
                if ((st & 7) == 3 && j > 0 && mode(tr, j - 1) == 3) check(false, what + ": allein in der Betreuung (Minute " + std::to_string(j) + ")");
                if (st & 64) check(false, what + ": allein in der unruhigen Nacht (Minute " + std::to_string(j) + ")");
                perDay[(static_cast<int>(tr.startMin) + j) / 1440]++;
            }
            for (const auto& d : perDay) {
                if (d.second > max) check(false, what + ": Tag " + std::to_string(d.first) + ": " + std::to_string(d.second) + " min allein > " + std::to_string(max));
            }
            for (size_t k = 0; k + 1 < tr.acts.size(); k += 2) {
                const int t = tr.acts[k], code = tr.acts[k + 1];
                if (code > 8) continue;  // Zufallskrankheit, Geweckt: kein Blick
                for (int j = t + 1; j < std::min(tr.len, t + ab); j++) {
                    if (tr.state[static_cast<size_t>(j)] & 128) {
                        check(false, what + ": allein " + std::to_string(j - t) + " min nach Blick (Minute " + std::to_string(j) + ")");
                        break;
                    }
                }
            }
        }
    }
    note(std::to_string(n) + " Allein-Phasen, davon " + std::to_string(hit) + " mit HP am Boden");
    check(n >= 10 && hit >= 1, "Test ohne Aussagekraft");
}

/* ------------------------------------------------------------------ Erster Blick nach unruhiger Nacht */

void testMorningLook() {
    // keine Zufallskrankheit: HP aendert sich in der Blick-Minute vor den Aktionen hoechstens um eine Minute Verlust
    const SimConfig c = stressCfg({});
    const std::unique_ptr<Compiled> C(new Compiled(c));
    const int morgenAb = static_cast<int>(c.sim.tagesabschnitte.morgen_ab);
    const char* const labels[] = {"HP", "Satt", "Fitness", "Spass", "Hygiene"};
    long caps = 0, noLook = 0, raised = 0, handoff = 0;
    for (int pk : {kNormal, kFaul}) {
        for (int r = 0; r < 40; r++) {
            sim::Agg A;
            const sim::Trace tr = simulate(*C, pk, seed(r), &A);
            const std::string what = runName(pk, r);
            std::vector<int> looks;  // Minuten mit Aktion eines Blicks (Codes 0-8)
            for (size_t k = 0; k + 1 < tr.acts.size(); k += 2) {
                if (tr.acts[k + 1] <= 8) looks.push_back(tr.acts[k]);
            }
            for (int n : tr.nights) {
                check(minuteOfDay(tr, n) == morgenAb, what + ": Nacht nicht bei \"Morgen ab\"");
                check(n > 0 && (tr.state[static_cast<size_t>(n - 1)] & 64), what + ": Nacht ohne unruhige Vorminute (Minute " + std::to_string(n) + ")");
            }
            std::vector<double> delays;
            for (size_t q = 0; q + 5 < tr.morning.size(); q += 6) {
                const int t = static_cast<int>(tr.morning[q]);
                const double* cap = &tr.morning[q + 1];
                const std::string at = " (Minute " + std::to_string(t) + ")";
                // zugehoerige Nacht: letzte "Morgen ab"-Minute davor; dazwischen kein Blick
                int n = -1;
                for (int x : tr.nights) {
                    if (x <= t) n = x;
                }
                check(n >= 0, what + ": Erfassung ohne Nacht" + at);
                if (n < 0) continue;
                bool between = false, atLook = false;
                for (int x : looks) {
                    between = between || (x >= n && x < t);
                    atLook = atLook || x == t;
                }
                check(!between, what + ": Blick zwischen \"Morgen ab\" und Erfassung" + at);
                check(atLook, what + ": Erfassung ohne Blick-Aktion" + at);
                delays.push_back(t - n);
                // Zustand vor den Aktionen = Ende der Vorminute plus hoechstens eine Minute Abbau/Verlust
                // (Hygiene: Abbau plus Schmutz der liegenden Haeufchen, zusammen unter 1 je Minute)
                const size_t p = static_cast<size_t>(t - 1);
                const double before[5] = {tr.hp[p], tr.satt[p], tr.fit[p], tr.spass[p], tr.hyg[p]};
                for (int k = 0; k < 5; k++) {
                    check(std::fabs(cap[k] - before[k]) <= 1, what + ": " + labels[k] + " " + num(cap[k]) + " statt ~" + num(before[k]) + at);
                }
                // nach den Aktionen (Trace-Stand der Blick-Minute) ist Satt bzw. Spass oft hoeher: Beleg fuer "vorher"
                const size_t ts = static_cast<size_t>(t);
                if (tr.satt[ts] > cap[1] + 5 || tr.spass[ts] > cap[3] + 5) raised++;
                for (size_t k = 0; k + 1 < tr.acts.size(); k += 2) {
                    if (tr.acts[k] == t && tr.acts[k + 1] == 6) handoff++;
                }
            }
            const size_t nCap = tr.morning.size() / 6;
            bool aggOk = true;
            for (int k = 0; k < 5; k++) {
                std::vector<double> col;
                for (size_t q = 0; q + 5 < tr.morning.size(); q += 6) col.push_back(tr.morning[q + 1 + static_cast<size_t>(k)]);
                aggOk = aggOk && col == A.morning[k];
            }
            check(aggOk, what + ": Aggregat != Trace");
            check(A.morningDelay == delays, what + ": Verzoegerung");
            check(A.morningNoLook == static_cast<double>(tr.nights.size() - nCap), what + ": Naechte ohne Blick");
            const Value s = sim::summarize(A);
            const Value& m = *s.get("morning");
            check(m.get("nights")->asNum() == static_cast<double>(nCap), what + ": erfasste Naechte");
            if (!nCap) {
                bool allNull = m.get("delay")->isNull();
                for (const Value& v : m.get("mean")->items()) allNull = allNull && v.isNull();
                check(allNull, what + ": Mittel ohne erfasste Nacht");
            }
            caps += static_cast<long>(nCap);
            noLook += static_cast<long>(A.morningNoLook);
        }
    }
    note(std::to_string(caps) + " erfasste Naechte (" + std::to_string(raised) + " mit Aktion danach, " + std::to_string(handoff) +
         " davon Betreuung), " + std::to_string(noLook) + " ohne Blick");
    check(caps >= 10 && raised >= 1 && noLook >= 1, "Test ohne Aussagekraft");
}

void testMorningAfterSleep() {
    // Taghell vor "Morgen ab": das Tier wacht nach dem Nachtschlaf noch in der unruhigen Phase auf
    SimConfig c;
    sim::setNum(c, "schlaf.taghell_ab", 6 * 60);
    const std::unique_ptr<Compiled> C(new Compiled(c));
    const int schonAb = static_cast<int>(c.bal.schlaf.schonzeit_ab), morgenAb = static_cast<int>(c.sim.tagesabschnitte.morgen_ab);
    long counted = 0, sleptLn = 0;
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        for (int r = 0; r < 30; r++) {
            const sim::Trace tr = simulate(*C, pk, seed(r));
            const std::string what = runName(pk, r);
            // Nachtschlaf (Stand am Minutenende) in der Schonzeit seit dem letzten Schonzeit-Beginn vor Minute n
            auto slept = [&](int n) {
                int s = n;
                while (s > 0 && minuteOfDay(tr, s) != schonAb) s--;
                for (int j = s; j < n; j++) {
                    if (mode(tr, j) == 1 && C->R.schon.has(minuteOfDay(tr, j))) return true;
                }
                return false;
            };
            for (int n : tr.nights) {
                check(!slept(n), what + ": Nacht mit Nachtschlaf erfasst (Minute " + std::to_string(n) + ")");
                counted++;
            }
            // Gegenprobe: unruhig wach bei "Morgen ab" nach Nachtschlaf (frueher faelschlich erfasst)
            for (int j = 1; j < tr.len; j++) {
                if (minuteOfDay(tr, j) == morgenAb && (tr.state[static_cast<size_t>(j)] & 64) && slept(j)) {
                    sleptLn++;
                    check(std::find(tr.nights.begin(), tr.nights.end(), j) == tr.nights.end(),
                          what + ": Schlafnacht in nights (Minute " + std::to_string(j) + ")");
                }
            }
        }
    }
    note(std::to_string(counted) + " erfasste Naechte, " + std::to_string(sleptLn) + " Schlafnaechte mit unruhigem Morgen nicht erfasst");
    check(sleptLn >= 10, "Test ohne Aussagekraft: " + std::to_string(sleptLn) + " Schlafnaechte");
}

/* ------------------------------------------------------------------ Haeufchen-Uhr */

// Stufe (1-5) zur Minute t eines Beispiel-Laufs, wie in der Simulation (ends[s-1] <= t < ends[s]).
int stageAt(const sim::Trace& tr, int t) {
    int s = 0;
    while (s < 5 && t >= tr.ends[static_cast<size_t>(s)]) s++;
    return s;
}

struct PoopCnt {
    long plans = 0, poops = 0, withMeal = 0, betr = 0, waited = 0, waitBetr = 0, waitEnd = 0, multiMeal = 0, stageSwitch = 0, skipped = 0;
    std::set<std::string> drawn;
    std::string text() const {
        return std::to_string(plans) + " Planungen, " + std::to_string(poops) + " Haeufchen; Ablauf mit Mahlzeit " + std::to_string(withMeal) +
               ", in Betreuung " + std::to_string(betr) + "; gewartet " + std::to_string(waited) + " (davon mit mehreren Mahlzeiten " +
               std::to_string(multiMeal) + "), in Betreuung verfallen " + std::to_string(waitBetr) + ", bis Lebensende " +
               std::to_string(waitEnd) + "; Stufenwechsel im Abstand " + std::to_string(stageSwitch) + "; an der Grenze uebersprungen " +
               std::to_string(skipped);
    }
};

/**
 * Prueft die Haeufchen-Uhr eines Beispiel-Laufs gegen die Regel (aus Planungen, Mahlzeiten und Zustand
 * nachgerechnet): Planung (Minute t, Abstand d) -> Ablauf E = t + d. In der Betreuung verfaellt der Ablauf
 * (neue Planung bei E). Mit richtiger Mahlzeit in [t, E) Haeufchen bei E, neue Planung bei E. Ohne wartet
 * es: erste Mahlzeit m >= E (Mahlzeit im Blick nach Schritt 3), Haeufchen bei P = m + max(1, Verzoegerung)
 * (in der Betreuung verfaellt es), neue Planung bei P; keines dazwischen, auch bei mehreren Mahlzeiten.
 * Liegen bei E bzw. P schon "Haeufchen hoechstens" viele, bleibt es weg, die Uhr startet trotzdem neu.
 * Ohne Mahlzeit bis Lebensende: keine Planung, kein Haeufchen mehr.
 */
void checkPoopClock(const SimConfig& c, const sim::Trace& tr, const std::string& what, PoopCnt& cnt) {
    const double sp = c.bal.hygiene.haeufchen_streuung / 100, delay = std::max(1.0, c.bal.hygiene.haeufchen_nach_mahlzeit);
    const int maxPoops = static_cast<int>(c.bal.hygiene.haeufchen_max);
    const std::vector<int32_t>& pl = tr.poopPlans;
    check(pl.size() >= 2, what + ": keine Planung");
    if (pl.size() < 2) return;
    check(pl[0] == tr.ends[0], what + ": Uhr startet nicht beim Schluepfen");
    std::vector<int> meals, poopList;
    for (size_t k = 0; k + 1 < tr.acts.size(); k += 2) {
        if (tr.acts[k + 1] == 0) meals.push_back(tr.acts[k]);
    }
    for (size_t k = 0; k < tr.poops.size(); k += 2) poopList.push_back(tr.poops[k]);
    const std::set<int> poopAt(poopList.begin(), poopList.end());
    // liegende Haeufchen beim Haeufchen-Schritt der Minute t: erschienen vorher, weggemacht fruehestens
    // in t (Wegmachen kommt nach dem Haeufchen-Schritt)
    auto lyingAt = [&](int t) {
        int n = 0;
        for (size_t k = 0; k + 1 < tr.poops.size(); k += 2) n += tr.poops[k] < t && tr.poops[k + 1] >= t ? 1 : 0;
        return n;
    };
    auto inBetr = [&](int t) { return mode(tr, t - 1) == 3 && mode(tr, t) == 3; };
    auto outBetr = [&](int t) { return mode(tr, t - 1) != 3 && mode(tr, t) != 3; };
    constexpr int kNone = -1;
    std::set<int> replans;
    for (size_t q = 0; q + 1 < pl.size(); q += 2) {
        const int t = pl[q], d = pl[q + 1], s = stageAt(tr, t);
        const double A = sim::getNum(c, std::string("alter.") + kStages[s - 1] + ".haeufchen_alle");
        const int next = q + 2 < pl.size() ? pl[q + 2] : kNone;
        const std::string at = " (Planung Minute " + std::to_string(t) + ")";
        if (next != kNone) replans.insert(next);
        const double lo = js::round(A * (1 - sp));
        check(d >= lo && d <= A, what + ": Abstand " + std::to_string(d) + " ausserhalb [" + num(lo) + ", " + num(A) + "] (Stufe " +
                                     std::to_string(s) + ", Minute " + std::to_string(t) + ")");
        if (d == A) cnt.drawn.insert("max");
        else if (d <= lo + 1) cnt.drawn.insert("min");
        cnt.plans++;
        const int E = t + d;
        if (E >= tr.len) {
            check(next == kNone, what + ": Planung nach Lebensende" + at);
            continue;
        }
        if (stageAt(tr, E) != s) cnt.stageSwitch++;
        if (inBetr(E)) {
            check(!poopAt.count(E), what + ": Haeufchen in der Betreuung (Minute " + std::to_string(E) + ")");
            check(next == E, what + ": Ablauf in der Betreuung, keine neue Planung" + at);
            cnt.betr++;
            continue;
        }
        if (!outBetr(E)) {  // Betreuung wechselt
            check(next == kNone || next >= E, what + ": Planung vor Ablauf" + at);
            continue;
        }
        if (std::any_of(meals.begin(), meals.end(), [&](int m) { return m >= t && m < E; })) {
            check(next == E, what + ": naechste Planung nicht beim Haeufchen" + at);
            if (lyingAt(E) >= maxPoops) {
                check(!poopAt.count(E), what + ": Haeufchen trotz Grenze (Minute " + std::to_string(E) + ")");
                cnt.skipped++;
            } else {
                check(poopAt.count(E) > 0, what + ": Haeufchen fehlt nach Mahlzeit (Minute " + std::to_string(E) + ")");
                cnt.withMeal++;
            }
            continue;
        }
        // ohne Mahlzeit: Haeufchen wartet auf die naechste Mahlzeit
        check(!poopAt.count(E), what + ": Haeufchen ohne Mahlzeit (Minute " + std::to_string(E) + ")");
        const auto mi = std::find_if(meals.begin(), meals.end(), [&](int x) { return x >= E; });
        const double P = mi == meals.end() ? std::numeric_limits<double>::infinity() : *mi + delay;
        for (int p : poopList) {
            if (p > E && p < P) {
                check(false, what + ": Haeufchen in der Wartezeit (Minute " + std::to_string(p) + ")" + at);
                break;
            }
        }
        if (P >= tr.len) {
            check(next == kNone, what + ": neue Planung ohne Mahlzeit bis Lebensende" + at);
            cnt.waitEnd++;
            continue;
        }
        const int Pi = static_cast<int>(P), m = *mi;
        check(next == Pi, what + ": naechste Planung nicht " + num(delay) + " min nach der Mahlzeit (Minute " + std::to_string(m) + ")" + at);
        if (std::any_of(meals.begin(), meals.end(), [&](int x) { return x > m && x < Pi; })) cnt.multiMeal++;
        if (inBetr(Pi)) {
            check(!poopAt.count(Pi), what + ": wartendes Haeufchen in der Betreuung (Minute " + std::to_string(Pi) + ")");
            cnt.waitBetr++;
        } else if (outBetr(Pi)) {
            if (lyingAt(Pi) >= maxPoops) {
                check(!poopAt.count(Pi), what + ": wartendes Haeufchen trotz Grenze (Minute " + std::to_string(Pi) + ")");
                cnt.skipped++;
            } else {
                check(poopAt.count(Pi) > 0, what + ": wartendes Haeufchen fehlt (Minute " + std::to_string(Pi) + ")");
                cnt.waited++;
            }
        }
    }
    // nach dem Haeufchen-Schritt einer Erscheinungsminute (die vorher liegenden plus das neue) hoechstens maxPoops
    for (int a : poopList) {
        if (lyingAt(a) + 1 > maxPoops) {
            check(false, what + ": mehr als " + std::to_string(maxPoops) + " Haeufchen liegen (Minute " + std::to_string(a) + ")");
            break;
        }
    }
    for (int p : poopList) check(replans.count(p) > 0, what + ": Haeufchen ohne Neuplanung der Uhr (Minute " + std::to_string(p) + ")");
    cnt.poops += static_cast<long>(poopList.size());
}

void testPoopClock() {
    // checkPoopClock kennt die Grenze nachts (schlaf.haeufchen_nacht_max, eigener Test in
    // test_regler.cpp) nicht: hier aus (alter Wert 0)
    SimConfig c;
    sim::setNum(c, "schlaf.haeufchen_nacht_max", 0);
    const double want[] = {60, 180, 240, 300, 360};
    for (int s = 0; s < 5; s++) {
        check(sim::getNum(c, std::string("alter.") + kStages[s] + ".haeufchen_alle") == want[s], std::string("Standard-Abstand ") + kStages[s]);
    }
    check(c.bal.hygiene.haeufchen_streuung == 15, "Standard-Streuung");
    check(c.bal.hygiene.haeufchen_nach_mahlzeit == 30, "Standard Haeufchen nach Mahlzeit");
    const std::unique_ptr<Compiled> C(new Compiled(c));
    PoopCnt n;
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        for (int r = 0; r < 30; r++) checkPoopClock(c, simulate(*C, pk, seed(r)), runName(pk, r), n);
    }
    note(n.text());
    check(n.withMeal >= 100 && n.waited >= 10 && n.multiMeal >= 1 && n.betr >= 1 && n.stageSwitch >= 10, "Test ohne Aussagekraft");
    check(n.drawn.count("max") && n.drawn.count("min"), "Wuerfel deckt den Bereich nicht ab");
}

void testPoopDelay() {
    for (double dl : {0.0, 120.0}) {
        SimConfig c;
        sim::setNum(c, "schlaf.haeufchen_nacht_max", 0);  // wie testPoopClock
        sim::setNum(c, "hygiene.haeufchen_nach_mahlzeit", dl);
        const std::unique_ptr<Compiled> C(new Compiled(c));
        PoopCnt n;
        for (int pk : {kAktiv, kNormal}) {
            for (int r = 0; r < 15; r++) checkPoopClock(c, simulate(*C, pk, seed(r)), num(dl) + " min " + runName(pk, r), n);
        }
        note(num(dl) + " min: " + n.text());
        check(n.withMeal >= 50 && n.waited >= 5, num(dl) + " min: Test ohne Aussagekraft");
    }
}

void testPoopNoMeal() {
    // Kind fuettert nie Fisch/Knochen (Kuchen zaehlt nicht als Mahlzeit)
    SimConfig c;
    sim::setNum(c, "profile.aktiv.reaktion.fuettern_unter", 0);
    // Medizin-Ablehnung aus: sonst fuettert das Kind, wenn das hungrige kranke Tier die Pille ablehnt
    sim::setNum(c, "hp.medizin_ablehnen", 0);
    {
        const std::unique_ptr<Compiled> C(new Compiled(c));
        PoopCnt n;
        for (int r = 0; r < 10; r++) {
            const sim::Trace tr = simulate(*C, kAktiv, seed(r));
            bool fed = false;
            for (size_t k = 1; k < tr.acts.size(); k += 2) fed = fed || tr.acts[k] == 0;
            check(!fed, "Lauf " + std::to_string(r) + ": trotzdem gefuettert");
            check(tr.poops.empty(), "Lauf " + std::to_string(r) + ": Haeufchen ohne Mahlzeit");
            checkPoopClock(c, tr, "ohne Mahlzeit Lauf " + std::to_string(r), n);
        }
        check(n.waitEnd >= 10, "Uhr wartet nicht bis Lebensende: " + n.text());
    }
    // Streuung 0: jeder Abstand genau der Stufenwert
    SimConfig c0;
    sim::setNum(c0, "hygiene.haeufchen_streuung", 0);
    sim::setNum(c0, "alter.kind.haeufchen_alle", 135);
    const std::unique_ptr<Compiled> C0(new Compiled(c0));
    for (int r = 0; r < 5; r++) {
        const sim::Trace tr = simulate(*C0, kAktiv, seed(r));
        for (size_t q = 0; q + 1 < tr.poopPlans.size(); q += 2) {
            const int s = stageAt(tr, tr.poopPlans[q]);
            check(tr.poopPlans[q + 1] == sim::getNum(c0, std::string("alter.") + kStages[s - 1] + ".haeufchen_alle"),
                  "Lauf " + std::to_string(r) + ": Abstand Stufe " + std::to_string(s));
        }
    }
}

/* ------------------------------------------------------------------ Haeufchen-Grenze, Schmutz je Haeufchen */

// Vernachlaessigtes Tier direkt an der Spiellogik (ohne Kind-Modell): wird bei Hunger gefuettert
// (Fisch), unter Hygiene 30 gebadet, aber nie sauber gemacht. Ohne HP-Verluste und Krankheit, damit
// es bis zum Ende lebt. step(pet, info, hygVorher, anzahlVorher) laeuft nach jedem gerechneten Tick
// (nicht Ei, nicht Tod) vor den Aktionen.
SimConfig neglectCfg(const std::vector<std::pair<const char*, double>>& edits) {
    SimConfig c;
    for (const char* k : {"hp.verlust_hunger", "hp.verlust_muede", "hp.verlust_langeweile", "hp.verlust_haeufchen",
                          "hp.verlust_dreckig", "hp.krankheit_chance"}) {
        sim::setNum(c, k, 0);
    }
    for (const auto& e : edits) sim::setNum(c, e.first, e.second);
    return c;
}

void runNeglected(const game::Rules& R, uint32_t seed, const std::function<void(game::Pet&, const game::MinuteInfo&, double, int)>& step) {
    rng::Mulberry32 rnd(seed);
    game::Pet p;
    p.start(R, rnd, 900);
    while (p.alive()) {
        const double hyg0 = p.hyg;
        const int n0 = p.poopCount();
        const game::MinuteInfo& in = p.tick();
        if (in.egg) continue;
        if (in.died) break;
        step(p, in, hyg0, n0);
        if (p.satt < 50 && p.canFeed()) p.feed();
        if (p.hyg < 30 && p.canBath()) p.bath();
        p.clampAll();
    }
}

void testPoopLimit() {
    check(SimConfig{}.bal.hygiene.haeufchen_max == 3, "Standard: hoechstens 3 Haeufchen");
    const schema::Param* e = sim::findParam("hygiene.haeufchen_max");
    check(e && e->max == game::kMaxPoops && e->min >= 1, "Reglerbereich passt nicht zur Haeufchen-Liste (kMaxPoops)");
    for (double mx : {3.0, 1.0, 8.0}) {
        const SimConfig c = neglectCfg({{"hygiene.haeufchen_max", mx}});
        game::Rules R;
        game::compile(c.bal, R);
        const std::string what = "hoechstens " + num(mx);
        long appeared = 0, skipped = 0, skipBeforeFull = 0, minutesFull = 0, outcomes = 0;
        int maxSeen = 0;
        bool allFull = true;
        for (int r = 0; r < 5; r++) {
            int firstFull = -1;
            runNeglected(R, seed(r), [&](game::Pet& p, const game::MinuteInfo& in, double, int n0) {
                const int n = p.poopCount();
                maxSeen = std::max(maxSeen, n);
                if (n > mx) check(false, what + ": " + std::to_string(n) + " Haeufchen (Minute " + std::to_string(in.minute) + ")");
                const int flags = (in.poopAppeared ? 1 : 0) + (in.poopWaits ? 1 : 0) + (in.poopExpired ? 1 : 0) + (in.poopSkipped ? 1 : 0);
                if (flags > 1) check(false, what + ": mehrere Ausgaenge der Haeufchen-Uhr in Minute " + std::to_string(in.minute));
                outcomes += flags;
                if (in.poopAppeared) {
                    appeared++;
                    check(n == n0 + 1 && in.poopPlanned > 0, what + ": Haeufchen ohne Neuplanung (Minute " + std::to_string(in.minute) + ")");
                }
                if (in.poopSkipped) {
                    skipped++;
                    if (n0 < mx) skipBeforeFull++;
                    check(n == n0 && in.poopPlanned > 0, what + ": uebersprungen ohne Neuplanung (Minute " + std::to_string(in.minute) + ")");
                }
                if (n >= mx) {
                    minutesFull++;
                    if (firstFull < 0) firstFull = in.minute;
                }
            });
            allFull = allFull && firstFull >= 0;
        }
        note(what + ": " + std::to_string(appeared) + " Haeufchen, " + std::to_string(skipped) + " uebersprungen, " +
             std::to_string(minutesFull) + " min an der Grenze");
        check(maxSeen == static_cast<int>(mx), what + ": Grenze nie erreicht (hoechstens " + std::to_string(maxSeen) + ")");
        check(appeared == static_cast<long>(mx) * 5, what + ": ohne Sauber machen erscheinen genau " + num(mx) + " je Leben: " + std::to_string(appeared));
        check(skipBeforeFull == 0, what + ": uebersprungen, obwohl Platz war");
        check(allFull && skipped >= 20 && outcomes > skipped, what + ": Test ohne Aussagekraft (uebersprungen " + std::to_string(skipped) + ")");
    }
    // gleicher Ablauf im Simulator: Kind (Aktiv) uebersieht oft etwas, hoechstens 1 Haeufchen; die Grenze greift
    SimConfig c;
    sim::setNum(c, "profile.aktiv.verhalten.vergessen", 70);
    sim::setNum(c, "hygiene.haeufchen_max", 1);
    const std::unique_ptr<Compiled> C(new Compiled(c));
    sim::Agg A;
    PoopCnt n;
    for (int r = 0; r < 20; r++) checkPoopClock(c, simulate(*C, kAktiv, seed(r), &A), runName(kAktiv, r), n);
    double sk = 0;
    for (int s = 0; s < 6; s++) sk += A.poopStage[s][sim::kPoopSkipped];
    note("Aktiv, vergisst 70 %, hoechstens 1, 20 Leben: " + n.text() + "; Aggregat uebersprungen " + num(sk));
    // Trace-Pruefung zaehlt nur Ablaeufe ausserhalb eines Betreuungswechsels: Aggregat mindestens so viele
    check(n.skipped >= 10 && sk >= n.skipped, "Simulator: uebersprungene Haeufchen im Aggregat < Trace bzw. zu wenige (" + num(sk) + " / " +
                                                  std::to_string(n.skipped) + ")");
}

void testPoopDrain() {
    for (double ab : {10.0, 0.0, 35.0}) {
        const SimConfig c = neglectCfg({{"hygiene.haeufchen_abbau", ab}});
        game::Rules R;
        game::compile(c.bal, R);
        const std::string what = "Schmutz " + num(ab) + " Pkt./h";
        std::map<int, long> minutes;      // Tag-Minuten (ungedaempft) je Anzahl liegender Haeufchen
        std::map<int, double> perHour;    // daraus Schmutz je Stunde (ohne Grund-Abbau)
        long damped = 0;
        for (int r = 0; r < 3; r++) {
            runNeglected(R, seed(r), [&](game::Pet& p, const game::MinuteInfo& in, double hyg0, int n0) {
                if (in.mode0 == game::kDaycare || p.hyg <= 0) return;  // keine Betreuung hier; bei 0 begrenzt
                const double f = in.prot ? R.brake : (p.restlessNight() ? R.lnHyg : 1);
                const double base = R.rHyg * R.hygF[p.stage()];
                const double want = (base + R.poopDrain * n0) * f, got = hyg0 - p.hyg;
                if (std::fabs(got - want) > 1e-9) {
                    check(false, what + ": Hygiene -" + num(got) + " statt -" + num(want) + " (Minute " + std::to_string(in.minute) +
                                     ", " + std::to_string(n0) + " Haeufchen)");
                }
                if (f == 1) {
                    minutes[n0]++;
                    perHour[n0] = (got - base) * 60;
                } else {
                    damped++;
                }
            });
        }
        // Schmutz je Haeufchen x Abbau-Faktor der Stufe (Normal)
        const double fA = c.bal.schwierigkeit.normal.abbau / 100;
        for (int k : {0, 1, 3}) {
            check(minutes[k] >= 30, what + ": zu wenige Minuten mit " + std::to_string(k) + " Haeufchen");
            check(std::fabs(perHour[k] - k * ab * fA) < 1e-6,
                  what + ": " + std::to_string(k) + " Haeufchen kosten " + num(perHour[k]) + " Pkt./h statt " + num(k * ab * fA));
        }
        check(damped >= 100, what + ": keine gedaempften Minuten (Schonzeit, unruhige Nacht)");
        note(what + " (Abbau-Faktor " + num(fA * 100) + " %): je Stunde bei 0/1/3 Haeufchen " + js::toFixed(perHour[0], 2) + "/" +
             js::toFixed(perHour[1], 2) + "/" +
             js::toFixed(perHour[3], 2) +
             " (" + std::to_string(minutes[0]) + "/" + std::to_string(minutes[1]) + "/" + std::to_string(minutes[3]) + " min), gedaempft " +
             std::to_string(damped) + " min");
    }
    // Abbau-Faktor der Schwierigkeit wirkt auch auf den Schmutz
    SimConfig u;
    sim::setNum(u, "schwierigkeit.stufe", 2);
    game::Rules Ru;
    game::compile(u.bal, Ru);
    check(std::fabs(Ru.poopDrain - u.bal.hygiene.haeufchen_abbau / 60 * u.bal.schwierigkeit.ultra.abbau / 100) < 1e-15, "Ultra: Abbau-Faktor");
}

void testCleanKeepsHygiene() {
    check(SimConfig{}.bal.hygiene.sauber == 0, "Standard: Sauber machen gibt 0 Hygiene");
    for (double sb : {0.0, 10.0}) {
        const SimConfig c = neglectCfg({{"hygiene.sauber", sb}});
        game::Rules R;
        game::compile(c.bal, R);
        long cleaned = 0;
        runNeglected(R, seed(0), [&](game::Pet& p, const game::MinuteInfo& in, double, int) {
            if (p.poopCount() == 0 || in.minute % 7 != 0) return;
            const double h = p.hyg;
            const int n = p.poopCount();
            p.clean(n - 1);
            cleaned++;
            const double want = std::min(100.0, h + sb);
            if (p.hyg != want || p.poopCount() != n - 1) {
                check(false, "Sauber " + num(sb) + ": Hygiene " + num(h) + " -> " + num(p.hyg) + " statt " + num(want) + " (Minute " +
                                 std::to_string(in.minute) + ")");
            }
        });
        check(cleaned >= 20, "Sauber " + num(sb) + ": Test ohne Aussagekraft");
    }
}

/* ------------------------------------------------------------------ Laeufe, Statistik */

sim::JobResult runJob(const SimConfig& c, bool traces) {
    sim::JobOptions opt;
    opt.traces = traces;
    return sim::runJob(c, opt);
}

void testDeterminism() {
    SimConfig c;
    sim::setNum(c, "simulation.laeufe", 20);
    const sim::JobResult a = runJob(c, false), b = runJob(c, false);
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        check(a.levels[0].profiles[pk].summary.toJson() == b.levels[0].profiles[pk].summary.toJson(), profileName(pk));
    }
    SimConfig c2 = c;
    sim::setNum(c2, "simulation.seed", 2);
    const sim::JobResult d = runJob(c2, false);
    bool differs = false;
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        differs = differs || a.levels[0].profiles[pk].summary.toJson() != d.levels[0].profiles[pk].summary.toJson();
    }
    check(differs, "anderer Seed aendert nichts");
}

void testTracesNeutral() {
    // Beispiel-Laeufe (Trace) aendern die Ergebnisse nicht
    SimConfig c;
    sim::setNum(c, "simulation.laeufe", 20);
    const sim::JobResult a = runJob(c, true), b = runJob(c, false);
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        check(a.levels[0].profiles[pk].summary.toJson() == b.levels[0].profiles[pk].summary.toJson(), profileName(pk));
    }
    check(sim::summaryHash(a.levels[0]) == sim::summaryHash(b.levels[0]), "Hash");
}

// Ergebnis mit Standardwerten (fuer Plausibilitaet und Beispiel-Laeufe)
std::unique_ptr<sim::JobResult> g_def;

double get(const Value& v, const char* key) { return v.get(key)->asNum(); }
std::string fixed(double v, int d) { return js::toFixed(v, d); }
std::string fixedOrDash(const Value* v, int d) { return v && v->isNum() ? js::toFixed(v->asNum(), d) : "-"; }

void testPlausibility() {
    const SimConfig c;
    const auto t0 = std::chrono::steady_clock::now();
    g_def.reset(new sim::JobResult(runJob(c, true)));
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const sim::LevelResult& lr = g_def->levels[0];
    note(num(c.sim.simulation.laeufe) + " Laeufe x 3 Profile in " + fixed(ms, 0) + " ms (mit Beispiel-Laeufen)");
    const Value* s[schema::kProfileCount];
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        s[pk] = &lr.profiles[pk].summary;
        const Value& x = *s[pk];
        const Value& m = *x.get("morning");
        std::string takt;
        const char* const stages[] = {"Baby", "Kind", "Jugend", "Erwachsen", "Alt"};
        for (size_t i = 0; i < x.get("stages")->items().size() && i < 5; i++) {
            const Value& st = x.get("stages")->items()[i];
            takt += std::string(i ? "  " : "") + stages[i] + " Aktion/" + fixedOrDash(st.get("actEvery"), 0) + " Bedarf/" +
                    fixedOrDash(st.get("needEvery"), 0);
        }
        note(std::string(profileName(pk)) + ": Tod " + fixed(get(x, "deathRate"), 0) + " %, Engel " + fixed(get(x, "angelRate"), 0) +
             " %, Leben " + fixed(get(x, "lifeDays"), 1) + " d, " + fixed(get(x, "minPerDay"), 1) + " min/Tag, " +
             fixed(get(x, "looksPerDay"), 1) + " Blicke/Tag, " + fixed(get(x, "eventsPerDay"), 1) + " Bedarfe/Tag, Tod nachts bei Licht " +
             fixed(get(x, "deathLightNightRate"), 0) + " %, allein " + fixed(get(x, "alonePerDay"), 0) + " min/Tag, unruhige Naechte " +
             fixed(get(m, "perLife"), 2) + "/Leben (" + num(get(m, "nights")) + ", ohne Blick " + num(get(m, "noLook")) + ")");
        note("    Takt: " + takt);
    }
    check(get(*s[kAktiv], "deathRate") <= 2, "Aktiv stirbt zu oft");
    check(get(*s[kNormal], "deathRate") < get(*s[kFaul], "deathRate"), "Normal stirbt nicht seltener als Faul");
    check(get(*s[kFaul], "deathRate") >= 90, "Faul stirbt zu selten");
    for (int pk : {kAktiv, kNormal}) {
        const double mpd = get(*s[pk], "minPerDay");
        check(mpd >= 15 && mpd <= 120, std::string(profileName(pk)) + " Minuten/Tag ausserhalb 15-120");
    }
    check(get(*s[kFaul], "minPerDay") > 0, "Faul ohne Zeitaufwand");
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        const Value& m = *s[pk]->get("morning");
        const bool any = get(m, "nights") > 0;
        bool ok = true;
        for (const Value& v : m.get("mean")->items()) ok = ok && (any ? v.isNum() && v.asNum() >= 0 && v.asNum() <= 100 : v.isNull());
        check(ok, std::string(profileName(pk)) + " Morgen-Werte ausserhalb 0-100");
        const double alone = get(*s[pk], "alonePerDay");
        check(alone >= 0 && alone <= get(*s[pk], "aliveDays") * 1440, std::string(profileName(pk)) + " Minuten allein");
    }
    check(get(*s[kNormal]->get("morning"), "nights") > 0, "keine unruhige Nacht bei Normal");
    const Value& baby = s[kAktiv]->get("stages")->items()[0];
    check(baby.get("actEvery")->isNum() && baby.get("actEvery")->asNum() > 0 && baby.get("needEvery")->isNum() &&
              baby.get("needEvery")->asNum() > 0,
          "Takt fuer Aktiv/Baby fehlt");
    check(ms < 15000, "zu langsam: " + fixed(ms, 0) + " ms");
}

void testExampleRuns() {
    if (!g_def) {
        check(false, "Ergebnis der Plausibilitaet fehlt");
        return;
    }
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        const sim::ProfileResult& p = g_def->levels[0].profiles[pk];
        const sim::Trace& tr = p.first;
        check(p.hasFirst && tr.len > 0 && tr.hp.size() >= static_cast<size_t>(tr.len), std::string(profileName(pk)) + " ohne Trace");
        if (!p.hasFirst) continue;
        const std::vector<float>* series[] = {&tr.hp, &tr.satt, &tr.fit, &tr.spass, &tr.hyg};
        const char* const names[] = {"hp", "satt", "fit", "spass", "hyg"};
        for (int k = 0; k < 5; k++) {
            for (int i = 0; i < tr.len; i++) {
                const double v = (*series[k])[static_cast<size_t>(i)];
                if (!(v >= 0 && v <= 100.0001)) {
                    check(false, std::string(profileName(pk)) + " " + names[k] + "[" + std::to_string(i) + "] = " + num(v));
                    break;
                }
            }
        }
        if (p.hasDeath) check(!p.death.angel, std::string(profileName(pk)) + " Todes-Lauf endet nicht mit Tod");
    }
}

bool nearRel(double a, double b) { return std::fabs(a - b) <= 1e-9 * std::max(1.0, std::fabs(b)); }

void testAggStages() {
    SimConfig c;
    sim::setNum(c, "simulation.laeufe", 20);
    const sim::JobResult job = runJob(c, false);
    const auto& za = c.sim.zeitaufwand;
    // Spalten von actStage: Zeitaufwand und Zeile in kidAct
    const double cost[sim::kActCountN] = {za.fuettern, za.spielen, za.baden, za.sauber, za.medizin, za.licht, za.betreuung,
                                          za.draufschauen, za.fuettern, za.betreuung};
    const int row[sim::kActCountN] = {0, 1, 2, 3, 4, 5, 6, 7, 0, 6};
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        const sim::Agg& A = job.levels[0].profiles[pk].agg;
        const std::string what = profileName(pk);
        // Bedarfe je Art und Stufe == Summen
        for (int k = 0; k < 5; k++) {
            double s = 0;
            for (int st = 0; st < 6; st++) s += A.eventsKindStage[st][k];
            check(s == A.eventsKind[k], what + ": Bedarf " + std::to_string(k) + " je Stufe " + num(s) + " != " + num(A.eventsKind[k]));
        }
        for (int st = 0; st < 6; st++) {
            double s = 0;
            for (int k = 0; k < 5; k++) s += A.eventsKindStage[st][k];
            check(s == A.eventsStage[st], what + ": Bedarfe Stufe " + std::to_string(st));
        }
        // Aktionen x Zeitaufwand == Minuten je Aktion (kidAct) bzw. je Stufe (kidStage)
        double minutes[8] = {};
        for (int st = 0; st < 6; st++) {
            double ms = 0;
            for (int a = 0; a < sim::kActCountN; a++) {
                minutes[row[a]] += A.actStage[st][a] * cost[a];
                ms += A.actStage[st][a] * cost[a];
            }
            check(nearRel(ms, A.kidStage[st]), what + ": Minuten Stufe " + std::to_string(st) + " " + num(ms) + " != " + num(A.kidStage[st]));
        }
        for (int a = 0; a < 8; a++) check(nearRel(minutes[a], A.kidAct[a]), what + ": Minuten Aktion " + std::to_string(a));
        // Zustaende je Stufe == Lebensminuten; Krankheit; Maengel hoechstens Lebensminuten
        double illness = 0;
        for (int st = 0; st < 6; st++) {
            double m = 0;
            for (int k = 0; k < 5; k++) m += A.modeStage[st][k];
            if (st > 0) check(m == A.aliveStage[st], what + ": Zustands-Minuten Stufe " + std::to_string(st));
            else check(m == A.modeStage[0][game::kEgg] && m > 0, what + ": Ei-Minuten");
            for (int k = 0; k < 5; k++) check(A.defMinStage[st][k] <= A.aliveStage[st], what + ": Mangel-Minuten");
            // starke Zone: Teil der Mangel-Minuten (mit mittlerer Zone, Standard, meist weniger; ohne gleich,
            // siehe test_regler.cpp); Muedigkeit, Haeufchen ohne Zonen
            for (int k : {0, 2, 4}) check(A.defStrongMinStage[st][k] <= A.defMinStage[st][k], what + ": starke Zone <= Mangel-Minuten");
            for (int k : {1, 3}) check(A.defStrongMinStage[st][k] == 0, what + ": starke Zone bei Muedigkeit/Haeufchen");
            illness += A.illnessStage[st];
        }
        check(illness == A.illness, what + ": Zufallskrankheit je Stufe");
        double naps = 0, nights = 0, woke = 0;
        for (int st = 0; st < 6; st++) {
            naps += A.napStartStage[st];
            nights += A.nightStartStage[st];
            woke += A.wokeStage[st];
        }
        check(nights > 0 && naps > 0, what + ": keine Schlafphasen");
        // JSON: neue Felder je Stufe als 6 Listen
        const Value v = sim::aggToValue(A);
        const char* const keys2[] = {"actStage", "eventsKindStage", "defMinStage", "poopStage", "modeStage", "defStrongMinStage"};
        const size_t cols[] = {sim::kActCountN, 5, 5, sim::kPoopOutcomeN, 5, 5};
        for (int k = 0; k < 6; k++) {
            const Value* x = v.get(keys2[k]);
            check(x && x->items().size() == 6 && x->items()[1].items().size() == cols[k], what + ": JSON " + keys2[k]);
        }
        for (const char* k : {"illnessStage", "wokeStage", "napStartStage", "nightStartStage"}) {
            const Value* x = v.get(k);
            check(x && x->items().size() == 6, what + ": JSON " + k);
        }
        double poops[sim::kPoopOutcomeN] = {};
        for (int st = 0; st < 6; st++) {
            for (int k = 0; k < sim::kPoopOutcomeN; k++) poops[k] += A.poopStage[st][k];
        }
        note(what + ": Haeufchen erschienen/wartet/verfallen/uebersprungen " + num(poops[0]) + "/" + num(poops[1]) + "/" + num(poops[2]) + "/" +
             num(poops[3]) + ", Nickerchen " + num(naps) + ", Naechte " + num(nights) + ", geweckt " + num(woke));
    }
    // je Lauf gegen den Beispiel-Lauf: Aktions-Codes, Krankheit, Geweckt und Haeufchen je Stufe
    const std::unique_ptr<Compiled> C(new Compiled(c));
    long acts = 0;
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        for (int r = 0; r < 5; r++) {
            sim::Agg A;
            const sim::Trace tr = simulate(*C, pk, seed(r), &A);
            const std::string what = runName(pk, r);
            double fromTr[6][11] = {}, poops[6] = {};
            for (size_t k = 0; k + 1 < tr.acts.size(); k += 2) fromTr[stageAt(tr, tr.acts[k])][tr.acts[k + 1]]++;
            for (size_t k = 0; k < tr.poops.size(); k += 2) poops[stageAt(tr, tr.poops[k])]++;
            for (int st = 0; st < 6; st++) {
                for (int a = 0; a <= 8; a++) {
                    const double got = A.actStage[st][a] + (a == sim::kActDaycareIn ? A.actStage[st][sim::kActDaycareOut] : 0);
                    if (got != fromTr[st][a]) check(false, what + ": Stufe " + std::to_string(st) + " Aktion " + std::to_string(a) + " " + num(got) + " != Trace " + num(fromTr[st][a]));
                    acts += static_cast<long>(got);
                }
                check(A.illnessStage[st] == fromTr[st][9], what + ": Zufallskrankheit Stufe " + std::to_string(st));
                check(A.wokeStage[st] == fromTr[st][10], what + ": Geweckt Stufe " + std::to_string(st));
                check(A.poopStage[st][sim::kPoopAppeared] == poops[st], what + ": Haeufchen Stufe " + std::to_string(st));
            }
        }
    }
    check(acts > 1000, "Test ohne Aussagekraft");
}

/* ------------------------------------------------------------------ Mangel jetzt (deficitNow) */

// deficitNow(c) rates the current values with the conditions of step 4: right after tick() it equals deficit(c) in every
// mode, profile and life; an action between two minutes changes it at once while deficit(c) keeps the old flag.
void testDeficitNow() {
    std::vector<std::pair<std::string, SimConfig>> cfgs;
    cfgs.emplace_back("Standard", SimConfig{});
    cfgs.emplace_back("vernachlaessigt (keine HP-Verluste)", neglectCfg({}));
    cfgs.emplace_back("ohne mittlere Zone", neglectCfg({{"hp.mittel_unter", 0}}));
    cfgs.emplace_back("Schonzeit-Haeufchen (Liegezeit eigen)", neglectCfg({{"schlaf.schonzeit_haeufchen", 1}}));
    cfgs.emplace_back("Betreuung sinkt langsam", neglectCfg({{"betreuung.modus", 1}}));
    long compared = 0;
    long seen[game::kCauseCount] = {};
    for (const auto& cfg : cfgs) {
        game::Rules R;
        game::compile(cfg.second.bal, R);
        for (int r = 0; r < 3; r++) {
            for (int32_t clock : {600, 1260}) {
                rng::Mulberry32 rnd(seed(r));
                game::Pet p;
                p.start(R, rnd, clock);
                for (int c = 0; c < game::kCauseCount; c++) check(!p.deficitNow(c), cfg.first + ": vor der ersten Minute kein Mangel");
                int32_t daycareEnd = -1;
                while (p.alive() && p.minute() < 5000) {
                    const game::MinuteInfo& in = p.tick();
                    for (int c = 0; c < game::kCauseCount; c++) {
                        if (p.deficitNow(c) != p.deficit(c)) {
                            check(false, cfg.first + ": deficitNow != deficit, Ursache " + std::to_string(c) + ", Minute " + std::to_string(in.minute));
                        }
                        if (p.deficit(c)) seen[c]++;
                        compared++;
                    }
                    if (in.died || in.egg) continue;
                    // some care so that the life goes on and the heaps, the sleep and the daycare happen
                    if (p.mode() == game::kDaycare) {
                        if (p.minute() >= daycareEnd && p.canDaycareEnd()) p.daycareEnd();
                    } else if (p.minute() % 700 == 699) {
                        p.daycareStart();
                        daycareEnd = p.minute() + 90;
                    }
                    if (p.satt < 45 && p.canFeed() && p.minute() % 3 == 0) p.feed();
                    if (p.hyg < 35 && p.canBath()) p.bath();
                    if (p.poopCount() > 0 && p.minute() % 400 == 0) p.clean(p.poopCount() - 1);
                    // like the kid: light off only from 18:00 to 08:00 (the pet itself has no window)
                    if (p.canLightOff() && game::inWindow(in.mod, 1080, 480) && p.minute() % 5 == 0) p.lightOff();
                    p.clampAll();
                }
            }
        }
    }
    note("deficitNow = deficit: " + std::to_string(compared) + " Vergleiche; Mangel gesehen je Ursache " + std::to_string(seen[0]) + "/" +
         std::to_string(seen[1]) + "/" + std::to_string(seen[2]) + "/" + std::to_string(seen[3]) + "/" + std::to_string(seen[4]));
    for (int c = 0; c < game::kCauseCount; c++) {
        if (c != game::kCauseTired) check(seen[c] > 100, "Test ohne Aussagekraft: Ursache " + std::to_string(c) + " kaum gesehen");  // fitness: below
    }

    // egg: no deficit even with bad values
    {
        game::Rules R;
        game::compile(SimConfig{}.bal, R);
        rng::Mulberry32 rnd(seed(0));
        game::Pet p;
        p.start(R, rnd, 600);
        p.satt = 0;
        p.hyg = 0;
        p.fit = 0;
        p.spass = 0;
        p.tick();
        check(p.mode() == game::kEgg, "Ei nach der ersten Minute");
        for (int c = 0; c < game::kCauseCount; c++) check(!p.deficitNow(c) && !p.deficit(c), "Ei: kein Mangel (Ursache " + std::to_string(c) + ")");
    }

    // actions between two minutes
    {
        game::Rules R;
        game::compile(SimConfig{}.bal, R);
        rng::Mulberry32 rnd(seed(1));
        game::Pet p;
        p.start(R, rnd, 600);
        while (p.alive() && !(p.minute() > 0 && p.mode() != game::kEgg && p.deficit(game::kCauseHunger))) p.tick();
        check(p.deficit(game::kCauseHunger) && p.deficitNow(game::kCauseHunger), "hungrig nach dem Minuten-Schritt");
        int meals = 0;
        while (p.canFeed() && p.satt < R.midU) {
            p.feed();
            meals++;
        }
        check(meals > 0 && p.satt >= R.midU, "gefuettert bis ueber die mittlere Zone");
        check(!p.deficitNow(game::kCauseHunger), "deficitNow hebt Hunger sofort auf");
        check(p.deficit(game::kCauseHunger), "deficit behaelt den Stand des letzten Minuten-Schritts");
        p.tick();
        check(!p.deficit(game::kCauseHunger) && !p.deficitNow(game::kCauseHunger), "naechste Minute: beides gleich");
        // one portion that does not reach the threshold keeps the deficit
        p.satt = 10;
        p.tick();
        check(p.deficitNow(game::kCauseHunger), "Satt 10: Mangel");
        p.feed();
        check(p.satt < R.midU ? p.deficitNow(game::kCauseHunger) : !p.deficitNow(game::kCauseHunger), "eine Portion: Mangel nur, wenn Satt unter der Zone bleibt");
        // dirt and tiredness from the current values
        p.hyg = 10;
        check(p.deficitNow(game::kCauseDirt), "Hygiene 10: schmutzig sofort");
        while (p.canBath() && p.hyg < R.midU) p.bath();
        check(!p.deficitNow(game::kCauseDirt), "gebadet: nicht mehr schmutzig sofort");
        p.fit = R.muedeU - 1;
        check(p.deficitNow(game::kCauseTired), "Fitness unter der Schwelle: muede sofort");
        p.fit = R.muedeU;
        check(!p.deficitNow(game::kCauseTired), "Fitness auf der Schwelle: nicht muede");
        p.spass = 1;
        check(p.deficitNow(game::kCauseBored), "Spass 1: gelangweilt sofort");
    }
}

/* ------------------------------------------------------------------ harmful heaps (harmfulPoops) */

// Feeds every minute with full values until n heaps lie (a heap needs a proper meal since the last one).
bool feedUntilHeaps(Life& L, int n) {
    for (int i = 0; i < 2000 && L.pet.poopCount() < n && L.pet.alive(); i++) {
        L.refill();
        L.pet.satt = 40;
        L.pet.feed();
        L.tick();
    }
    return L.pet.poopCount() == n;
}

// Minutes without a meal (no new heap) until harmfulPoops() reaches n, at most limit; -1 = not reached.
int minutesUntilHarmful(Life& L, int n, int limit) {
    for (int i = 0; i <= limit; i++) {
        check(L.pet.deficitNow(game::kCausePoop) == (L.pet.harmfulPoops() > 0), "harmfulPoops and deficitNow agree");
        if (L.pet.harmfulPoops() >= n) return i;
        L.tick(true);
    }
    return -1;
}

// harmfulPoops(): the heaps that have lain for hygiene.haeufchen_toleranz, the oldest first; the age rests like the HP loss does.
void testHarmfulPoops() {
    {
        game::Pet never;
        check(never.harmfulPoops() == 0, "no rules: 0");
        Life L;
        check(L.pet.harmfulPoops() == 0, "before the first minute: 0");
        L.tick();
        check(L.pet.mode() == game::kEgg && L.pet.harmfulPoops() == 0, "egg: 0");
    }
    {
        Life L;
        const int tol = static_cast<int>(L.R.poopTol);
        check(tol == 60, "default tolerance 60 min");
        check(feedUntilHeaps(L, 1), "setup: first heap");
        check(L.pet.harmfulPoops() == 0, "a fresh heap does not harm");
        check(minutesUntilHarmful(L, 1, 2 * tol) == tol, "harms exactly after the tolerance");
        check(feedUntilHeaps(L, 2), "setup: second heap");
        check(L.pet.harmfulPoops() == 1, "only the older of the two harms");
        L.pet.clean(0);  // the old one
        check(L.pet.poopCount() == 1 && L.pet.harmfulPoops() == 0, "after cleaning the harmful heap none harms");
        check(minutesUntilHarmful(L, 1, 2 * tol) >= 0, "the second one harms later");
        check(feedUntilHeaps(L, 2), "setup: third heap");
        check(minutesUntilHarmful(L, 2, 2 * tol) >= 0, "both harm");
        while (L.pet.poopCount() > 0) L.pet.clean(0);
        check(L.pet.harmfulPoops() == 0, "all cleaned: 0");
    }
    {
        // the protected night sleep (schlaf.schonzeit_haeufchen = rest): the age of the heap stands, so it does not start to harm
        Life L(0, 1200);
        const int tol = static_cast<int>(L.R.poopTol);
        check(L.R.poopRest && L.R.poopAgeOwn, "default: heaps rest in the protected sleep");
        check(feedUntilHeaps(L, 1), "setup: a heap in the evening");
        check(L.pet.harmfulPoops() == 0, "setup: still fresh");
        L.pet.lightOff();
        for (int i = 0; i < 60 && !L.pet.info().prot; i++) L.tick();
        check(L.pet.info().prot, "setup: protected sleep");
        for (int i = 0; i < 4 * tol; i++) {
            L.pet.hp = 100;
            L.tick();
            if (!L.pet.info().prot || L.pet.harmfulPoops() != 0) {
                check(false, "protected sleep: minute " + std::to_string(i) + " harmful=" + std::to_string(L.pet.harmfulPoops()));
                break;
            }
        }
        check(L.runToClock(static_cast<int32_t>(L.R.schonBis)), "to the end of the quiet time");
        check(minutesUntilHarmful(L, 1, 2 * tol) >= 0, "after the quiet time the age goes on");
    }
}

/* ------------------------------------------------------------------ Lebensende in der Betreuung */

// The end of the life span waits while the pet is in the daycare: minute steps go on beyond total(), the minimum and the maximum duration
// run as usual, and the life ends as an angel (not a death) in the first minute step in which the pet is back (picked up, or the maximum
// duration is over). The values are kept at 100 so that no death comes first.
void keepWell(game::Pet& p) {
    p.hp = 100;
    p.satt = 100;
    p.fit = 100;
    p.spass = 100;
    p.hyg = 100;
}

void testDaycareEndOfLife() {
    game::Rules R;
    game::compile(SimConfig{}.bal, R);
    check(R.betrMin > 1 && R.betrMax > R.betrMin + 20, "daycare: default minimum and maximum duration usable for the test");
    const int32_t handOver = 3;  // minutes before the end of the life span

    // starts a life, runs to total - handOver and hands the pet over (returns the minute of the hand-over)
    auto begin = [&](game::Pet& p, rng::Mulberry32& rnd, int32_t clock) {
        p.start(R, rnd, clock);
        while (p.alive() && p.minute() < p.total() - handOver) {
            keepWell(p);
            p.tick();
        }
        check(p.alive() && !p.dead() && p.minute() == p.total() - handOver, "daycare: alive shortly before the end of the life span");
        keepWell(p);
        p.daycareStart();
        check(p.mode() == game::kDaycare, "daycare: handed over");
        return p.minute();
    };

    for (int32_t clock : {600, 1260}) {
        // without a daycare nothing changes: the last minute step is total - 1, the angel ends at total
        {
            rng::Mulberry32 rnd(seed(0));
            game::Pet p;
            p.start(R, rnd, clock);
            check(p.alive() && p.daycareMinutesToReturn() == 0, "no daycare: alive at the start, 0 minutes to return");
            while (p.alive()) {
                keepWell(p);
                p.tick();
            }
            check(!p.dead() && p.minute() == p.total() - 1 && p.endMinute() == p.total(), "no daycare: the angel at total");
        }
        // (a) the hand-over shortly before the end: the life goes on beyond total, the stage stays the last one
        {
            rng::Mulberry32 rnd(seed(1));
            game::Pet p;
            const int32_t start = begin(p, rnd, clock);
            int32_t beyond = 0;
            while (p.alive() && p.mode() == game::kDaycare && p.minute() < start + R.betrMax + 5) {
                keepWell(p);
                p.tick();
                if (p.minute() >= p.total()) beyond++;
                if (p.mode() == game::kDaycare) {
                    check(p.alive() && !p.dead(), "daycare (a): alive in the daycare, minute " + std::to_string(p.minute()));
                    check(p.stage() == game::kStageCount, "daycare (a): the last stage stays");
                }
            }
            check(beyond > 5, "daycare (a): the daycare runs beyond total (" + std::to_string(beyond) + " minutes)");
        }
        // (b) picked up after total: alive until the next minute step, which ends the life as an angel
        {
            rng::Mulberry32 rnd(seed(2));
            game::Pet p;
            const int32_t start = begin(p, rnd, clock);
            while (p.alive() && !(p.minute() > p.total() + 2 && p.canDaycareEnd())) {
                keepWell(p);
                p.tick();
            }
            check(p.alive() && p.mode() == game::kDaycare && p.minute() > p.total() && p.minute() - start < R.betrMax,
                  "daycare (b): in the daycare beyond total, minimum duration over");
            p.daycareEnd();
            check(p.mode() == game::kAwake && p.alive() && !p.dead(), "daycare (b): picked up, the life ends only in the next minute step");
            keepWell(p);
            const int32_t before = p.minute();
            const game::MinuteInfo& in = p.tick();
            check(!in.died && !p.dead() && !p.alive(), "daycare (b): the next minute step ends the life as an angel");
            check(p.minute() == before + 1 && p.endMinute() == p.minute() + 1 && p.endMinute() > p.total(),
                  "daycare (b): end minute is the minute after the first step after the return");
        }
        // (c) the maximum duration ends the daycare after total: the angel in that minute step
        {
            rng::Mulberry32 rnd(seed(3));
            game::Pet p;
            const int32_t start = begin(p, rnd, clock);
            while (p.alive() && p.mode() == game::kDaycare) {
                keepWell(p);
                p.tick();
            }
            check(p.mode() == game::kAwake && p.minute() == start + R.betrMax, "daycare (c): back after the maximum duration");
            check(!p.alive() && !p.dead(), "daycare (c): the angel, no death");
            check(p.endMinute() == p.minute() + 1 && p.endMinute() > p.total(), "daycare (c): end minute after total");
        }
        // a daycare that ends before total leaves the end of the life span alone
        {
            rng::Mulberry32 rnd(seed(4));
            game::Pet p;
            p.start(R, rnd, clock);
            while (p.alive() && p.minute() < p.total() - R.betrMax - 60) {
                keepWell(p);
                p.tick();
            }
            keepWell(p);
            p.daycareStart();
            while (p.alive() && p.mode() == game::kDaycare) {
                keepWell(p);
                p.tick();
            }
            check(p.alive() && p.minute() < p.total() - 1, "daycare (c): a daycare over before total does not end the life");
            while (p.alive()) {
                keepWell(p);
                p.tick();
            }
            check(!p.dead() && p.minute() == p.total() - 1 && p.endMinute() == p.total(), "daycare (c): then the angel at total as usual");
        }
        // (d) daycareMinutesToReturn: maximum duration after the hand-over, counting down, 0 at the return and outside
        {
            rng::Mulberry32 rnd(seed(5));
            game::Pet p;
            p.start(R, rnd, clock);
            while (p.alive() && p.minute() < 200) {
                keepWell(p);
                p.tick();
            }
            check(p.daycareMinutesToReturn() == 0, "daycare (d): 0 outside the daycare");
            keepWell(p);
            p.daycareStart();
            const int32_t start = p.minute();
            check(p.daycareMinutesToReturn() == R.betrMax, "daycare (d): the maximum duration right after the hand-over");
            int32_t steps = 0;
            while (p.alive() && p.mode() == game::kDaycare) {
                keepWell(p);
                p.tick();
                steps++;
                if (p.mode() != game::kDaycare) break;
                check(p.daycareMinutesToReturn() == R.betrMax - (p.minute() - start),
                      "daycare (d): counts down with the minutes, minute " + std::to_string(p.minute()));
                if (steps == R.betrMax / 2) check(p.daycareMinutesToReturn() == R.betrMax - R.betrMax / 2, "daycare (d): in the middle");
                if (p.minute() == start + R.betrMax - 1) check(p.daycareMinutesToReturn() == 1, "daycare (d): 1 minute before the return");
            }
            check(p.minute() == start + R.betrMax && p.mode() == game::kAwake, "daycare (d): the return after the maximum duration");
            check(p.daycareMinutesToReturn() == 0, "daycare (d): 0 after the return");
        }
        // (d) a pick-up ends the count as well
        {
            rng::Mulberry32 rnd(seed(6));
            game::Pet p;
            p.start(R, rnd, clock);
            while (p.alive() && p.minute() < 200) {
                keepWell(p);
                p.tick();
            }
            p.daycareStart();
            for (int32_t k = 0; k < R.betrMin; k++) {
                keepWell(p);
                p.tick();
            }
            check(p.canDaycareEnd() && p.daycareMinutesToReturn() == R.betrMax - R.betrMin, "daycare (d): the rest at the minimum duration");
            p.daycareEnd();
            check(p.daycareMinutesToReturn() == 0, "daycare (d): 0 after the pick-up");
        }
    }
}

// Baby: Mahlzeiten von Satt 0 bis zur Ablehnung. Standard-Portion 75 % von 40 Satt = 30 je Mahlzeit, also drei (bei 50 % waren es vier).
void testBabyMeals() {
    const struct {
        double portion, perMeal;
        int meals;
    } cases[] = {{75, 30, 3}, {50, 20, 4}};
    for (const auto& c : cases) {
        const std::string what = "Portion " + num(c.portion) + " %";
        Life L(0, 10 * 60, 1, [&c](Balance& b) { b.alter.baby.portion = c.portion; });
        if (c.portion == 75) check(defaultBalance().alter.baby.portion == 75, "Standard 75 %");
        L.run(6, true);
        game::Pet& p = L.pet;
        check(p.stage() == 1, what + ": Baby");
        p.satt = 0;
        int meals = 0;
        while (p.canFeed() && meals < 10) {
            const double before = p.satt;
            p.feed();
            meals++;
            check(std::fabs(p.satt - before - c.perMeal) < 1e-9, what + ": Satt je Mahlzeit " + num(p.satt - before));
        }
        check(meals == c.meals, what + ": " + std::to_string(meals) + " Mahlzeiten bis zur Ablehnung");
    }
}

}  // namespace

void ruleCases() {
    runCase("Baby-Portion: von Satt 0 drei Mahlzeiten bis zur Ablehnung", testBabyMeals);
    runCase("Betreuung: das Lebensende wartet bis zur Rueckkehr (Engel im ersten Minuten-Schritt danach), Restzeit bis zur Rueckkehr",
            testDaycareEndOfLife);
    runCase("Schwierigkeit: Faktoren der gewaehlten Stufe wirken getrennt, andere Stufen nicht", testLevelFactors);
    runCase("Stufe „Alle“: Einzelrechnung ohne Job nimmt die Normal-Faktoren", testLevelAllCompile);
    runCase("Job mit Stufe „Alle“: je Stufe exakt == Einzellauf der Stufe (inkl. Beispiel-Laeufe), Fortschritt", testJobAll);
    runCase("Unruhige Nacht: HP faellt nie unter min(HP beim Eintritt, Boden 40)", testRestlessFloor);
    runCase("Allein gelassen: HP-Boden 30, Tagesbudget, Blick beendet den Schutz", testAlone);
    runCase("Erster Blick nach unruhiger Nacht: Werte vor den Aktionen, Naechte ohne Blick nicht im Mittel", testMorningLook);
    runCase("Erster Blick nach unruhiger Nacht: Naechte mit Nachtschlaf in der Schonzeit zaehlen nicht (Taghell 06:00)",
            testMorningAfterSleep);
    runCase("Haeufchen-Uhr: Abstand je Stufe gewuerfelt in [Abstand x (1 - Streuung), Abstand]; ohne Mahlzeit wartet das Haeufchen",
            testPoopClock);
    runCase("Haeufchen-Uhr: Haeufchen nach Mahlzeit 0 und 120 min (0 = Minute nach der Mahlzeit)", testPoopDelay);
    runCase("Haeufchen-Uhr: ohne jede Mahlzeit nie ein Haeufchen (Uhr wartet), Streuung 0 = fester Abstand", testPoopNoMeal);
    runCase("Haeufchen-Grenze: vernachlaessigt nie mehr als „Haeufchen hoechstens“ (3, 1, 8), danach uebersprungen, Uhr startet neu",
            testPoopLimit);
    runCase("Schmutz je Haeufchen: Hygiene sinkt je liegendem Haeufchen schneller (0/1/3), gedaempft wie der Abbau", testPoopDrain);
    runCase("Sauber machen: Standard 0 aendert die Hygiene nicht, nimmt nur das Haeufchen weg", testCleanKeepsHygiene);
    runCase("Mangel jetzt: deficitNow == deficit nach jedem Minuten-Schritt (Profile, Leben), Aktionen wirken sofort", testDeficitNow);
    runCase("Harmful heaps: after the tolerance, oldest first, none after cleaning, age rests in the protected sleep", testHarmfulPoops);
    runCase("Determinismus: gleicher Seed -> gleiche Ergebnisse", testDeterminism);
    runCase("Beispiel-Laeufe aendern die Ergebnisse nicht", testTracesNeutral);
    runCase("Plausibilitaet mit Standardwerten", testPlausibility);
    runCase("Beispiel-Laeufe vorhanden und konsistent", testExampleRuns);
    runCase("Aggregat je Altersstufe: Summen passen zu den Gesamtwerten und zum Beispiel-Lauf", testAggStages);
}

}  // namespace test
}  // namespace tama
