// Tests: Regeln aus Runde G als Regler (S9). Die Standardwerte stammen aus dem Balancing
// (Paket A: die Regeln sind an); die Pruefungen der Standardwerte stehen je Regel hier und in
// test_config.cpp. Die Tests rechnen von den Werten vor dem Balancing aus (setPreBalancing:
// jede Regel aus bzw. alter Wert), schalten je Regel ein und rechnen direkt an der Spiellogik
// (game::Pet) bzw. im Simulator (Kind-Modell, Beispiel-Lauf) nach:
//   mittlere Zone        hp.mittel_unter, hp.mittel_faktor
//   Heil-Buff            hp.medizin_modus
//   Haeufchen nachts     schlaf.haeufchen_nacht_max, schlaf.schonzeit_haeufchen
//   Spass in der Nacht   schlaf.schonzeit_spass_modus, schlaf.schonzeit_spass
//   Licht an             Pet::lightOn, profile.*.verhalten.licht_morgen
//   Betreuung            betreuung.min_dauer, betreuung.modus, betreuung.abbau
//   ruhiges Spiel        aktionen.spielen_krank_spass, aktionen.spielen_krank_fitness
//   Erholung             hp.mittel_erholung (Erholung trotz mittlerer Zone)
//   Kontroll-Blick       profile.*.verhalten.nacht_licht (Licht an, schauen, Licht aus)
//   Licht aus            schlaf.licht_aus_ab bis schlaf.taghell_ab (kein Einschlafen nach der Schonzeit)
// Regeln aus Runde J (ebenfalls von den Werten vor dem Balancing aus):
//   Betreuung            betreuung.spass_min 0 (J1), betreuung.max_dauer 10 h (J5)
//   Langeweile ruht      hp.langeweile_muede_pause (J2)
//   Medizin-Ablehnung    hp.medizin_ablehnen (J4; Kind pflegt das gesperrte Beduerfnis)
//   Nickerchen abends    schlaf.unruhig_nickerchen (J6)
//   Nachtschlaf          Medizin weckt (Nachtschlaf und Nickerchen), schlaf.wieder_einschlafen_aus/_an (J7)
//   Heil-Buff-Dauer      Bugfix N1 (genau hp.medizin_dauer Minuten)

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "src/core/game/game.h"
#include "src/core/rng/rng.h"
#include "tools/sim/config.h"
#include "tools/sim/sim.h"
#include "tools/sim/test_util.h"

namespace tama {
namespace test {

namespace {

constexpr int kNormal = 1;

uint32_t seed(int run) { return rng::seedFor(1, run); }

// Werte vor dem Balancing (alle Regeln aus Runde G aus, alte Schwellen und Faktoren).
SimConfig oldCfg() {
    SimConfig c;
    setPreBalancing(c);
    return c;
}

// Werte vor dem Balancing ohne Zufallskrankheit, dazu edits.
SimConfig cfgWith(const std::vector<std::pair<const char*, double>>& edits) {
    SimConfig c = oldCfg();
    sim::setNum(c, "hp.krankheit_chance", 0);
    for (const auto& e : edits) sim::setNum(c, e.first, e.second);
    return c;
}

// Wie cfgWith, aber Maengel kosten kein HP (das Tier lebt bis zum Ende).
SimConfig noLossCfg(const std::vector<std::pair<const char*, double>>& edits) {
    SimConfig c = cfgWith({});
    for (const char* k : {"hp.verlust_hunger", "hp.verlust_muede", "hp.verlust_langeweile", "hp.verlust_haeufchen", "hp.verlust_dreckig"}) {
        sim::setNum(c, k, 0);
    }
    for (const auto& e : edits) sim::setNum(c, e.first, e.second);
    return c;
}

// Tier direkt an der Spiellogik, ab Startuhrzeit start bis nach dem Schluepfen gerechnet.
class Lab {
public:
    explicit Lab(const SimConfig& c, int32_t start = 900) : rnd_(1) {
        game::compile(c.bal, R);
        p.start(R, rnd_, start);
        while (p.tick().egg) {
        }
    }
    Lab(const Lab&) = delete;
    Lab& operator=(const Lab&) = delete;

    void set(double hp, double satt, double fit, double spass, double hyg) {
        p.hp = hp;
        p.satt = satt;
        p.fit = fit;
        p.spass = spass;
        p.hyg = hyg;
    }
    // Eine Minute: Blick (kein Allein-Schutz), ggf. Haeufchen weg (weckt!), dann rechnen.
    const game::MinuteInfo& step(bool clean = true) {
        p.noteLook();
        while (clean && p.poopCount() > 0) p.clean(0);
        return p.tick();
    }

    game::Rules R;
    game::Pet p;

private:
    rng::Mulberry32 rnd_;
};

// Ein ganzes Leben mit einfacher Pflege direkt an der Spiellogik: ausserhalb des Schonzeit-Schlafs
// (prot) fuettern, baden und Haeufchen wegmachen (cleanOk(info) entscheidet), um 20:00 Licht aus.
// hook(pet, info, werteVorher) laeuft nach jedem gerechneten Tick (nicht Ei, nicht Tod) vor der Pflege.
struct Before {
    double hyg = 0, spass = 0, satt = 0;
    int poops = 0;
};
void runCared(const game::Rules& R, uint32_t s, const std::function<bool(const game::MinuteInfo&)>& cleanOk,
              const std::function<void(game::Pet&, const game::MinuteInfo&, const Before&)>& hook) {
    rng::Mulberry32 rnd(s);
    game::Pet p;
    p.start(R, rnd, 900);
    while (p.alive()) {
        Before b;
        b.hyg = p.hyg;
        b.spass = p.spass;
        b.satt = p.satt;
        b.poops = p.poopCount();
        const game::MinuteInfo& in = p.tick();
        if (in.egg) continue;
        if (in.died) break;
        hook(p, in, b);
        p.noteLook();
        if (!in.prot) {
            if (cleanOk(in)) {
                while (p.poopCount() > 0) p.clean(0);
            }
            if (p.satt < 50 && p.canFeed()) p.feed();
            if (p.hyg < 30 && p.canBath()) p.bath();
        }
        if (in.mod == 1200 && p.canLightOff()) p.lightOff();
        p.clampAll();
    }
}

bool always(const game::MinuteInfo&) { return true; }

/* ------------------------------------------------------------------ mittlere Zone */

void testMidZone() {
    const char* const names[] = {"Satt", "", "Spass", "", "Hygiene"};
    {
        const SimConfig c = cfgWith({{"hp.mittel_unter", 50}, {"hp.mittel_faktor", 25}});
        Lab L(c);
        const game::Rules& R = L.R;
        check(R.midU == 50 && R.midF == 0.25, "Regeln: mittlere Zone 50, Faktor 25 %");
        for (int cause : {game::kCauseHunger, game::kCauseBored, game::kCauseDirt}) {
            const std::string what = names[cause];
            auto setV = [&](double v) {
                L.set(80, 100, 100, 100, 100);
                if (cause == game::kCauseHunger) L.p.satt = v;
                else if (cause == game::kCauseBored) L.p.spass = v;
                else L.p.hyg = v;
            };
            // mittlere Zone: Anteil des Verlusts, Mangel ohne starke Zone, keine Erholung
            setV(30);
            L.step();
            check(L.p.hp == 80 - R.loss[cause] * R.midF, what + " 30: HP " + num(L.p.hp) + " statt " + num(80 - R.loss[cause] * R.midF));
            check(L.p.deficit(cause) && !L.p.deficitStrong(cause), what + " 30: Mangel der mittleren Zone");
            // starke Zone: voller Verlust
            setV(5);
            L.step();
            check(L.p.hp == 80 - R.loss[cause], what + " 5: voller Verlust");
            check(L.p.deficit(cause) && L.p.deficitStrong(cause), what + " 5: Mangel der starken Zone");
            // darueber: kein Mangel, Erholung
            setV(60);
            L.step();
            check(L.p.hp == 80 + R.heal && !L.p.deficit(cause), what + " 60: Erholung ohne Mangel");
        }
        // Muedigkeit hat keine Zonen
        L.set(80, 100, 30, 100, 100);
        L.step();
        check(!L.p.deficit(game::kCauseTired) && L.p.hp == 80 + R.heal, "Fitness 30: kein Mangel (keine Zonen)");
    }
    {
        // Faktor 0: kostet nichts, blockiert aber die Erholung
        Lab L(cfgWith({{"hp.mittel_unter", 50}, {"hp.mittel_faktor", 0}}));
        L.set(80, 30, 100, 100, 100);
        L.step();
        check(L.p.hp == 80 && L.p.deficit(game::kCauseHunger), "Faktor 0: kein Verlust, keine Erholung");
    }
    {
        // Standard (0) und Grenze nicht ueber der Schwelle: keine mittlere Zone
        for (double mu : {0.0, 10.0}) {
            Lab L(cfgWith({{"hp.mittel_unter", mu}}));
            L.set(80, 12, 100, 100, 100);
            L.step();
            check(L.p.hp == 80 + L.R.heal && !L.p.deficit(game::kCauseHunger), "Grenze " + num(mu) + ": Satt 12 ohne Mangel");
        }
    }
    {
        // Tod nur durch die mittlere Zone: Ursache Verhungern; Allein-Schutz und Boden wirken nicht (Blick je Minute)
        Lab L(cfgWith({{"hp.mittel_unter", 50}, {"hp.mittel_faktor", 100}, {"hp.verlust_hunger", 30}}));
        int minutes = 0;
        bool strong = false;
        while (L.p.alive() && minutes < 1000) {
            L.p.satt = 30;
            L.p.spass = L.p.fit = L.p.hyg = 100;
            const game::MinuteInfo& in = L.step();
            strong = strong || L.p.deficitStrong(game::kCauseHunger);
            minutes++;
            if (in.died) break;
        }
        check(L.p.dead() && L.p.cause() == game::kCauseHunger && !strong,
              "Tod durch mittlere Zone: Ursache " + std::to_string(L.p.cause()) + " nach " + std::to_string(minutes) + " min");
        note("Satt 30 (mittlere Zone, Faktor 100 %, 30 HP/h): Tod nach " + std::to_string(minutes) + " min");
    }
    {
        // Aggregat: Mangel-Minuten (beide Zonen) und davon starke Zone; ohne Zone (alter Wert 0) gleich
        SimConfig c0 = oldCfg();
        sim::setNum(c0, "simulation.laeufe", 10);
        sim::JobOptions opt0;
        opt0.traces = false;
        const sim::JobResult r0 = sim::runJob(c0, opt0);
        bool eq = true;
        double defMin = 0;
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            const sim::Agg& A = r0.levels[0].profiles[pk].agg;
            for (int s = 0; s < 6; s++) {
                for (int k : {0, 2, 4}) {
                    eq = eq && A.defStrongMinStage[s][k] == A.defMinStage[s][k];
                    defMin += A.defMinStage[s][k];
                }
            }
        }
        check(eq && defMin > 0, "ohne mittlere Zone: starke Zone == Mangel-Minuten");
        SimConfig c = oldCfg();
        sim::setNum(c, "hp.mittel_unter", 50);
        sim::setNum(c, "simulation.laeufe", 20);
        sim::JobOptions opt;
        opt.traces = false;
        const sim::JobResult r = sim::runJob(c, opt);
        double all[5] = {}, strongMin[5] = {};
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            const sim::Agg& A = r.levels[0].profiles[pk].agg;
            for (int s = 0; s < 6; s++) {
                for (int k = 0; k < 5; k++) {
                    all[k] += A.defMinStage[s][k];
                    strongMin[k] += A.defStrongMinStage[s][k];
                }
            }
        }
        for (int k : {0, 2, 4}) check(strongMin[k] < all[k], std::string(names[k]) + ": starke Zone nicht kleiner als alle Mangel-Minuten");
        check(strongMin[1] == 0 && strongMin[3] == 0, "Muedigkeit/Haeufchen ohne starke Zone");
        note("Mangel-Minuten gesamt/starke Zone (Satt, Spass, Hygiene): " + num(all[0]) + "/" + num(strongMin[0]) + ", " + num(all[2]) + "/" +
             num(strongMin[2]) + ", " + num(all[4]) + "/" + num(strongMin[4]));
    }
}

/* ------------------------------------------------------------------ Heil-Buff */

void testMedicineMode() {
    check(SimConfig{}.bal.hp.medizin_modus == 0, "Standard: Heil-Buff wirkt immer");
    for (int mode : {1, 0}) {
        Lab L(cfgWith({{"hp.mittel_unter", 50}, {"hp.medizin_modus", mode}}));
        const game::Rules& R = L.R;
        const std::string m = "Modus " + std::to_string(mode) + ": ";
        L.set(40, 100, 100, 100, 100);
        L.step();
        check(L.p.sick() && L.p.canMedicine(), m + "krank");
        L.p.giveMedicine();
        // starke Zone (Satt 5)
        L.set(40, 5, 100, 100, 100);
        L.step();
        const double strongWant = mode == 1 ? 40 - R.loss[game::kCauseHunger] : 40 - R.loss[game::kCauseHunger] + R.medHp;
        check(L.p.hp == strongWant, m + "starker Mangel: HP " + num(L.p.hp) + " statt " + num(strongWant));
        if (mode == 1) check(L.p.hp < 40, m + "HP sinkt trotz Heil-Buff");
        else check(L.p.hp > 40, m + "HP steigt trotz Mangel");
        if (mode == 0) continue;
        // nur mittlere Zone bzw. Muedigkeit: Stillstand (hoechstens gleich, Verlust ausgeglichen)
        for (int k = 0; k < 2; k++) {
            if (k == 0) L.set(40, 30, 100, 100, 100);
            else L.set(40, 100, 5, 100, 100);
            L.step();
            check(L.p.hp <= 40 && L.p.hp > 40 - 1e-9, m + (k ? "Muedigkeit" : "mittlere Zone") + ": HP " + num(L.p.hp) + " statt 40");
        }
        // starke und mittlere Zone zugleich: nur der Verlust der mittleren Zone wird ausgeglichen
        L.set(40, 5, 100, 30, 100);
        L.step();
        const double both = 40 - R.loss[game::kCauseHunger];
        check(std::fabs(L.p.hp - both) < 1e-9 && L.p.hp < 40, m + "stark + mittel: HP " + num(L.p.hp) + " statt " + num(both));
        // ohne Mangel: voller Heil-Buff plus Erholung
        L.set(40, 100, 100, 100, 100);
        L.step();
        check(L.p.hp == 40 + R.heal + R.medHp, m + "ohne Mangel: Erholung + Heil-Buff");
    }
    {
        // nicht starke Verluste groesser als der Heil-Buff (30 HP/h gegen 10 HP/h): HP sinkt um die Differenz
        Lab L(cfgWith({{"hp.mittel_unter", 50}, {"hp.mittel_faktor", 100}, {"hp.verlust_langeweile", 30}, {"hp.medizin_modus", 1},
                       {"hp.medizin_hp", 10}}));
        L.set(40, 100, 100, 100, 100);
        L.step();
        L.p.giveMedicine();
        L.set(40, 100, 100, 30, 100);
        L.step();
        const double want = 40 - L.R.loss[game::kCauseBored] + L.R.medHp;
        check(std::fabs(L.p.hp - want) < 1e-9, "Verlust > Heil-Buff: HP " + num(L.p.hp) + " statt " + num(want));
    }
}

/* ------------------------------------------------------------------ Haeufchen nachts */

// Haeufchen werden nur von 9:00 bis 16:00 weggemacht: abends liegende bleiben ueber Nacht liegen.
// Ohne Mahlzeit in der Nacht kommt dort hoechstens ein Haeufchen dazu (Uhr wartet auf die Mahlzeit);
// die Grenze zaehlt alle liegenden Haeufchen.
void testNightPoopMax() {
    for (double nmax : {0.0, 1.0, 2.0}) {
        const SimConfig c = noLossCfg({{"schlaf.haeufchen_nacht_max", nmax}});
        game::Rules R;
        game::compile(c.bal, R);
        const std::string what = "nachts hoechstens " + num(nmax);
        int mornings = 0, maxMorning = 0, maxAtNight = 0, skippedNight = 0, appearedNight = 0, skipBelow = 0;
        for (int r = 0; r < 3; r++) {
            runCared(R, seed(r), [](const game::MinuteInfo& in) { return in.mod >= 540 && in.mod < 960; },
                     [&](game::Pet& p, const game::MinuteInfo& in, const Before& b) {
                         if (in.prot && in.poopAppeared) {
                             appearedNight++;
                             if (p.poopCount() > maxAtNight) maxAtNight = p.poopCount();
                             if (nmax > 0 && p.poopCount() > nmax) {
                                 check(false, what + ": " + std::to_string(p.poopCount()) + " Haeufchen (Minute " + std::to_string(in.minute) + ")");
                             }
                         }
                         if (in.prot && in.poopSkipped) {
                             skippedNight++;
                             if (b.poops < nmax && b.poops < R.poopMax) skipBelow++;
                         }
                         if (in.mod == static_cast<int32_t>(R.schonBis)) {  // erste Minute nach der Schonzeit, vor der Pflege
                             mornings++;
                             if (p.poopCount() > maxMorning) maxMorning = p.poopCount();
                         }
                     });
        }
        note(what + ": " + std::to_string(mornings) + " Morgen, morgens hoechstens " + std::to_string(maxMorning) +
             " Haeufchen, nachts erschienen " + std::to_string(appearedNight) + " (danach hoechstens " + std::to_string(maxAtNight) +
             " liegend), uebersprungen " + std::to_string(skippedNight));
        check(mornings >= 30 && appearedNight >= 1, what + ": zu wenige Morgen bzw. Haeufchen in der Nacht");
        check(skipBelow == 0, what + ": uebersprungen, obwohl Platz war");
        if (nmax == 0) check(maxAtNight >= 2, what + ": ohne Regel nachts nie ein Haeufchen zu einem liegenden (Test ohne Aussagekraft)");
        if (nmax == 1) check(maxAtNight == 1 && skippedNight > 0, what + ": nie uebersprungen");
        if (nmax == 2) check(maxAtNight == 2, what + ": Grenze nie erreicht");
    }
}

void testPoopRest() {
    check(SimConfig{}.bal.schlaf.schonzeit_haeufchen == 1 && SimConfig{}.bal.schlaf.haeufchen_nacht_max == 1,
          "Standard: Haeufchen ruhen, nachts hoechstens 1");
    for (int rest : {1, 0}) {
        const SimConfig c = noLossCfg({{"schlaf.schonzeit_haeufchen", rest}});
        game::Rules R;
        game::compile(c.bal, R);
        const std::string what = rest ? "ruhen: " : "wie am Tag: ";
        const int32_t morning = static_cast<int32_t>(R.schonBis), tol = static_cast<int32_t>(R.poopTol);
        int mornings = 0, defAt7 = 0, defLater = 0, drainMin = 0;
        for (int r = 0; r < 3; r++) {
            // Haeufchen bleiben morgens bis 9:00 liegen
            runCared(R, seed(r), [](const game::MinuteInfo& in) { return in.mod < 420 || in.mod >= 540; },
                     [&](game::Pet& p, const game::MinuteInfo& in, const Before& b) {
                         if (in.prot && b.poops > 0 && p.hyg > 0) {
                             const double base = R.rHyg * R.hygF[p.stage()] * R.brake;
                             const double want = rest ? base : base + R.poopDrain * b.poops * R.brake;
                             if (std::fabs((b.hyg - p.hyg) - want) > 1e-9) {
                                 check(false, what + "Hygiene -" + num(b.hyg - p.hyg) + " statt -" + num(want) + " (Minute " +
                                                  std::to_string(in.minute) + ")");
                             }
                             drainMin++;
                         }
                         if (in.mod < morning || in.mod >= morning + tol) return;
                         const bool night = p.poopCount() > 0 && p.poopTime(0) < in.minute - (in.mod - morning);
                         if (!night) return;
                         const bool def = p.deficit(game::kCausePoop);
                         if (in.mod == morning) {
                             mornings++;
                             defAt7 += def ? 1 : 0;
                         }
                         // ruhen: Liegezeit zaehlt erst ab 7:00 (1 min um 7:00), Mangel ab 7:00 + Toleranz - 1;
                         // wie am Tag: Liegezeit seit dem Erscheinen
                         const bool want = rest ? in.mod - morning + 1 >= tol : in.minute - p.poopTime(0) >= tol;
                         if (def != want) {
                             check(false, what + "Toleranz-Mangel " + std::to_string(def) + " um Minute " + std::to_string(in.mod) + " des Tages");
                         }
                         defLater += def ? 1 : 0;
                     });
        }
        note(what + std::to_string(mornings) + " Morgen mit Haeufchen aus der Nacht, davon Toleranz-Mangel um 7:00: " + std::to_string(defAt7) +
             "; Schonzeit-Minuten mit Haeufchen " + std::to_string(drainMin));
        check(mornings >= 10 && drainMin >= 300 && defLater > 0, what + "Test ohne Aussagekraft");
        if (rest) check(defAt7 == 0, what + "Toleranz-Mangel um 7:00");
        else check(defAt7 > 0, what + "altes Haeufchen kostet um 7:00 nie sofort HP");
    }
}

/* ------------------------------------------------------------------ Spass in der Schonzeit */

void testSpassNight() {
    {
        game::Rules Rd, R0, R1, R2, R3;
        game::compile(SimConfig{}.bal, Rd);
        game::compile(oldCfg().bal, R0);
        game::compile(cfgWith({{"schlaf.schonzeit_spass_modus", 1}, {"schlaf.schonzeit_spass", 25}}).bal, R1);
        game::compile(cfgWith({{"schlaf.schonzeit_spass_modus", 1}, {"schlaf.schonzeit_spass", 150}}).bal, R2);
        game::compile(cfgWith({{"schlaf.schonzeit_spass", 150}, {"schlaf.schonzeit_abbau", 40}}).bal, R3);
        check(Rd.brakeSpass == 0.5 && Rd.brake == 0.25, "Standard: eigener Wert 50 % (Abbau 25 %)");
        check(R0.brakeSpass == R0.brake, "alte Regel: wie Abbau in der Schonzeit");
        check(R1.brakeSpass == R1.brake, "eigener Wert 25 = Abbau 25 (bitgleich)");
        check(R2.brakeSpass == 1.5 && R2.brake == 0.25, "eigener Wert 150 %");
        check(R3.brakeSpass == 0.4, "Modus wie Abbau: Wert ignoriert, folgt dem Abbau");
    }
    const SimConfig c = noLossCfg({{"schlaf.schonzeit_spass_modus", 1}, {"schlaf.schonzeit_spass", 100}});
    game::Rules R;
    game::compile(c.bal, R);
    int prot = 0;
    runCared(R, seed(0), always, [&](game::Pet& p, const game::MinuteInfo& in, const Before& b) {
        if (!in.prot) {
            p.spass = 100;  // "spielen"
            return;
        }
        if (p.spass <= 0 || p.satt <= 0) return;
        const double wantSp = R.rSpass * R.spielF[p.stage()], wantSa = R.rSatt * R.hungerF[p.stage()] * R.brake;
        if (std::fabs((b.spass - p.spass) - wantSp) > 1e-9 || std::fabs((b.satt - p.satt) - wantSa) > 1e-9) {
            check(false, "Minute " + std::to_string(in.minute) + ": Spass -" + num(b.spass - p.spass) + " statt -" + num(wantSp) + ", Satt -" +
                             num(b.satt - p.satt) + " statt -" + num(wantSa));
        }
        prot++;
    });
    check(prot >= 300, "zu wenige Schonzeit-Minuten: " + std::to_string(prot));
    note("Spass-Abbau 100 % in der Schonzeit, Satt weiter 25 %: " + std::to_string(prot) + " Minuten geprueft");
}

/* ------------------------------------------------------------------ Licht an */

// Bis 20:00 rechnen, Licht aus, bis zum Nachtschlaf rechnen.
void toNightSleep(Lab& L) {
    while (L.p.info().mod != 1200) L.step(false);
    L.p.lightOff();
    for (int k = 0; k < 30 && L.p.mode() != game::kNightSleep; k++) L.step(false);
}

void testLightOn() {
    {
        Lab L(cfgWith({}), 1140);
        check(!L.p.canLightOn() && L.p.lampOn(), "Licht an: nur wenn aus");
        toNightSleep(L);
        check(L.p.mode() == game::kNightSleep && L.p.info().schon, "Nachtschlaf in der Schonzeit");
        L.p.fit = 95;  // fit genug zum Aufwachen; ohne Licht schlaeft es weiter
        L.step(false);
        check(L.p.mode() == game::kNightSleep, "fit, Licht aus: schlaeft");
        check(L.p.canLightOn(), "Licht aus: an moeglich");
        L.p.lightOn();
        check(L.p.lampOn() && !L.p.canLightOn() && L.p.mode() == game::kNightSleep, "Licht an weckt nicht sofort");
        L.step(false);
        check(L.p.mode() == game::kNightSleep, "1 min Licht: schlaeft noch");
        L.step(false);
        check(L.p.mode() == game::kAwake && L.p.info().schon, "nach mehr als 1 min Licht wach (in der Schonzeit)");
        // wach bei Licht in der Schonzeit: schlaeft nicht wieder ein
        for (int k = 0; k < 30; k++) L.step(false);
        check(L.p.mode() == game::kAwake, "Licht an: bleibt wach");
    }
    {
        Lab L(cfgWith({}), 1140);
        toNightSleep(L);
        L.p.fit = 50;
        L.p.lightOn();
        bool asleep = true;
        for (int k = 0; k < 60; k++) asleep = asleep && L.step(false).mode0 == game::kNightSleep && L.p.mode() == game::kNightSleep;
        check(asleep, "unfit (Fitness 50): Licht an weckt nicht (60 min)");
    }
    // Kind: Morgen-Ritual beim ersten Blick des Tages ausserhalb der Nacht
    const char* const lm = "profile.normal.verhalten.licht_morgen";
    for (double pct : {0.0, 100.0}) {
        SimConfig c = oldCfg();
        sim::setNum(c, lm, pct);
        game::Rules R;
        game::compile(c.bal, R);
        sim::KidRules K;
        sim::compileKid(c, R, kNormal, K);
        int on = 0, early = 0;
        bool once = true, inDay = true;
        for (int r = 0; r < 5; r++) {
            sim::Trace tr;
            sim::Agg A;
            sim::runLife(R, K, seed(r), A, &tr);
            std::map<int, int> perDay;
            for (size_t q = 0; q + 1 < tr.acts.size(); q += 2) {
                const int t = tr.acts[q];
                if (tr.acts[q + 1] != 5 || t == 0) continue;
                const bool lampNow = tr.state[static_cast<size_t>(t)] & 8, lampBefore = tr.state[static_cast<size_t>(t - 1)] & 8;
                if (!lampNow || lampBefore) continue;  // Licht aus bzw. Licht war schon an
                on++;
                const int abs = static_cast<int>(tr.startMin) + t, mod = abs % 1440;
                inDay = inDay && K.sec[mod] != 0;
                if (++perDay[abs / 1440] > 1) once = false;
                if (mod < R.taghell) early++;
            }
        }
        const std::string what = "Licht an am Morgen " + num(pct) + " %: ";
        note(what + std::to_string(on) + " mal Licht an (" + std::to_string(early) + " vor Taghell)");
        if (pct == 0) {
            check(on == 0, what + "Licht an ohne Ritual");
        } else {
            check(on >= 20 && early == on, what + "zu selten bzw. nach Taghell");
            check(once && inDay, what + "mehr als einmal am Tag bzw. nachts");
        }
    }
}

/* ------------------------------------------------------------------ Betreuung */

void testDaycareMin() {
    check(SimConfig{}.bal.betreuung.min_dauer == 60, "Standard: Mindestdauer 60 min");
    for (double md : {60.0, 0.0, 135.0}) {
        Lab L(cfgWith({{"betreuung.min_dauer", md}}));
        check(!L.p.canDaycareEnd(), "nicht in Betreuung: kein Abholen");
        L.p.daycareStart();
        const int32_t m0 = L.p.minute();
        bool ok = true;
        for (int k = 0; k <= 200; k++) {
            const bool want = L.p.minute() - m0 >= md;
            if (L.p.canDaycareEnd() != want) ok = false;
            if (want) break;
            L.step();
        }
        check(ok && L.p.minute() - m0 == static_cast<int32_t>(md), "Mindestdauer " + num(md) + ": abholbar ab Minute " +
                                                                       std::to_string(L.p.minute() - m0));
        L.p.daycareEnd();
        check(L.p.mode() == game::kAwake, "abgeholt");
    }
    // Kind: Schulende schon um 8:00, Mindestdauer 120 min -> holt nicht vor 9:30 ab
    for (double md : {120.0, 0.0}) {
        SimConfig c;
        sim::setNum(c, "tagesabschnitte.mittag_ab", 480);
        sim::setNum(c, "betreuung.min_dauer", md);
        game::Rules R;
        game::compile(c.bal, R);
        sim::KidRules K;
        sim::compileKid(c, R, kNormal, K);
        int stays = 0, shortStays = 0;
        for (int r = 0; r < 5; r++) {
            sim::Trace tr;
            sim::Agg A;
            sim::runLife(R, K, seed(r), A, &tr);
            for (int t = 0; t < tr.len; t++) {
                if ((tr.state[static_cast<size_t>(t)] & 7) != game::kDaycare) continue;
                const int t0 = t;
                while (t < tr.len && (tr.state[static_cast<size_t>(t)] & 7) == game::kDaycare) t++;
                if (t >= tr.len) break;  // Lebensende in der Betreuung
                stays++;
                if (t - t0 < 120) shortStays++;
                if (t - t0 < md) check(false, "Mindestdauer " + num(md) + ": abgeholt nach " + std::to_string(t - t0) + " min");
            }
        }
        note("Mindestdauer " + num(md) + " (Schulende 8:00): " + std::to_string(stays) + " Betreuungen, davon " + std::to_string(shortStays) +
             " unter 120 min");
        check(stays >= 10, "zu wenige Betreuungen");
        if (md == 0) check(shortStays > 0, "ohne Mindestdauer nie frueh abgeholt (Test ohne Aussagekraft)");
    }
}

// Betreuung "sinkt langsam" (betreuung.modus 1): keine Anhebung, nichts weggeraeumt; Satt, Spass,
// Fitness sinken mit betreuung.abbau bis min(Wert bei der Abgabe, Untergrenze); Hygiene bleibt,
// liegende Haeufchen kosten nichts, ihre Liegezeit ruht bis zum Abholen.
void testDaycareSlow() {
    check(SimConfig{}.bal.betreuung.modus == 1 && SimConfig{}.bal.betreuung.abbau == 50, "Standard: sinkt langsam, Abbau 50 %");
    {
        game::Rules Rd, R0;
        game::compile(SimConfig{}.bal, Rd);
        game::compile(oldCfg().bal, R0);
        check(Rd.betrMode == 1 && Rd.poopAgeOwn, "Standard: Liegezeit eigen gezaehlt");
        check(R0.betrMode == 0 && !R0.poopAgeOwn, "alte Regel: Liegezeit seit dem Erscheinen");
    }
    for (int mode : {1, 0}) {
        const std::string m = "Modus " + std::to_string(mode) + ": ";
        Lab L(cfgWith({{"betreuung.modus", mode}, {"betreuung.abbau", 50}}));
        const game::Rules& R = L.R;
        check(R.betrMode == mode && R.betrAbbau == 0.5 && R.poopAgeOwn == (mode == 1), m + "Regeln");
        // ein Haeufchen holen (Mahlzeit, rechnen bis es liegt), dann 10 min liegen lassen
        L.p.feed();
        int32_t appeared = -1;
        for (int k = 0; k < 300 && L.p.poopCount() == 0; k++) {
            L.set(100, 100, 100, 100, 100);
            if (L.step(false).poopAppeared) appeared = L.p.minute();
        }
        for (int k = 0; k < 10; k++) L.step(false);
        check(L.p.poopCount() == 1 && appeared >= 0 && !L.p.deficit(game::kCausePoop), m + "ein Haeufchen liegt (10 min)");
        // Abgabe: Satt 60 (Boden 40), Fitness 45 (Boden 40), Spass 5 (unter der Untergrenze 10: Boden 5)
        L.set(80, 60, 45, 5, 70);
        L.p.daycareStart();
        const int32_t drop = L.p.minute();
        check(L.p.mode() == game::kDaycare, m + "in Betreuung");
        if (mode == 0) {
            check(L.p.poopCount() == 0 && L.p.satt == 60 && L.p.fit == 45 && L.p.spass == R.bSpass, m + "Haeufchen weg, Spass angehoben");
            continue;
        }
        check(L.p.poopCount() == 1 && L.p.satt == 60 && L.p.fit == 45 && L.p.spass == 5, m + "nichts angehoben, Haeufchen bleibt");
        const int st = L.p.stage();
        const double dS = R.rSatt * R.hungerF[st] * R.betrAbbau, dF = R.rFit * R.betrAbbau;
        bool ok = true, poopOk = true;
        int sattFloor = -1, fitFloor = -1;
        for (int k = 1; k <= 150; k++) {
            const double s0 = L.p.satt, f0 = L.p.fit;
            double ws = s0 - dS, wf = f0 - dF;
            if (ws < 40) ws = 40;
            if (wf < 40) wf = 40;
            const game::MinuteInfo& in = L.step(false);
            if (L.p.satt != ws || L.p.fit != wf || L.p.spass != 5 || L.p.hyg != 70 || L.p.hp != 80) {
                if (ok) {
                    check(false, m + "Minute " + std::to_string(k) + ": Satt " + num(L.p.satt) + "/" + num(ws) + ", Fitness " + num(L.p.fit) + "/" +
                                     num(wf) + ", Spass " + num(L.p.spass) + ", Hygiene " + num(L.p.hyg) + ", HP " + num(L.p.hp));
                }
                ok = false;
            }
            if (L.p.poopCount() != 1 || L.p.deficit(game::kCausePoop) || in.poopAppeared) poopOk = false;
            if (sattFloor < 0 && L.p.satt == 40) sattFloor = k;
            if (fitFloor < 0 && L.p.fit == 40) fitFloor = k;
        }
        check(ok, m + "Abbau mit 50 % bis zu den Boeden, Hygiene und HP unveraendert");
        check(poopOk, m + "Haeufchen bleibt, kein Toleranz-Mangel, kein neues");
        check(sattFloor > 0 && fitFloor > 0, m + "Boeden erreicht (Satt nach " + std::to_string(sattFloor) + ", Fitness nach " +
                                                 std::to_string(fitFloor) + " min)");
        note(m + "Satt 60 -> 40 nach " + std::to_string(sattFloor) + " min, Fitness 45 -> 40 nach " + std::to_string(fitFloor) +
             " min, Spass 5 bleibt 5");
        // Abholen: die Liegezeit laeuft weiter, Mangel ab Liegezeit (ohne Betreuung) = Toleranz
        check(L.p.canDaycareEnd(), m + "abholbar");
        L.p.daycareEnd();
        const int32_t pick = L.p.minute(), age0 = drop - appeared;
        const int32_t want = pick + static_cast<int32_t>(R.poopTol) - age0;
        int32_t first = -1;
        for (int k = 0; k < 200 && first < 0; k++) {
            L.set(80, 100, 100, 100, 100);
            L.step(false);
            if (L.p.deficit(game::kCausePoop)) first = L.p.minute();
        }
        check(first == want, m + "Toleranz-Mangel ab Minute " + std::to_string(first) + " statt " + std::to_string(want) + " (" +
                                 std::to_string(pick - drop) + " min Betreuung ruhen)");
    }
    // Kind: Abgabe raeumt nicht weg; mit Vergessen bleiben Haeufchen ueber die Betreuung liegen
    for (int mode : {0, 1}) {
        SimConfig c = oldCfg();
        sim::setNum(c, "betreuung.modus", mode);
        sim::setNum(c, "profile.normal.verhalten.vergessen", 50);
        game::Rules R;
        game::compile(c.bal, R);
        sim::KidRules K;
        sim::compileKid(c, R, kNormal, K);
        check(K.betrKeep == (mode == 1), "Kind: Haeufchen bei der Abgabe behalten");
        int stays = 0, kept = 0, goneAtDrop = 0;
        for (int r = 0; r < 5; r++) {
            sim::Trace tr;
            sim::Agg A;
            sim::runLife(R, K, seed(r), A, &tr);
            for (int t = 1; t < tr.len; t++) {
                const bool day = (tr.state[static_cast<size_t>(t)] & 7) == game::kDaycare;
                const bool dayBefore = (tr.state[static_cast<size_t>(t - 1)] & 7) == game::kDaycare;
                if (!day || dayBefore) continue;
                stays++;
                for (size_t q = 0; q + 1 < tr.poops.size(); q += 2) {
                    if (tr.poops[q] >= t) continue;
                    if (tr.poops[q + 1] > t) kept++;
                    else if (tr.poops[q + 1] == t) goneAtDrop++;
                }
            }
        }
        note("Betreuung Modus " + std::to_string(mode) + " (normal, vergisst 50 %): " + std::to_string(stays) + " Abgaben, " + std::to_string(kept) +
             " Haeufchen bleiben liegen, " + std::to_string(goneAtDrop) + " bei der Abgabe weg");
        check(stays >= 10, "zu wenige Abgaben");
        if (mode == 0) check(kept == 0, "Modus 0: Haeufchen ueber die Abgabe liegen geblieben");
        else check(kept > 0, "Modus 1: nie ein Haeufchen ueber die Abgabe (Test ohne Aussagekraft)");
    }
}

/* ------------------------------------------------------------------ Kontroll-Blick */

// Spiellogik: Licht k Minuten an (an nach der Minute i, aus nach der Minute i + k), Tier fit (95)
// im Nachtschlaf. Ein Zwilling ohne Licht rechnet daneben: Werte muessen gleich bleiben.
void testNightLight() {
    check(SimConfig{}.sim.profile.aktiv.verhalten.nacht_licht == 100 && SimConfig{}.sim.profile.normal.verhalten.nacht_licht == 100 &&
              SimConfig{}.sim.profile.faul.verhalten.nacht_licht == 100,
          "Standard: Kontroll-Blick 100 %");
    std::string table;
    for (int wl : {0, 1, 2}) {
        table += " aufwachen_licht " + std::to_string(wl) + ":";
        for (int k = 1; k <= 4; k++) {
            const SimConfig c = cfgWith({{"schlaf.aufwachen_licht", wl}});
            Lab A(c, 1140), B(c, 1140);
            toNightSleep(A);
            toNightSleep(B);
            A.p.fit = B.p.fit = 95;
            check(A.p.mode() == game::kNightSleep && A.p.canLightOn(), "Nachtschlaf, Licht aus");
            A.p.lightOn();
            for (int t = 0; t < k; t++) {
                A.step(false);
                B.step(false);
            }
            const bool woke = A.p.mode() != game::kNightSleep;
            check(A.p.canLightOff(), "Licht aus moeglich");
            A.p.lightOff();
            check(woke == (k > wl), "aufwachen_licht " + std::to_string(wl) + ", " + std::to_string(k) + " min Licht: " + (woke ? "wach" : "schlaeft"));
            table += " " + std::to_string(k) + (woke ? "=wach" : "=schlaeft");
            if (woke) continue;
            bool same = true;
            for (int t = 0; t < 60; t++) {
                A.step(false);
                B.step(false);
                same = same && A.p.hp == B.p.hp && A.p.satt == B.p.satt && A.p.fit == B.p.fit && A.p.spass == B.p.spass &&
                       A.p.hyg == B.p.hyg && A.p.mode() == B.p.mode() && A.p.lampOn() == B.p.lampOn() && A.p.info().prot;
            }
            check(same, "aufwachen_licht " + std::to_string(wl) + ", " + std::to_string(k) + " min Licht: Werte wie ohne Licht (60 min danach)");
        }
    }
    note("Spiellogik, Fitness 95:" + table);

    // Kind: aktives Profil mit Kontroll-Blick 100 %, Zufallskrankheit haeufig und lange krank
    // (gesund erst ab 90 HP): Medizin in der Nacht
    for (int wl : {2, 1, 0}) {
        SimConfig c = oldCfg();
        sim::setNum(c, "profile.aktiv.verhalten.nacht_licht", 100);
        sim::setNum(c, "schlaf.aufwachen_licht", wl);
        sim::setNum(c, "hp.krankheit_chance", 50);
        sim::setNum(c, "hp.gesund_ab", 90);
        game::Rules R;
        game::compile(c.bal, R);
        sim::KidRules K;
        sim::compileKid(c, R, 0, K);
        int checks = 0, med = 0, offLate = 0, maxPure = 0, maxMed = 0, wokePure = 0, wokeMed = 0, fitMismatch = 0, afterSchon = 0;
        for (int r = 0; r < 8; r++) {
            sim::Trace tr;
            sim::Agg A;
            sim::runLife(R, K, seed(r), A, &tr);
            std::map<int, int> codesAt;  // Minute -> Bitmaske der Aktions-Codes
            for (size_t q = 0; q + 1 < tr.acts.size(); q += 2) codesAt[tr.acts[q]] |= 1 << tr.acts[q + 1];
            for (const auto& e : codesAt) {
                const int t = e.first;
                if (!(e.second & (1 << 5)) || t == 0 || t + 1 >= tr.len) continue;
                const uint8_t sNow = tr.state[static_cast<size_t>(t)], sBefore = tr.state[static_cast<size_t>(t - 1)];
                if (!(sNow & 8) || (sBefore & 8)) continue;  // kein Einschalten
                checks++;
                const int mod = (static_cast<int>(tr.startMin) + t) % 1440;
                const bool withMed = e.second & (1 << 4);
                // Licht an weckt nicht sofort: am Ende der Minute schlaeft das Tier noch; nur die Medizin (sie weckt jedes
                // schlafende Tier, Nachtschlaf wie Nickerchen) weckt es
                check(R.schon.has(mod), "Kontroll-Blick nur in der Schonzeit");
                check((sNow & 7) == (withMed ? game::kAwake : game::kNightSleep),
                      withMed ? "Kontroll-Blick mit Medizin: Tier wach" : "Kontroll-Blick ohne Medizin: Tier schlaeft weiter");
                med += withMed ? 1 : 0;
                int t2 = t + 1;
                while (t2 < tr.len && (tr.state[static_cast<size_t>(t2)] & 8)) t2++;
                if (t2 >= tr.len) continue;  // Lebensende
                // Licht aus geht bis Taghell: auch ein Blick kurz vor dem Ende der Schonzeit laesst kein Licht brennen
                if (t2 - t > 5) {
                    check(false, "Licht nach dem Kontroll-Blick nicht aus (Minute " + std::to_string(t) + ")");
                    continue;
                }
                if (!R.schon.has((static_cast<int>(tr.startMin) + t2) % 1440)) afterSchon++;
                const int dur = t2 - t;
                const auto off = codesAt.find(t2);
                check(off != codesAt.end() && (off->second & (1 << 5)), "Licht aus als Aktion am Ende des Blicks");
                if (withMed) maxMed = std::max(maxMed, dur);
                else maxPure = std::max(maxPure, dur);
                if (withMed ? dur != 3 : dur != 1) offLate++;
                bool woke = false;
                for (int u = t + 1; u <= t2; u++) woke = woke || (tr.state[static_cast<size_t>(u)] & 7) != game::kNightSleep;
                if (woke) {
                    if (withMed) wokeMed++;
                    else wokePure++;
                }
                // reiner Blick, aufwachen_licht 0: wach genau dann, wenn die Fitness in der Minute
                // danach ueber "Aufwachen ueber Fitness" liegt (Trace als float: knappe Faelle offen)
                const double f1 = tr.fit[static_cast<size_t>(t + 1)];
                if (!withMed && wl == 0 && std::fabs(f1 - R.wakeFit) > 1e-3 && woke != (f1 > R.wakeFit)) fitMismatch++;
            }
        }
        const std::string what = "Kind, aufwachen_licht " + std::to_string(wl) + ": ";
        note(what + std::to_string(checks) + " Kontroll-Blicke (" + std::to_string(med) + " mit Medizin), Licht brennt hoechstens " +
             std::to_string(maxPure) + " min (rein) bzw. " + std::to_string(maxMed) + " min (mit Medizin); geweckt " + std::to_string(wokePure) +
             " rein, " + std::to_string(wokeMed) + " mit Medizin; " + std::to_string(afterSchon) +
             " nach dem Ende der Schonzeit ausgeschaltet");
        check(checks >= 50 && med >= 1, what + "zu wenige Kontroll-Blicke bzw. keiner mit Medizin");
        check(afterSchon > 0, what + "kein Kontroll-Blick ueber das Ende der Schonzeit (Test ohne Aussagekraft)");
        check(offLate == 0, what + "Licht brennt nicht 1 min (rein) bzw. 3 min (mit Medizin)");
        if (wl >= 1) check(wokePure == 0, what + "reiner Kontroll-Blick weckt");
        if (wl == 0) check(wokePure > 0 && fitMismatch == 0, what + "fittes Tier wacht nicht auf bzw. unfittes wacht auf");
    }
}

/* ------------------------------------------------------------------ Licht aus bis Taghell */

// Licht aus geht von "Licht aus moeglich ab" (18:00) bis "Taghell ab" (8:00), nicht nur bis zum Ende
// der Schonzeit (7:00). Einschlafen bleibt an die Schonzeit gebunden.
void testLightWindow() {
    SimConfig c;
    sim::setNum(c, "hp.krankheit_chance", 0);
    const int32_t lAb = static_cast<int32_t>(c.bal.schlaf.licht_aus_ab), tag = static_cast<int32_t>(c.bal.schlaf.taghell_ab);
    const int32_t sBis = static_cast<int32_t>(c.bal.schlaf.schonzeit_bis);
    check(lAb == 1080 && tag == 480 && sBis == 420, "Standard: Licht aus ab 18:00, Taghell 8:00, Schonzeit bis 7:00");
    {
        // ein Tag mit brennendem Licht: das Tier hat kein Zeitfenster, Licht aus geht in jeder Minute
        Lab L(c);
        int wrong = 0, ok = 0;
        bool at800 = false, at801 = false, at1200 = false;
        for (int k = 0; k < 1440; k++) {
            L.set(100, 100, 100, 100, 100);
            L.step();
            const int32_t mod = L.p.info().mod;
            if (!L.p.lampOn() || !L.p.canLightOff()) wrong++;
            else ok++;
            if (mod == 480) at800 = L.p.canLightOff();
            if (mod == 481) at801 = L.p.canLightOff();
            if (mod == 720) at1200 = L.p.canLightOff();
        }
        check(wrong == 0 && ok == 1440, "Licht aus moeglich in jeder Minute: " + std::to_string(wrong) + " Minuten nicht");
        check(at800 && at801 && at1200, "Licht aus um 8:00, 8:01 und 12:00 moeglich");
        L.p.lightOff();
        check(!L.p.lampOn() && !L.p.canLightOff() && L.p.canLightOn(), "Lampe aus: kein zweites Licht aus");
    }
    {
        // das Zeitfenster gehoert dem simulierten Kind: [18:00, 8:00) in KidRules::lightWin
        game::Rules R;
        game::compile(c.bal, R);
        sim::KidRules K;
        sim::compileKid(c, R, kNormal, K);
        int wrong = 0;
        for (int32_t m = 0; m < 1440; m++) {
            if (K.lightWin.has(m) != (m >= lAb || m < tag)) wrong++;
        }
        check(wrong == 0, "Fenster des Kindes: Licht aus nur in [18:00, 8:00): " + std::to_string(wrong) + " Minuten falsch");
        check(K.lightWin.has(419) && K.lightWin.has(420) && K.lightWin.has(450) && !K.lightWin.has(480) && !K.lightWin.has(481),
              "Fenster des Kindes: 6:59, 7:00, 7:30 ja; 8:00, 8:01 nein");
    }
    {
        // Licht aus um 7:30 (nach der Schonzeit): kein Einschlafen; um 8:00 ist es wieder hell
        Lab L(c);
        while (L.p.info().mod != 450) {
            L.set(100, 100, 100, 100, 100);
            L.step();
        }
        check(L.p.mode() == game::kAwake && L.p.canLightOff(), "7:30: wach, Licht aus moeglich");
        L.p.lightOff();
        bool slept = false, darkUntil759 = true;
        while (L.p.info().mod != 480) {
            L.set(100, 100, 100, 100, 100);
            L.step();
            slept = slept || L.p.mode() == game::kNightSleep;
            if (L.p.info().mod < 480 && L.p.lampOn()) darkUntil759 = false;
        }
        check(!slept, "Licht aus um 7:30: Tier schlaeft nicht ein");
        check(darkUntil759 && L.p.lampOn(), "Licht bleibt aus bis 7:59, ab 8:00 taghell");
        // Gegenprobe in der Schonzeit: Licht aus um 6:30 laesst das Tier einschlafen
        while (L.p.info().mod != 390) {
            L.set(100, 100, 100, 100, 100);
            L.step();
        }
        L.p.lightOff();
        for (int k = 0; k < 10; k++) L.step(false);
        check(L.p.mode() == game::kNightSleep, "Licht aus um 6:30 (Schonzeit): Nachtschlaf");
    }
    {
        // Kontroll-Blick um 6:59: Licht an, eine Minute spaeter (7:00, nach der Schonzeit) wieder aus
        Lab L(c, 1140);
        toNightSleep(L);
        while (L.p.info().mod != 419) L.step(false);
        check(L.p.mode() == game::kNightSleep && L.p.canLightOn(), "6:59: Nachtschlaf, Licht aus");
        L.p.lightOn();
        L.step(false);
        check(L.p.info().mod == 420 && !L.p.info().schon && L.p.canLightOff(), "7:00: Licht aus moeglich (bis Taghell)");
        L.p.lightOff();
        bool dark = true, asleep = true;
        while (L.p.info().mod != 479) {
            L.step(false);
            dark = dark && !L.p.lampOn();
            asleep = asleep && L.p.mode() == game::kNightSleep;
        }
        check(dark && asleep, "nach dem Kontroll-Blick um 6:59: Licht aus bis Taghell, Tier schlaeft weiter");
    }
}

/* ------------------------------------------------------------------ ruhiges Spiel */

// Summe ueber Profile und Stufen eines Laufs (Stufe 0 des Jobs).
struct JobSums {
    double plays = 0, deaths = 0, runs = 0;
};
JobSums jobSums(const sim::JobResult& r) {
    JobSums s;
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        const sim::Agg& A = r.levels[0].profiles[pk].agg;
        for (int st = 0; st < 6; st++) s.plays += A.actStage[st][sim::kActPlay];
        s.deaths += A.deaths;
        s.runs += A.runs;
    }
    return s;
}

sim::JobResult runSmall(SimConfig c, int runs) {
    sim::setNum(c, "simulation.laeufe", runs);
    sim::JobOptions opt;
    opt.traces = false;
    return sim::runJob(c, opt);
}

void testQuietPlay() {
    check(SimConfig{}.bal.aktionen.spielen_ab_hp == 50 && SimConfig{}.bal.aktionen.spielen_krank_spass == 50 &&
              SimConfig{}.bal.aktionen.spielen_krank_fitness == 50,
          "Standard: Spielen ab 50 HP, ruhiges Spiel 50 %/50 %");
    {
        Lab L(SimConfig{});
        L.set(49, 100, 100, 20, 100);
        check(L.p.canPlay() && L.p.playIsQuiet(), "Standard: unter 50 HP ruhiges Spiel");
        L.p.hp = 50;
        check(L.p.canPlay() && !L.p.playIsQuiet(), "Standard: ab 50 HP normales Spiel");
    }
    {
        Lab L(cfgWith({}));
        L.set(79, 100, 100, 20, 100);
        check(!L.p.canPlay() && !L.p.playIsQuiet(), "alte Werte: unter 80 HP kein Spielen");
        L.p.hp = 80;
        check(L.p.canPlay() && !L.p.playIsQuiet(), "alte Werte: ab 80 HP normales Spiel");
    }
    {
        Lab L(cfgWith({{"aktionen.spielen_krank_spass", 50}, {"aktionen.spielen_krank_fitness", 40}}));
        const game::Rules& R = L.R;
        check(R.quietSpass == 0.5 && R.quietFit == 0.4, "Regeln: Spass 50 %, Fitness 40 %");
        L.set(30, 100, 100, 20, 100);
        check(L.p.canPlay() && L.p.playIsQuiet(), "HP 30: ruhiges Spiel moeglich");
        L.p.play(0.5);
        const double qSp = 20 + (R.playSpass + R.playBonus * 0.5) * 0.5, qFit = 100 - R.playCost * 0.4;
        check(L.p.spass == qSp && L.p.fit == qFit && L.p.hp == 30,
              "ruhige Runde: Spass " + num(L.p.spass) + " statt " + num(qSp) + ", Fitness " + num(L.p.fit) + " statt " + num(qFit));
        // ab der HP-Grenze: normale Runde
        L.set(80, 100, 100, 20, 100);
        check(L.p.canPlay() && !L.p.playIsQuiet(), "HP 80: normales Spiel");
        L.p.play(0.5);
        check(L.p.spass == 20 + R.playSpass + R.playBonus * 0.5 && L.p.fit == 100 - R.playCost, "normale Runde: volle Wirkung");
        // Fitness bzw. Satt zu niedrig: auch ruhig kein Spielen
        L.set(30, 100, 35, 20, 100);
        check(!L.p.canPlay(), "HP 30, Fitness 35: kein Spielen");
        L.set(30, 25, 100, 20, 100);
        check(!L.p.canPlay(), "HP 30, Satt 25: kein Spielen");
    }
    // 100 %/100 % mit HP-Grenze 100 rechnet bitgleich wie HP-Grenze 0 (jede Runde ist "ruhig" mit voller Wirkung)
    {
        SimConfig a = oldCfg(), b = oldCfg();
        sim::setNum(a, "aktionen.spielen_ab_hp", 100);
        sim::setNum(a, "aktionen.spielen_krank_spass", 100);
        sim::setNum(a, "aktionen.spielen_krank_fitness", 100);
        sim::setNum(b, "aktionen.spielen_ab_hp", 0);
        const sim::JobResult ra = runSmall(a, 20), rb = runSmall(b, 20);
        check(sim::summaryHash(ra.levels[0]) == sim::summaryHash(rb.levels[0]), "Grenze 100 + ruhig 100 %/100 % = Grenze 0 (Hash)");
    }
    // Kind: spielt unter der HP-Grenze ganz normal weiter, sobald das ruhige Spiel an ist
    {
        SimConfig off = oldCfg(), on = oldCfg();
        sim::setNum(on, "aktionen.spielen_krank_spass", 50);
        const JobSums so = jobSums(runSmall(off, 20)), sn = jobSums(runSmall(on, 20));
        note("Kind, 20 Laeufe je Profil: Spielrunden aus/ruhig 50 % " + num(so.plays) + "/" + num(sn.plays) + ", Tode " + num(so.deaths) +
             "/" + num(sn.deaths));
        check(sn.plays > so.plays, "Kind spielt mit ruhigem Spiel nicht oefter");
    }
}

/* ------------------------------------------------------------------ Erholung trotz mittlerer Zone */

void testMidHeal() {
    check(SimConfig{}.bal.hp.mittel_erholung == 1, "Standard: Erholung laeuft weiter");
    for (int mh : {1, 0}) {
        Lab L(cfgWith({{"hp.mittel_unter", 50}, {"hp.mittel_faktor", 25}, {"hp.mittel_erholung", mh}}));
        const game::Rules& R = L.R;
        const std::string m = "Erholung " + std::string(mh ? "laeuft weiter" : "blockiert") + ": ";
        check(R.midHeal == mh, m + "Regel");
        // nur mittlere Zone (Satt 30): Verlust, dazu Erholung (nur mit 1)
        L.set(80, 30, 100, 100, 100);
        L.step();
        const double want = mh ? 80 - R.loss[game::kCauseHunger] * R.midF + R.heal : 80 - R.loss[game::kCauseHunger] * R.midF;
        check(L.p.hp == want && L.p.deficit(game::kCauseHunger) && !L.p.deficitStrong(game::kCauseHunger),
              m + "mittlere Zone: HP " + num(L.p.hp) + " statt " + num(want));
        // zwei Maengel der mittleren Zone: beide Verluste, einmal Erholung
        L.set(80, 30, 100, 30, 100);
        L.step();
        double w2 = 80 - R.loss[game::kCauseHunger] * R.midF;
        w2 -= R.loss[game::kCauseBored] * R.midF;
        if (mh) w2 += R.heal;
        check(L.p.hp == w2, m + "zwei mittlere: HP " + num(L.p.hp) + " statt " + num(w2));
        // starke Zone bzw. Muedigkeit dazu: blockiert immer
        L.set(80, 30, 100, 5, 100);
        L.step();
        double w3 = 80 - R.loss[game::kCauseHunger] * R.midF;
        w3 -= R.loss[game::kCauseBored];
        check(L.p.hp == w3, m + "mittel + stark: keine Erholung (HP " + num(L.p.hp) + " statt " + num(w3) + ")");
        L.set(80, 30, 5, 100, 100);
        L.step();
        double w4 = 80 - R.loss[game::kCauseHunger] * R.midF;
        w4 -= R.loss[game::kCauseTired];
        check(L.p.hp == w4, m + "mittel + Muedigkeit: keine Erholung (HP " + num(L.p.hp) + " statt " + num(w4) + ")");
    }
    {
        // Heil-Buff "nur Stillstand" mit Erholung bei mittlerer Zone: mittlere Zone zaehlt nicht als Mangel
        Lab L(cfgWith({{"hp.mittel_unter", 50}, {"hp.mittel_erholung", 1}, {"hp.medizin_modus", 1}}));
        const game::Rules& R = L.R;
        L.set(40, 100, 100, 100, 100);
        L.step();
        L.p.giveMedicine();
        L.set(40, 30, 100, 100, 100);
        L.step();
        const double want = 40 - R.loss[game::kCauseHunger] * R.midF + R.heal + R.medHp;
        check(L.p.hp == want && L.p.hp > 40, "Heil-Buff 1, nur mittlere Zone: voller Buff (HP " + num(L.p.hp) + " statt " + num(want) + ")");
        // starke Zone dazu: wieder hoechstens Stillstand der nicht starken Verluste, HP sinkt
        L.set(40, 30, 100, 5, 100);
        L.step();
        const double both = 40 - R.loss[game::kCauseBored];
        check(std::fabs(L.p.hp - both) < 1e-9 && L.p.hp < 40, "Heil-Buff 1, mittel + stark: HP " + num(L.p.hp) + " statt " + num(both));
    }
    {
        // Ursachen-Zaehler: eine Phase nur mit mittlerer Zone leert ihn nicht. Erst 100 min starke
        // Langeweile (Langeweile fuehrt), dann Satt und Spass in der mittleren Zone (gleicher Verlust
        // je Minute, Erholung laeuft) bis zum Tod: Ursache bleibt Langeweile.
        Lab L(cfgWith({{"hp.mittel_unter", 50},
                       {"hp.mittel_faktor", 100},
                       {"hp.mittel_erholung", 1},
                       {"hp.verlust_hunger", 30},
                       {"hp.verlust_langeweile", 30}}));
        L.set(100, 100, 100, 5, 100);
        for (int k = 0; k < 100; k++) {
            L.p.spass = 5;
            L.p.satt = L.p.fit = L.p.hyg = 100;
            L.step();
        }
        const double hpMid = L.p.hp;
        int minutes = 0;
        while (L.p.alive() && minutes < 500) {
            L.p.satt = L.p.spass = 30;
            L.p.fit = L.p.hyg = 100;
            const game::MinuteInfo& in = L.step();
            minutes++;
            if (in.died) break;
        }
        check(L.p.dead() && L.p.cause() == game::kCauseBored,
              "Tod nach mittlerer Phase: Ursache " + std::to_string(L.p.cause()) + " nach " + std::to_string(minutes) + " min");
        note("HP " + num(hpMid) + " nach 100 min starker Langeweile, dann mittlere Zone (Satt + Spass): Tod nach " + std::to_string(minutes) +
             " min, Ursache Langeweile");
    }
    // Sackgasse aus der Balancing-Analyse (Spielen ab 60 HP, Heil-Buff nur Stillstand, mittlere Zone 50):
    // Tode ohne und mit beiden Reglern (nur Kennzahl, keine Pruefung der Richtung)
    {
        SimConfig base = oldCfg();
        for (const auto& e : std::vector<std::pair<const char*, double>>{
                 {"aktionen.spielen_ab_hp", 60}, {"hp.medizin_modus", 1}, {"hp.mittel_unter", 50}}) {
            sim::setNum(base, e.first, e.second);
        }
        SimConfig both = base;
        sim::setNum(both, "aktionen.spielen_krank_spass", 50);
        sim::setNum(both, "hp.mittel_erholung", 1);
        const JobSums s0 = jobSums(runSmall(base, 20)), s1 = jobSums(runSmall(both, 20));
        check(s0.runs == s1.runs && s0.runs > 0, "Laeufe");
        note("Sackgasse (Spielen ab 60, Heil-Buff 1, mittlere Zone 50), 20 Laeufe je Profil: Tode ohne/mit Reglern " + num(s0.deaths) + "/" +
             num(s1.deaths) + ", Spielrunden " + num(s0.plays) + "/" + num(s1.plays));
    }
}

/* ------------------------------------------------------------------ Runde J */

// Standardwerte der Regler aus Runde J und ihre Werte vor dem Balancing (setPreBalancing).
void testRoundJDefaults() {
    const SimConfig d;
    check(d.bal.betreuung.spass_min == 0 && d.bal.betreuung.max_dauer == 10, "Standard: Betreuung Spass-Untergrenze 0, hoechstens 10 h");
    check(d.bal.hp.langeweile_muede_pause == 1 && d.bal.hp.medizin_ablehnen == 0 && d.bal.schlaf.unruhig_nickerchen == 1 &&
              d.bal.schlaf.wieder_einschlafen_aus == 15 && d.bal.schlaf.wieder_einschlafen_an == 60 && d.bal.schlaf.wecken_kosten == 5 &&
              d.bal.schlaf.wecken_spass == 3,
          "Standard: Langeweile ruht, keine Medizin-Ablehnung, unruhige Nacht im Nickerchen, wieder einschlafen 15/60 min, Wecken kostet "
          "5 Fitness und 3 Spass");
    game::Rules Rd, R0;
    game::compile(d.bal, Rd);
    game::compile(oldCfg().bal, R0);
    check(Rd.lwPause == 1 && Rd.medRefuse == 0 && Rd.lnNap == 1 && Rd.weckSpass == 3 && Rd.reSleepOff == 15 && Rd.reSleepOn == 60 &&
              Rd.betrMax == 600 && Rd.bSpass == 0,
          "Regeln mit Standardwerten");
    check(R0.lwPause == 0 && R0.medRefuse == 0 && R0.lnNap == 0 && R0.weckSpass == 0 && R0.reSleepOff == 0 && R0.reSleepOn == 0 &&
              R0.betrMax == 480,
          "Regeln vor dem Balancing (alte Regeln, Hoechstdauer 8 h)");
}

// J1: Betreuung kostet Spass. Modus "sinkt langsam": Boden min(Spass bei der Abgabe, Untergrenze),
// mit Untergrenze 0 sinkt Spass bis 0.
void testDaycareFun() {
    for (double smin : {0.0, 20.0}) {
        Lab L(cfgWith({{"betreuung.modus", 1}, {"betreuung.spass_min", smin}, {"betreuung.max_dauer", 10}}));
        // Ausgangswerte: HP 80, Satt 100, Fitness 100, Spass 10, Hygiene 100; 400 min Betreuung
        // (Spass sinkt beim Baby mit 50 % von 1/6 x 50 % je Minute: 10 Punkte in 240 min)
        L.set(80, 100, 100, 10, 100);
        L.p.daycareStart();
        double minSp = 10;
        bool inDay = true;
        for (int k = 0; k < 400; k++) {
            L.step(false);
            minSp = std::min(minSp, L.p.spass);
            inDay = inDay && L.p.mode() == game::kDaycare;
        }
        const std::string what = "Untergrenze Spass " + num(smin) + ": ";
        check(inDay, what + "400 min in Betreuung");
        if (smin == 0) check(L.p.spass == 0 && minSp == 0, what + "Spass " + num(L.p.spass) + " statt 0");
        else check(L.p.spass == 10 && minSp == 10, what + "Spass " + num(L.p.spass) + " statt 10 (Boden min(10, 20))");
    }
}

// J5: Hoechstdauer der Betreuung (Standard 10 h): Spiellogik und Kind mit Ganztag 7:30-16:00.
void testDaycareMax() {
    for (double h : {10.0, 8.0}) {
        Lab L(cfgWith({{"betreuung.max_dauer", h}}));
        L.p.daycareStart();
        const int32_t m0 = L.p.minute();
        int32_t back = -1;
        for (int k = 0; k < 800 && back < 0; k++) {
            L.set(80, 100, 100, 100, 100);
            L.step(false);
            if (L.p.mode() != game::kDaycare) back = L.p.minute() - m0;
        }
        check(back == static_cast<int32_t>(h * 60), "Hoechstdauer " + num(h) + " h: zurueck nach " + std::to_string(back) + " min");
    }
    // Kind (normal): Schulende 16:00 (Ganztag, 8,5 h ab der Abgabe um 7:30). Mit 10 h holt das Kind
    // das Tier ab, mit 8 h ist es schon um 15:30 von selbst zurueck.
    for (double h : {10.0, 8.0}) {
        SimConfig c;
        sim::setNum(c, "tagesabschnitte.mittag_ab", 960);
        sim::setNum(c, "tagesabschnitte.nachmittag_ab", 1000);
        sim::setNum(c, "tagesabschnitte.abend_ab", 1050);
        sim::setNum(c, "betreuung.max_dauer", h);
        game::Rules R;
        game::compile(c.bal, R);
        sim::KidRules K;
        sim::compileKid(c, R, kNormal, K);
        int stays = 0, autoBack = 0, picked = 0, pickedEarly = 0;
        for (int r = 0; r < 6; r++) {
            sim::Trace tr;
            sim::Agg A;
            sim::runLife(R, K, seed(r), A, &tr);
            for (int t = 0; t < tr.len; t++) {
                if ((tr.state[static_cast<size_t>(t)] & 7) != game::kDaycare) continue;
                const int t0 = t;
                while (t < tr.len && (tr.state[static_cast<size_t>(t)] & 7) == game::kDaycare) t++;
                if (t >= tr.len) break;  // Lebensende in der Betreuung
                stays++;
                if (t - t0 == R.betrMax) {
                    autoBack++;
                } else {
                    picked++;
                    if (t - t0 < 510) pickedEarly++;
                }
            }
        }
        const std::string what = "Kind, Schulende 16:00, Hoechstdauer " + num(h) + " h: ";
        note(what + std::to_string(stays) + " Betreuungen, " + std::to_string(picked) + " abgeholt, " + std::to_string(autoBack) +
             " von selbst zurueck");
        check(stays >= 10, what + "zu wenige Betreuungen");
        check(pickedEarly == 0, what + "vor 16:00 abgeholt");
        if (h == 10) check(picked * 10 >= stays * 7, what + "meist von selbst zurueck statt abgeholt");
        else check(autoBack == stays, what + "abgeholt, obwohl das Tier um 15:30 zurueck ist");
    }
}

// J2: Langeweile ruht bei Muedigkeit (Fitness unter "Nickerchen unter Fitness" 40) und im Nickerchen.
void testBoredTired() {
    for (int pause : {1, 0}) {
        const std::string m = std::string(pause ? "ruht" : "zaehlt") + ": ";
        {
            Lab L(cfgWith({{"hp.langeweile_muede_pause", pause}}));
            const game::Rules& R = L.R;
            const double lost = 80 - R.loss[game::kCauseBored];
            // wach, nicht muede: Ausgangswerte HP 80, Satt 100, Fitness 60, Spass 5 (starke Zone), Hygiene 100
            L.set(80, 100, 60, 5, 100);
            L.step(false);
            check(L.p.mode() == game::kAwake && L.p.hp == lost, m + "Fitness 60: Langeweile kostet (HP " + num(L.p.hp) + ")");
            // wach, muede (Fitness 30 unter 40)
            L.set(80, 100, 30, 5, 100);
            L.step(false);
            const double want = pause ? 80 + R.heal : lost;
            check(L.p.hp == want, m + "Fitness 30: HP " + num(L.p.hp) + " statt " + num(want));
            check(L.p.deficit(game::kCauseBored) && L.p.deficitStrong(game::kCauseBored), m + "Langeweile bleibt als Mangel sichtbar");
            // Nickerchen mit Fitness 45 (ueber der Grenze 40, unter "Nickerchen endet ab" 70)
            for (int k = 0; k < 20 && L.p.mode() != game::kNap; k++) {
                L.set(80, 100, 30, 100, 100);
                L.step(false);
            }
            check(L.p.mode() == game::kNap, m + "Nickerchen beginnt");
            L.set(80, 100, 45, 5, 100);
            L.step(false);
            check(L.p.mode() == game::kNap && L.p.hp == want, m + "Nickerchen, Fitness 45: HP " + num(L.p.hp) + " statt " + num(want));
        }
        {
            // mittlere Zone (Spass 30, Grenze 50), muede: ruht ebenfalls (Erholung blockiert ohne Pause)
            Lab L(cfgWith({{"hp.langeweile_muede_pause", pause}, {"hp.mittel_unter", 50}}));
            L.set(80, 100, 30, 30, 100);
            L.step(false);
            const double want = pause ? 80 + L.R.heal : 80 - L.R.loss[game::kCauseBored] * L.R.midF;
            check(L.p.hp == want && L.p.deficit(game::kCauseBored) && !L.p.deficitStrong(game::kCauseBored),
                  m + "mittlere Zone, muede: HP " + num(L.p.hp) + " statt " + num(want));
        }
        {
            // Heil-Buff "nur Stillstand": ruhende Langeweile zaehlt nicht als Mangel (voller Buff)
            Lab L(cfgWith({{"hp.langeweile_muede_pause", pause}, {"hp.medizin_modus", 1}}));
            L.set(40, 100, 100, 100, 100);
            L.step(false);
            check(L.p.sick() && L.p.canMedicine(), m + "krank");
            L.p.giveMedicine();
            L.set(40, 100, 30, 5, 100);
            L.step(false);
            const double want = pause ? 40 + L.R.heal + L.R.medHp : 40 - L.R.loss[game::kCauseBored];
            check(std::fabs(L.p.hp - want) < 1e-9, m + "Heil-Buff 1, muede und gelangweilt: HP " + num(L.p.hp) + " statt " + num(want));
        }
        {
            // Todesursache: Satt 5 (5 HP/h) und Spass 5 (30 HP/h), muede, Start HP 20 - Langeweile zaehlt
            // beim Ruhen nicht zur Ursache
            Lab L(cfgWith({{"hp.langeweile_muede_pause", pause}, {"hp.verlust_hunger", 5}, {"hp.verlust_langeweile", 30}}));
            L.set(20, 5, 30, 5, 100);
            int minutes = 0;
            while (L.p.alive() && minutes < 1000) {
                L.p.satt = 5;
                L.p.spass = 5;
                L.p.fit = 30;
                L.p.hyg = 100;
                minutes++;
                if (L.step(false).died) break;
            }
            const int want = pause ? game::kCauseHunger : game::kCauseBored;
            check(L.p.dead() && L.p.cause() == want, m + "Todesursache " + std::to_string(L.p.cause()) + " statt " + std::to_string(want) +
                                                         " (nach " + std::to_string(minutes) + " min)");
        }
    }
}

// J4: Medizin-Ablehnung bei starkem Mangel, gerechnet aus den aktuellen Werten (zwischen zwei Minuten).
// Schwellen vor dem Balancing: Verhungern unter 10, Langeweile unter 10, Dreckig unter 20.
void testMedicineRefuse() {
    for (int rule : {1, 0}) {
        const std::string m = std::string(rule ? "lehnt ab" : "nimmt sie") + ": ";
        Lab L(cfgWith({{"hp.medizin_ablehnen", rule}, {"hp.langeweile_muede_pause", 1}}));
        // krank: Ausgangswerte HP 40, Satt/Fitness/Spass/Hygiene 100
        L.set(40, 100, 100, 100, 100);
        L.step(false);
        check(L.p.sick() && L.p.canMedicine() && L.p.medicineBlockedBy() == game::kCauseNone, m + "krank ohne Mangel: Medizin moeglich");
        struct Case {
            const char* what;
            double satt, fit, spass, hyg;
            int cause;
        };
        const Case cs[] = {{"Satt 5", 5, 100, 100, 100, game::kCauseHunger},
                           {"Hygiene 5", 100, 100, 100, 5, game::kCauseDirt},
                           {"Spass 5", 100, 100, 5, 100, game::kCauseBored},
                           {"Spass 5, muede (Fitness 30, Langeweile ruht)", 100, 30, 5, 100, game::kCauseNone},
                           {"Satt 5 und Hygiene 5 (Reihenfolge Baden vor Fuettern)", 5, 100, 100, 5, game::kCauseDirt},
                           {"Satt 15, Spass 15, Hygiene 25 (ueber den Schwellen)", 15, 100, 15, 25, game::kCauseNone}};
        for (const Case& k : cs) {
            L.p.satt = k.satt;
            L.p.fit = k.fit;
            L.p.spass = k.spass;
            L.p.hyg = k.hyg;
            const int want = rule ? k.cause : game::kCauseNone;
            check(L.p.medicineBlockedBy() == want && L.p.canMedicine() == (want < 0),
                  m + k.what + ": Grund " + std::to_string(L.p.medicineBlockedBy()) + " statt " + std::to_string(want));
        }
        // zwischen zwei Minuten: Fuettern hebt die Ablehnung sofort auf (Baby-Portion 20)
        L.set(40, 5, 100, 100, 100);
        check(L.p.canMedicine() == !rule, m + "Satt 5");
        L.p.feed();
        check(L.p.satt >= 10 && L.p.canMedicine() && L.p.medicineBlockedBy() == game::kCauseNone, m + "nach dem Fuettern: Medizin moeglich");
        // Heil-Buff laeuft: kein Grund, keine Medizin; nicht krank: kein Grund
        L.p.giveMedicine();
        L.p.satt = 5;
        check(L.p.medicineBlockedBy() == game::kCauseNone && !L.p.canMedicine(), m + "Heil-Buff laeuft: kein Grund");
        Lab G(cfgWith({{"hp.medizin_ablehnen", rule}}));
        G.set(80, 5, 100, 100, 100);
        check(!G.p.sick() && G.p.medicineBlockedBy() == game::kCauseNone && !G.p.canMedicine(), m + "gesund: kein Grund");
    }
    {
        // ohne Ruhen der Langeweile sperrt sie auch beim muede Tier
        Lab L(cfgWith({{"hp.medizin_ablehnen", 1}, {"hp.langeweile_muede_pause", 0}}));
        L.set(40, 100, 100, 100, 100);
        L.step(false);
        L.set(40, 100, 30, 5, 100);
        check(L.p.medicineBlockedBy() == game::kCauseBored && !L.p.canMedicine(), "Langeweile zaehlt: muede und gelangweilt sperrt");
    }
    // Kind (normal, uebersieht jede Pflege, Zufallskrankheit haeufig): nur die abgelehnte Medizin
    // bringt es zum Pflegen (Baden, Fuettern, Spielen), und zwar nur fuer ein krankes Tier
    for (int rule : {1, 0}) {
        SimConfig c = oldCfg();
        sim::setNum(c, "hp.medizin_ablehnen", rule);
        sim::setNum(c, "profile.normal.verhalten.vergessen", 100);
        sim::setNum(c, "hp.krankheit_chance", 40);
        // ruhiges Spiel (Standard): sonst kann das kranke Tier (unter 80 HP) nicht spielen, und
        // die Langeweile sperrt die Medizin dauerhaft
        sim::setNum(c, "aktionen.spielen_krank_spass", 50);
        game::Rules R;
        game::compile(c.bal, R);
        sim::KidRules K;
        sim::compileKid(c, R, kNormal, K);
        int care = 0, careHealthy = 0, med = 0, medAfterCare = 0;
        for (int r = 0; r < 8; r++) {
            sim::Trace tr;
            sim::Agg A;
            sim::runLife(R, K, seed(r), A, &tr);
            std::map<int, int> codesAt;
            for (size_t q = 0; q + 1 < tr.acts.size(); q += 2) codesAt[tr.acts[q]] |= 1 << tr.acts[q + 1];
            for (const auto& e : codesAt) {
                const bool cared = e.second & ((1 << 0) | (1 << 1) | (1 << 2));
                if (e.second & (1 << 4)) med++;
                if (!cared) continue;
                care++;
                if (!(tr.state[static_cast<size_t>(e.first)] & 16)) careHealthy++;
                if (e.second & (1 << 4)) medAfterCare++;
            }
        }
        const std::string what = std::string("Kind, ") + (rule ? "lehnt ab" : "nimmt sie") + ": ";
        note(what + std::to_string(care) + " Blicke mit Pflege (" + std::to_string(medAfterCare) + " danach mit Medizin), " +
             std::to_string(med) + " mal Medizin");
        check(careHealthy == 0, what + "Pflege fuer ein gesundes Tier trotz 100 % Vergessen");
        if (rule) check(care >= 20 && medAfterCare >= 10, what + "keine Pflege nach abgelehnter Medizin");
        else check(care == 0, what + "Pflege trotz 100 % Vergessen");
    }
}

// J6: unruhige Nacht auch im Nickerchen. Fenster ab 18:00 (schlaf.unruhig.ab), Nickerchen ab 17:xx
// bei Licht an, Fitness steigt wie im Nickerchen.
void testNapRestless() {
    for (int rule : {1, 0}) {
        const std::string m = std::string(rule ? "auch im Nickerchen" : "nur wach") + ": ";
        Lab L(cfgWith({{"schlaf.unruhig_nickerchen", rule}, {"schlaf.unruhig.ab", 1080}}), 1020);
        const game::Rules& R = L.R;
        while (L.p.mode() != game::kNap && L.p.info().mod < 1075) {
            L.set(80, 100, 20, 100, 100);
            L.step(false);
        }
        check(L.p.mode() == game::kNap && L.p.info().mod < 1080, m + "Nickerchen vor 18:00");
        while (L.p.info().mod != 1080) {
            L.set(80, 100, 20, 100, 100);
            L.step(false);
        }
        // im Fenster: Ausgangswerte HP 80, Satt 5 (Verhungern), Fitness 20, Spass 100, Hygiene 100
        int checked = 0;
        for (int k = 0; k < 30; k++) {
            L.set(80, 5, 20, 100, 100);
            L.step(false);
            if (L.p.info().mode0 != game::kNap) break;
            const double dS = R.rSatt * R.hungerF[L.p.stage()];
            const double sattW = rule ? 5 - dS * R.lnSatt : 5 - dS;
            const double hpW = rule ? 80 - R.loss[game::kCauseHunger] * R.lnHp : 80 - R.loss[game::kCauseHunger];
            const double fitW = 20 + R.gNap;
            if (L.p.restlessNight() != (rule == 1) || L.p.satt != sattW || L.p.hp != hpW || L.p.fit != fitW) {
                check(false, m + "Minute " + std::to_string(L.p.info().mod) + ": unruhig " + std::to_string(L.p.restlessNight()) + ", Satt " +
                                 num(L.p.satt) + "/" + num(sattW) + ", HP " + num(L.p.hp) + "/" + num(hpW) + ", Fitness " + num(L.p.fit) + "/" +
                                 num(fitW));
                break;
            }
            checked++;
        }
        check(checked == 30, m + "30 Nickerchen-Minuten im Fenster geprueft (" + std::to_string(checked) + ")");
        // HP-Boden der unruhigen Nacht (40): Mangel drueckt HP im Nickerchen nicht darunter
        L.set(40.01, 5, 20, 100, 100);
        L.step(false);
        if (rule) check(L.p.hp == 40, m + "HP-Boden 40: HP " + num(L.p.hp));
        else check(L.p.hp < 40, m + "ohne Boden: HP " + num(L.p.hp));
    }
}

// J7: Medizin weckt ein schlafendes Tier, im Nachtschlaf und im Nickerchen (kostet Fitness und Spass).
void testNightMedicine() {
    {
        Lab L(SimConfig{}, 1140);
        toNightSleep(L);
        L.set(40, 100, 60, 100, 100);  // krank (Ausgangswerte HP 40, Fitness 60)
        L.step(false);
        check(L.p.mode() == game::kNightSleep && L.p.sick() && L.p.canMedicine(), "krank im Nachtschlaf");
        L.p.fit = 60;
        L.p.spass = 80;
        const bool woke = L.p.giveMedicine();
        check(woke && L.p.mode() == game::kAwake, "Medizin im Nachtschlaf weckt");
        check(L.p.fit == 60 - L.R.weckFit && L.p.spass == 80 - L.R.weckSpass, "Fitness " + num(L.p.fit) + ", Spass " + num(L.p.spass) + " (Wecken kostet)");
    }
    {
        // Nickerchen: Medizin weckt ebenfalls
        Lab L(SimConfig{});
        for (int k = 0; k < 20 && L.p.mode() != game::kNap; k++) {
            L.set(40, 100, 30, 100, 100);
            L.step(false);
        }
        check(L.p.mode() == game::kNap && L.p.canMedicine(), "Nickerchen, krank");
        L.p.spass = 80;
        const double fit0 = L.p.fit;
        check(L.p.giveMedicine() && L.p.mode() == game::kAwake, "Medizin im Nickerchen weckt");
        check(L.p.fit == fit0 - L.R.weckFit && L.p.spass == 80 - L.R.weckSpass, "Nickerchen: Fitness " + num(L.p.fit) + ", Spass " + num(L.p.spass));
    }
    {
        // wach: Medizin kostet nichts (kein Wecken)
        Lab L(SimConfig{});
        L.set(40, 100, 100, 80, 100);
        L.step(false);
        check(L.p.mode() == game::kAwake && L.p.canMedicine(), "wach, krank");
        const double fit0 = L.p.fit, sp0 = L.p.spass;
        check(!L.p.giveMedicine() && L.p.fit == fit0 && L.p.spass == sp0, "Medizin bei wachem Tier: kein Wecken, keine Kosten");
    }
}

// J7: Wiedereinschlafen nach naechtlichem Wecken: bei Licht aus nach 15 min seit max(Licht aus,
// letzte Aktion), bei Licht an nach 60 min seit der letzten Aktion; dann weckt das Licht nicht,
// bis es aus- und wieder angeschaltet wird bzw. Taghell (8:00).
void testReSleep() {
    // Licht aus, geweckt um 23:00 (Licht seit 20:00 aus)
    for (double aus : {15.0, 0.0}) {
        Lab L(cfgWith({{"schlaf.wieder_einschlafen_aus", aus}}), 1140);
        toNightSleep(L);
        while (L.p.info().mod != 1380) L.step(false);
        check(L.p.wake() && L.p.mode() == game::kAwake, "geweckt um 23:00");
        const int32_t t = L.p.minute();
        int32_t asleep = -1;
        for (int k = 0; k < 40 && asleep < 0; k++) {
            L.step(false);
            if (L.p.mode() == game::kNightSleep) asleep = L.p.minute() - t;
        }
        // alte Regel (0): sofort in der naechsten Minute (Licht laenger als 4 min aus)
        const int32_t want = aus > 0 ? 15 : 1;
        check(asleep == want, "wieder einschlafen bei Licht aus (" + num(aus) + "): nach " + std::to_string(asleep) + " statt " +
                                  std::to_string(want) + " min");
    }
    {
        // Licht aus spaeter als die Aktion: 15 min ab dem Ausschalten
        Lab L(cfgWith({{"schlaf.wieder_einschlafen_aus", 15}}), 1140);
        toNightSleep(L);
        while (L.p.info().mod != 1380) L.step(false);
        L.p.lightOn();
        L.p.wake();
        for (int k = 0; k < 5; k++) L.step(false);
        L.p.lightOff();
        const int32_t off = L.p.minute();
        int32_t asleep = -1;
        for (int k = 0; k < 40 && asleep < 0; k++) {
            L.step(false);
            if (L.p.mode() == game::kNightSleep) asleep = L.p.minute() - off;
        }
        check(asleep == 15, "Licht 5 min nach der Aktion aus: schlaeft " + std::to_string(asleep) + " min nach dem Ausschalten");
    }
    {
        // Schonzeit endet vor dem Wiedereinschlafen (geweckt um 6:50): bleibt wach
        Lab L(cfgWith({{"schlaf.wieder_einschlafen_aus", 15}}), 1140);
        toNightSleep(L);
        while (L.p.info().mod != 410) L.step(false);
        L.p.wake();
        bool slept = false;
        for (int k = 0; k < 40; k++) {
            L.step(false);
            slept = slept || L.p.mode() == game::kNightSleep;
        }
        check(!slept, "geweckt um 6:50: nach dem Ende der Schonzeit kein Wiedereinschlafen");
    }
    // Licht an, geweckt um 5:00: schlaeft nach 60 min ein (0 = bleibt wach); Licht weckt es dann nicht
    for (double an : {60.0, 0.0}) {
        Lab L(cfgWith({{"schlaf.wieder_einschlafen_an", an}}), 1140);
        toNightSleep(L);
        while (L.p.info().mod != 300) L.step(false);
        L.p.fit = 50;  // unfit: Licht an weckt das Tier nicht vor der Aktion
        L.p.lightOn();
        check(L.p.wake(), "geweckt um 5:00 bei Licht an");
        const int32_t t = L.p.minute();
        int32_t asleep = -1;
        for (int k = 0; k < 90 && asleep < 0; k++) {
            L.step(false);
            if (L.p.mode() == game::kNightSleep) asleep = L.p.minute() - t;
        }
        if (an == 0) {
            check(asleep < 0, "Licht an, Regel aus: bleibt wach");
            continue;
        }
        check(asleep == 60, "Licht an: schlaeft nach " + std::to_string(asleep) + " statt 60 min");
        // fit, Licht brennt: weckt nicht bis Taghell; ab 8:00 zaehlt das Licht neu (wach um 8:03)
        bool sleeps = true;
        while (L.p.info().mod != 480) {
            L.p.fit = 95;
            L.step(false);
            if (L.p.info().mod != 480) sleeps = sleeps && L.p.mode() == game::kNightSleep;
        }
        check(sleeps && L.p.lampOn() && L.p.mode() == game::kNightSleep, "Licht an, fit: schlaeft bis 8:00");
        int32_t wokeAt = -1;
        for (int k = 0; k < 10 && wokeAt < 0; k++) {
            L.p.fit = 95;
            L.step(false);
            if (L.p.mode() == game::kAwake) wokeAt = L.p.info().mod;
        }
        // wie nach einer Nacht ohne Licht: Licht laenger als "Aufwachen: Licht an" (vor dem Balancing 1 min)
        const int32_t wantAt = 480 + static_cast<int32_t>(L.R.wakeLight);
        check(wokeAt == wantAt, "Taghell: wach um Minute " + std::to_string(wokeAt) + " statt " + std::to_string(wantAt));
    }
    {
        // bei Licht an eingeschlafen (geweckt um 2:00, eingeschlafen um 3:00), dann Licht aus und
        // wieder an: das Licht weckt wieder nach mehr als 3 min
        Lab L(cfgWith({{"schlaf.wieder_einschlafen_an", 60}}), 1140);
        toNightSleep(L);
        while (L.p.info().mod != 120) L.step(false);
        L.p.fit = 50;
        L.p.lightOn();
        L.p.wake();
        for (int k = 0; k < 60; k++) L.step(false);
        check(L.p.mode() == game::kNightSleep && L.p.lampOn(), "um 3:00 bei Licht an wieder eingeschlafen");
        for (int k = 0; k < 10; k++) {
            L.p.fit = 95;
            L.step(false);
        }
        check(L.p.mode() == game::kNightSleep, "fit, Licht brennt: schlaeft weiter");
        L.p.lightOff();
        L.step(false);
        L.p.lightOn();
        int n = 0;
        while (L.p.mode() == game::kNightSleep && n < 10) {
            L.p.fit = 95;
            L.step(false);
            n++;
        }
        const int want = static_cast<int>(L.R.wakeLight) + 1;
        check(n == want, "Licht aus und wieder an: wach nach " + std::to_string(n) + " min statt " + std::to_string(want));
    }
}

// J7 im Kind-Modell: der naechtliche Kontroll-Blick mit Medizin weckt jetzt; das Kind schaltet das
// Licht am Ende des Blicks aus, das Tier schlaeft 15 min danach wieder ein (alte Regel: 4 min,
// "Einschlafen nach Licht aus"). Aktives Kind, Zufallskrankheit haeufig, gesund erst ab 90 HP.
void testNightMedicineKid() {
    for (double aus : {15.0, 0.0}) {
        SimConfig c;
        sim::setNum(c, "hp.krankheit_chance", 50);
        sim::setNum(c, "hp.gesund_ab", 90);
        sim::setNum(c, "profile.aktiv.blick.nacht", 60);
        sim::setNum(c, "schlaf.wieder_einschlafen_aus", aus);
        game::Rules R;
        game::compile(c.bal, R);
        sim::KidRules K;
        sim::compileKid(c, R, 0, K);
        const int32_t want = aus > 0 ? 15 : static_cast<int32_t>(R.einschlafen);
        int checks = 0, wokeMed = 0, ok = 0, other = 0, bad = 0;
        for (int r = 0; r < 30; r++) {
            sim::Trace tr;
            sim::Agg A;
            sim::runLife(R, K, seed(r), A, &tr);
            std::map<int, int> codesAt;
            for (size_t q = 0; q + 1 < tr.acts.size(); q += 2) codesAt[tr.acts[q]] |= 1 << tr.acts[q + 1];
            for (const auto& e : codesAt) {
                const int t = e.first;
                if (!(e.second & (1 << 5)) || !(e.second & (1 << 4)) || t == 0 || t + 1 >= tr.len) continue;
                const uint8_t sNow = tr.state[static_cast<size_t>(t)], sBefore = tr.state[static_cast<size_t>(t - 1)];
                if (!(sNow & 8) || (sBefore & 8) || (sBefore & 7) != game::kNightSleep) continue;  // Kontroll-Blick mit Medizin
                checks++;
                if ((sNow & 7) != game::kAwake || !(e.second & (1 << 10))) {
                    bad++;
                    check(false, "Kontroll-Blick mit Medizin weckt nicht (Minute " + std::to_string(t) + ")");
                    continue;
                }
                wokeMed++;
                int t2 = t + 1;
                while (t2 < tr.len && (tr.state[static_cast<size_t>(t2)] & 8)) t2++;
                if (t2 - t > 30) continue;  // kein Kontroll-Blick (Licht bleibt an, z. B. Morgen-Ritual)
                const auto off = codesAt.find(t2);
                if (t2 >= tr.len || off == codesAt.end() || !(off->second & (1 << 5))) {
                    check(false, "Licht nach dem Kontroll-Blick nicht als Aktion aus (Minute " + std::to_string(t) + ")");
                    continue;
                }
                const int u = t2 + want;
                if (u >= tr.len || !R.schon.has((static_cast<int>(tr.startMin) + u) % 1440)) continue;
                // keine weitere Aktion bis zum erwarteten Einschlafen
                const auto next = codesAt.upper_bound(t2);
                if (next != codesAt.end() && next->first <= u) {
                    other++;
                    continue;
                }
                bool awake = true;
                for (int v = t; v < u; v++) awake = awake && (tr.state[static_cast<size_t>(v)] & 7) == game::kAwake;
                if (awake && (tr.state[static_cast<size_t>(u)] & 7) == game::kNightSleep) {
                    ok++;
                } else {
                    check(false, "wieder eingeschlafen nicht " + std::to_string(want) + " min nach Licht aus (Minute " + std::to_string(t2) + ")");
                }
            }
        }
        const std::string what = "Kind, wieder einschlafen " + num(aus) + ": ";
        note(what + std::to_string(checks) + " Kontroll-Blicke mit Medizin, " + std::to_string(wokeMed) + " geweckt, " + std::to_string(ok) +
             " schlafen " + std::to_string(want) + " min nach Licht aus wieder (" + std::to_string(other) + " mit weiterer Aktion dazwischen)");
        check(checks >= 20 && ok >= 10 && bad == 0, what + "Test ohne Aussagekraft bzw. Kontroll-Blick weckt nicht");
    }
}

// N1: Der Heil-Buff wirkt genau hp.medizin_dauer Minuten-Schritte nach der Gabe; Medizin geht
// erst danach wieder (nicht stapelbar), ohne Luecke.
void testBuffDuration() {
    for (double dur : {60.0, 15.0}) {
        Lab L(cfgWith({{"hp.medizin_dauer", dur}}));
        const game::Rules& R = L.R;
        // krank: Ausgangswerte HP 40, Satt/Fitness/Spass/Hygiene 100 (kein Mangel)
        L.set(40, 100, 100, 100, 100);
        L.step();
        check(L.p.canMedicine(), "krank, Medizin moeglich");
        L.p.giveMedicine();
        const int32_t m = L.p.minute();
        int buffed = 0, lastBuff = -1, canAgain = -1;
        for (int k = 1; k <= dur + 5; k++) {
            L.set(40, 100, 100, 100, 100);  // HP unter "Gesund ab" halten
            L.step();
            if (L.p.hp == 40 + R.heal + R.medHp) {
                buffed++;
                lastBuff = L.p.minute() - m;
            } else if (L.p.hp != 40 + R.heal) {
                check(false, "Minute " + std::to_string(k) + ": HP " + num(L.p.hp));
            }
            if (canAgain < 0 && L.p.canMedicine()) canAgain = L.p.minute() - m;
        }
        const int32_t d = static_cast<int32_t>(dur);
        check(buffed == d && lastBuff == d, "Dauer " + num(dur) + ": Heil-Buff in " + std::to_string(buffed) + " Minuten (letzte " +
                                                std::to_string(lastBuff) + ") statt " + num(dur));
        check(canAgain == d, "Dauer " + num(dur) + ": Medizin wieder ab Minute " + std::to_string(canAgain) + " statt " + num(dur));
    }
    {
        // Beleg aus dem Review: Gabe in Minute 40 einer Stunde ohne Mangel, 30 HP/h, 60 min: +30 HP aus
        // dem Buff (vorher 29,5)
        Lab L(cfgWith({}));
        L.set(40, 100, 100, 100, 100);
        L.step();
        L.p.giveMedicine();
        double gain = 0;
        for (int k = 0; k < 120; k++) {
            L.set(40, 100, 100, 100, 100);
            L.step();
            gain += L.p.hp - 40 - L.R.heal;
        }
        check(std::fabs(gain - 30) < 1e-9, "Heil-Buff 60 min x 30 HP/h: +" + num(gain) + " statt +30");
    }
}

}  // namespace

void reglerCases() {
    runCase("Mittlere Zone: Satt/Spass/Hygiene unter „Mittlere Zone unter“ kosten den Anteil, blockieren die Erholung, Ursache bleibt",
            testMidZone);
    runCase("Heil-Buff „nur Stillstand“: mit starkem Mangel sinkt HP, mit nicht starkem hoechstens Stillstand, ohne Mangel voll",
            testMedicineMode);
    runCase("Haeufchen nachts hoechstens 1/2: morgens nicht mehr aus der Nacht, darueber uebersprungen", testNightPoopMax);
    runCase("Haeufchen in der Schonzeit „ruhen“: kein Schmutz, Liegezeit ruht (kein Toleranz-Verlust um 7:00)", testPoopRest);
    runCase("Spass-Abbau in der Schonzeit: eigener Wert getrennt vom Abbau, Wert gleich Abbau bitgleich", testSpassNight);
    runCase("Licht an: weckt ein fittes schlafendes Tier nach mehr als 1 min (alter Wert), ein unfittes nicht; Morgen-Ritual des Kindes",
            testLightOn);
    runCase("Betreuung: Abholen erst nach der Mindestdauer (Spiellogik und Kind)", testDaycareMin);
    runCase("Betreuung „sinkt langsam“: nichts angehoben oder weggeraeumt, Abbau bis min(Wert, Untergrenze), Haeufchen-Uhr ruht",
            testDaycareSlow);
    runCase("Kontroll-Blick: Licht kurz an und wieder aus, Tier schlaeft weiter (Werte gleich), Brenndauer gemessen", testNightLight);
    runCase("Licht aus bis Taghell: 7:30 ja, ab 8:00 nein; kein Einschlafen nach der Schonzeit; Kontroll-Blick um 6:59",
            testLightWindow);
    runCase("Ruhiges Spiel: unter der HP-Grenze mit Anteil von Spass und Fitness-Kosten, Kind spielt weiter, 100 %/100 % bitgleich",
            testQuietPlay);
    runCase("Erholung bei mittlerer Zone „laeuft weiter“: Erholung minus Verlust, Heil-Buff voll, Ursache bleibt", testMidHeal);
    runCase("Runde J: Standardwerte und Werte vor dem Balancing", testRoundJDefaults);
    runCase("J1 Betreuung kostet Spass: Untergrenze 0, Spass sinkt bis 0 (Boden min(Spass, Untergrenze))", testDaycareFun);
    runCase("J5 Hoechstdauer 10 h: von selbst zurueck nach 600 min; Kind holt beim Ganztag bis 16:00 ab", testDaycareMax);
    runCase("J2 Langeweile ruht bei Muedigkeit und im Nickerchen: kein HP-Verlust, Erholung, voller Buff, nicht Todesursache",
            testBoredTired);
    runCase("J4 Medizin-Ablehnung bei starkem Mangel: Grund aus aktuellen Werten, Kind pflegt das Beduerfnis", testMedicineRefuse);
    runCase("J6 Unruhige Nacht auch im Nickerchen: gedaempfter Abbau, HP-Verlust und Boden, Fitness wie im Nickerchen", testNapRestless);
    runCase("J7 Medizin weckt ein schlafendes Tier (Nachtschlaf und Nickerchen), kostet Fitness und Spass", testNightMedicine);
    runCase("J7 Wiedereinschlafen nach naechtlichem Wecken: Licht aus 15 min, Licht an 60 min, Licht weckt erst wieder nach aus/an bzw. Taghell",
            testReSleep);
    runCase("J7 Kind: Kontroll-Blick mit Medizin weckt, Licht aus, Tier schlaeft 15 min danach wieder", testNightMedicineKid);
    runCase("N1 Heil-Buff wirkt genau hp.medizin_dauer Minuten, Medizin danach ohne Luecke wieder moeglich", testBuffDuration);
}

}  // namespace test
}  // namespace tama
