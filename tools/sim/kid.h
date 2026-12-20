// Kind-Modell eines Lebens (nur PC): Schritt 7-8 und Auswertung neben dem Tier (JS: runCompiled).
//
// KidLife<P> spielt ein Leben gegen eine Tier-Anbindung P mit der Schnittstelle von
// game::Pet (Werte als Methoden). Zwei Anbindungen:
//   DirectPet (sim.cpp)   rechnet game::Pet im selben Prozess (pflege_sim, Tests)
//   ProtoPet  (proto.h)   spricht das Konsolen-Protokoll (Test-Kind gegen pflege_sim
//                         --console, spaeter gegen das Geraet)
// Tier und Kind teilen sich einen Zufallsstrom (rnd_): Das Tier zieht im Minuten-Schritt
// (Brutdauer, Haeufchen-Uhr, Zufallskrankheit), das Kind beim Wuerfeln seiner Blicke und
// Reaktionen. Fuer das Protokoll sagt das Kind seinen naechsten Halt voraus (plan()); die
// Anbindung haelt den Strom auf beiden Seiten gleich. Ergebnisse sind bitgleich.
//
// Anforderungen an P (zusaetzlich zu den Pet-Methoden, die KidLife aufruft):
//   void attach(const KidScheduler*)           Vorhersage fuer Lockstep (DirectPet: ignoriert)
//   void watch(int value, double threshold)    Schwelle fuer below() anmelden
//   bool below(int value, double threshold)    Wert < Schwelle nach dem Minuten-Schritt
//   void start(uint32_t seed, rng::Mulberry32& rng, int32_t startMin)
#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

#include "src/core/console/console.h"
#include "src/core/game/game.h"
#include "src/core/rng/jsmath.h"
#include "src/core/rng/rng.h"
#include "tools/sim/sim.h"

namespace tama {
namespace sim {

// Naechster Halt im Lockstep: rechnen bis einschliesslich until; ab drawFrom (-1 = nie)
// zieht das Kind je Minute eine Zufallszahl (seinen Blick-Wuerfel, ein Fehlwurf).
struct StopPlan {
    int32_t until = 0;
    int32_t drawFrom = -1;
};

class KidScheduler {
public:
    // Halt ab Minute from, mit einer Kopie des Zufallsstroms vor dem Wuerfel dieser Minute.
    virtual StopPlan plan(int32_t from, rng::Mulberry32 rng) const = 0;

protected:
    ~KidScheduler() = default;
};

// Tier im selben Prozess: game::Pet mit den Regeln R (pflege_sim, Tests). Teilt den
// Zufallsstrom des Kindes direkt (Pet zieht aus rnd_ von KidLife).
class DirectPet {
public:
    explicit DirectPet(const game::Rules& R) : R_(R) {}

    void attach(const KidScheduler*) {}
    void watch(int, double) {}
    void start(uint32_t, rng::Mulberry32& rng, int32_t startMin) { pet_.start(R_, rng, startMin); }
    const game::MinuteInfo& tick() { return pet_.tick(); }
    bool alive() const { return pet_.alive(); }

    double hp() const { return pet_.hp; }
    double satt() const { return pet_.satt; }
    double fit() const { return pet_.fit; }
    double spass() const { return pet_.spass; }
    double hyg() const { return pet_.hyg; }
    bool below(int v, double thr) const {
        switch (v) {
            case console::kValHp:
                return pet_.hp < thr;
            case console::kValSatt:
                return pet_.satt < thr;
            case console::kValFit:
                return pet_.fit < thr;
            case console::kValSpass:
                return pet_.spass < thr;
            default:
                return pet_.hyg < thr;
        }
    }

    uint8_t mode() const { return pet_.mode(); }
    int stage() const { return pet_.stage(); }
    bool lampOn() const { return pet_.lampOn(); }
    bool sick() const { return pet_.sick(); }
    double buffUntil() const { return pet_.buffUntil(); }
    bool restlessNight() const { return pet_.restlessNight(); }
    bool alone() const { return pet_.alone(); }
    bool deficit(int c) const { return pet_.deficit(c); }
    bool deficitStrong(int c) const { return pet_.deficitStrong(c); }
    int poopCount() const { return pet_.poopCount(); }
    int32_t total() const { return pet_.total(); }
    int32_t stageEnd(int s) const { return pet_.stageEnd(s); }
    bool dead() const { return pet_.dead(); }
    int32_t endMinute() const { return pet_.endMinute(); }
    int8_t cause() const { return pet_.cause(); }

    bool canMedicine() const { return pet_.canMedicine(); }
    int medicineBlockedBy() const { return pet_.medicineBlockedBy(); }
    bool medicineRefused() const { return pet_.medicineBlockedBy() >= 0; }
    bool canBath() const { return pet_.canBath(); }
    bool canFeed() const { return pet_.canFeed(); }
    bool canPlay() const { return pet_.canPlay(); }
    bool canCake() const { return pet_.canCake(); }
    bool canLightOff() const { return pet_.canLightOff(); }
    bool canLightOn() const { return pet_.canLightOn(); }
    bool canDaycareEnd() const { return pet_.canDaycareEnd(); }

    void noteLook() { pet_.noteLook(); }
    bool giveMedicine() { return pet_.giveMedicine(); }
    bool clean(int q) { return pet_.clean(q); }
    bool bath() { return pet_.bath(); }
    bool feed() { return pet_.feed(); }
    bool play(double skill) { return pet_.play(skill); }
    bool cake() { return pet_.cake(); }
    void clampAll() { pet_.clampAll(); }
    void lightOff() { pet_.lightOff(); }
    void lightOn() { pet_.lightOn(); }
    void daycareStart() { pet_.daycareStart(); }
    void daycareEnd() { pet_.daycareEnd(); }

private:
    const game::Rules& R_;
    game::Pet pet_;
};

template <class P>
class KidLife final : public KidScheduler {
public:
    KidLife(P& pet, const KidRules& K, uint32_t seed, Agg& A, Trace* tr) : p_(pet), K_(K), seed_(seed), rnd_(seed), A_(A), tr_(tr) {
        p_.attach(this);
    }

    RunResult run();
    StopPlan plan(int32_t from, rng::Mulberry32 r) const override;

private:
    void rec();
    void endMinute();
    // Aktion: a = Zeile in kidAct (Minuten), code = Aktions-Code im Trace, cnt = Spalte in actStage
    void spend(int a, double minutes, int code, int cnt);
    void spend(int a, double minutes) { spend(a, minutes, a, a); }
    void woke(bool w) {
        if (!w) return;
        A_.wokeStage[stage_]++;
        if (tr_) {
            tr_->acts.push_back(i_);
            tr_->acts.push_back(10);
        }
    }
    void poopGone(int q);
    double skill();
    void needStep(int k, bool cond);
    void look(int kind);
    void nightLightOff();

    P& p_;
    const KidRules& K_;
    uint32_t seed_;
    rng::Mulberry32 rnd_;
    Agg& A_;
    Trace* tr_;

    int32_t i_ = 0, day_ = -1, mod_ = 0;
    int we_ = 0, sec_ = 0, si_ = 0, hi_ = 0, stage_ = 0;
    bool schonWin_ = false, dayAw_ = false;
    double cost_ = 0, busyUntil_ = 0, care_ = 0;
    int32_t betrDay_ = -1;
    int32_t lightDay_ = -1;  // Tag, an dem das Morgen-Ritual (Licht an) schon entschieden ist
    int32_t nightOff_ = -1;  // Kontroll-Blick: Minute, in der das Kind das Licht wieder ausschaltet
    bool needOpen_[5] = {};
    int32_t needStart_[5] = {};
    int needSi_[5] = {};
    bool nightSlept_ = false, mPend_ = false;
    int32_t mStart_ = 0;
    std::vector<size_t> poopTr_;
};

template <class P>
void KidLife<P>::rec() {
    Trace& t = *tr_;
    const size_t i = static_cast<size_t>(i_);
    if (i >= t.state.size()) {  // the life goes on beyond total() while the pet is in the daycare
        const size_t n = i + 1;
        t.satt.resize(n, 0);
        t.fit.resize(n, 0);
        t.spass.resize(n, 0);
        t.hyg.resize(n, 0);
        t.hp.resize(n, 0);
        t.state.resize(n, 0);
    }
    t.satt[i] = static_cast<float>(p_.satt());
    t.fit[i] = static_cast<float>(p_.fit());
    t.spass[i] = static_cast<float>(p_.spass());
    t.hyg[i] = static_cast<float>(p_.hyg());
    t.hp[i] = static_cast<float>(p_.hp());
    t.state[i] = static_cast<uint8_t>(p_.mode() | (p_.lampOn() ? 8 : 0) | (p_.sick() ? 16 : 0) |
                                      (p_.buffUntil() > i_ ? 32 : 0) | (p_.restlessNight() ? 64 : 0) |
                                      (p_.alone() ? 128 : 0));
}

// Ende einer gerechneten Minute: Zustand je Altersstufe zaehlen, Trace-Stand festhalten.
template <class P>
void KidLife<P>::endMinute() {
    A_.modeStage[stage_][p_.mode()]++;
    if (tr_) rec();
}

template <class P>
void KidLife<P>::spend(int a, double minutes, int code, int cnt) {
    A_.kidAct[a] += minutes;
    A_.actStage[stage_][cnt]++;
    if (dayAw_ && a != 7) A_.dayActStage[stage_]++;
    cost_ += minutes;
    if (tr_) {
        tr_->acts.push_back(i_);
        tr_->acts.push_back(code);
    }
}

// Trace: Haeufchen q verschwindet in dieser Minute (JS: removePoop, Trace-Teil).
template <class P>
void KidLife<P>::poopGone(int q) {
    if (!tr_) return;
    tr_->poops[poopTr_[static_cast<size_t>(q)] + 1] = i_;
    poopTr_.erase(poopTr_.begin() + q);
}

template <class P>
double KidLife<P>::skill() {
    const double u = 1 - rnd_.next(), w = rnd_.next();
    const double z = std::sqrt(-2 * js::log(u)) * js::cos(2 * 3.141592653589793 * w);
    const double x = K_.skillMean + K_.skillSd * z;
    return x < 0 ? 0 : (x > 1 ? 1 : x);
}

template <class P>
void KidLife<P>::needStep(int k, bool cond) {
    if (cond) {
        if (!needOpen_[k]) {
            needOpen_[k] = true;
            needStart_[k] = i_;
            needSi_[k] = si_;
            A_.events[si_]++;
            A_.eventsHour[hi_]++;
            A_.eventsKind[k]++;
            A_.eventsStage[stage_]++;
            A_.eventsKindStage[stage_][k]++;
            if (dayAw_) A_.dayEvStage[stage_]++;
        }
    } else if (needOpen_[k]) {
        needOpen_[k] = false;
        A_.waitSum[needSi_[k]] += i_ - needStart_[k];
        A_.waitCnt[needSi_[k]]++;
    }
}

// Ein Blick des Kindes. kind: 0 normal, 1 Abgabe in Betreuung, 2 Abend-Ritual (Licht aus).
// Reihenfolge der Wuerfel: Morgen-Ritual, Kontroll-Blick, Schlaf-Respekt, Medizin, Pflege, Licht aus.
template <class P>
void KidLife<P>::look(int kind) {
    P& p = p_;
    cost_ = 0;
    // Kind in der Schule bzw. Mindestdauer der Betreuung noch nicht um: kein Blick
    if (p.mode() == game::kDaycare && (kind != 0 || sec_ == 1 || sec_ == 2 || !p.canDaycareEnd())) return;
    if (mPend_) {  // erster Blick nach unruhiger Nacht: Zustand vor allen Aktionen
        mPend_ = false;
        A_.morning[0].push_back(p.hp());
        A_.morning[1].push_back(p.satt());
        A_.morning[2].push_back(p.fit());
        A_.morning[3].push_back(p.spass());
        A_.morning[4].push_back(p.hyg());
        A_.morningDelay.push_back(i_ - mStart_);
        if (tr_) {
            const double vals[6] = {static_cast<double>(i_), p.hp(), p.satt(), p.fit(), p.spass(), p.hyg()};
            tr_->morning.insert(tr_->morning.end(), vals, vals + 6);
        }
    }
    if (p.mode() == game::kDaycare) {
        p.daycareEnd();
        spend(6, K_.cBetr, 6, kActDaycareOut);
    }
    p.noteLook();
    A_.looks[si_]++;
    A_.looksStage[stage_]++;
    // Morgen-Ritual: erster Blick des Tages ausserhalb der Nacht; nur bei ausgeschaltetem Licht
    // gewuerfelt (ohne Wahrscheinlichkeit keine Zufallszahl).
    if (K_.lichtMorgen > 0 && sec_ != 0 && lightDay_ != day_) {
        lightDay_ = day_;
        if (p.canLightOn() && rnd_.next() < K_.lichtMorgen) {
            p.lightOn();
            spend(5, K_.cLicht);
        }
    }
    // Kontroll-Blick: nachts (Nachtschlaf in der Schonzeit, Licht aus) kurz Licht an; aus geht es
    // am Ende des Blicks (nightLightOff). Ohne Wahrscheinlichkeit keine Zufallszahl.
    bool nightCheck = false;
    if (K_.nachtLicht > 0 && schonWin_ && p.mode() == game::kNightSleep && p.canLightOn() && rnd_.next() < K_.nachtLicht) {
        p.lightOn();
        spend(5, K_.cLicht);
        nightCheck = true;
    }
    const uint8_t mode = p.mode();
    const bool asleep = mode == game::kNightSleep || mode == game::kNap;
    bool care = true;
    if (mode == game::kNightSleep && schonWin_) care = false;     // nachts: nur Medizin
    else if (asleep && rnd_.next() < K_.respekt) care = false;   // Schlaf am Tag respektieren
    // Medizin (weckt ein schlafendes Tier). Lehnt das Tier sie ab
    // (hp.medizin_ablehnen: starker Mangel), kuemmert sich das Kind um das gezeigte Beduerfnis
    // (medWant: auch nachts bzw. bei respektiertem Schlaf, ohne Vergessen, unabhaengig von seinen
    // Schwellen) und gibt die Medizin danach einmal, wenn sie jetzt geht (kein weiterer Versuch
    // in diesem Blick). Die Ablehnung selbst kostet keine Zeit.
    bool medWant = false;
    {
        const bool canMed = p.canMedicine();
        if ((canMed || p.medicineRefused()) && rnd_.next() >= K_.medVerg) {
            if (canMed) {
                woke(p.giveMedicine());
                spend(4, K_.cMed);
            } else {
                medWant = true;
            }
        }
    }
    // Pflege fuer das Beduerfnis, das die Medizin gerade sperrt (nur mit medWant)
    auto force = [&](int cause) { return medWant && p.medicineBlockedBy() == cause; };
    if (care || medWant) {
        if (care) {
            for (int q = p.poopCount() - 1; q >= 0; q--) {
                if (rnd_.next() < K_.verg) continue;
                poopGone(q);
                woke(p.clean(q));
                spend(3, K_.cSauber);
            }
        }
        if (p.canBath() && (force(game::kCauseDirt) || (care && p.hyg() < K_.pBaden && rnd_.next() >= K_.verg))) {
            woke(p.bath());
            spend(2, K_.cBaden);
        }
        const bool feedForced = force(game::kCauseHunger);
        if (p.canFeed() && (feedForced || (care && p.satt() < K_.pFeed && rnd_.next() >= K_.verg))) {
            while (p.canFeed() && (p.satt() < K_.pFeed || force(game::kCauseHunger))) {
                woke(p.feed());
                spend(0, K_.cFeed);
            }
        }
        const bool playForced = force(game::kCauseBored);
        if (playForced || (care && p.spass() < K_.pPlay && rnd_.next() >= K_.verg)) {
            int r = 0;
            while (r < K_.rounds && (p.spass() < K_.pZiel || force(game::kCauseBored)) && p.canPlay()) {
                // JS: wake(); fit -= ...; spass += ... * skill() - Wecken zieht keine Zufallszahl
                const double sk = skill();
                woke(p.play(sk));
                spend(1, K_.cPlay);
                r++;
            }
            if (r == 0 && p.canCake() && rnd_.next() < K_.kuchenP) {
                woke(p.cake());
                spend(0, K_.cFeed, 8, kActCake);
            }
        }
        p.clampAll();
        if (medWant && p.canMedicine()) {  // zweiter und letzter Versuch in diesem Blick
            woke(p.giveMedicine());
            spend(4, K_.cMed);
        }
    }
    // The pet takes the light off at any time; the kid only does it inside its window "Licht aus ab" .. "Taghell ab".
    if (!nightCheck && p.canLightOff() && K_.lightWin.has(mod_) && (kind == 2 || (K_.pastBed.has(mod_) && rnd_.next() >= K_.lichtVerg))) {
        p.lightOff();
        spend(5, K_.cLicht);
    }
    if (kind == 1) {
        // Modus 0: die Abgabe raeumt alle Haeufchen weg; Modus 1: sie bleiben liegen
        if (!K_.betrKeep) {
            for (int q = p.poopCount() - 1; q >= 0; q--) poopGone(q);
        }
        p.daycareStart();
        betrDay_ = day_;
        spend(6, K_.cBetr);
    }
    if (cost_ == 0) spend(7, K_.cDrauf);
    const double c = std::ceil(cost_);
    busyUntil_ = i_ + (1 > c ? 1 : c);
    if (nightCheck) nightOff_ = static_cast<int32_t>(busyUntil_);  // Licht brennt, bis das Kind frei ist
    A_.kidSec[si_] += cost_;
    A_.kidStage[stage_] += cost_;
    care_ += cost_;
}

// Ende des Kontroll-Blicks (Minute nightOff_, vor allen anderen Schritten des Kindes): Licht
// wieder aus, als eigene Licht-Aktion mit Zeitaufwand. Ausschalten geht bis "Taghell ab", also
// auch kurz nach dem Ende der Schonzeit. Ist es schon aus bzw. nicht mehr ausschaltbar
// (inzwischen taghell), bleibt es, wie es ist.
template <class P>
void KidLife<P>::nightLightOff() {
    nightOff_ = -1;
    if (!p_.canLightOff() || !K_.lightWin.has(mod_)) return;
    cost_ = 0;
    p_.lightOff();
    spend(5, K_.cLicht);
    const double c = std::ceil(cost_);
    const double until = i_ + (1 > c ? 1 : c);
    if (until > busyUntil_) busyUntil_ = until;
    A_.kidSec[si_] += cost_;
    A_.kidStage[stage_] += cost_;
    care_ += cost_;
}

// Vorhersage des naechsten Halts (nur Lockstep ueber das Protokoll): spiegelt den Kopf von
// Schritt 8 in run() ohne Seiteneffekte. Halt an jeder Minute, an der das Kind den Zustand
// des Tieres braucht (Abgabe vor der Schule, Abend-Ritual, Licht aus am Ende eines
// Kontroll-Blicks), am ersten Treffer des
// Blick-Wuerfels und dort, wo das Kind nach einer Wuerfel-Minute nicht mehr wuerfelt (so
// sind die Wuerfel-Minuten bis zum Halt genau [drawFrom, until)). Ei-Minuten haben keinen
// Schritt 8. Haelt das Ziel frueher (die Spiellogik hat gewuerfelt), plant das Kind neu.
template <class P>
StopPlan KidLife<P>::plan(int32_t from, rng::Mulberry32 r) const {
    StopPlan sp;
    // Beyond total() the pet is alive only in the daycare (the end of the life waits there): then the plan covers one day at a time.
    const int32_t life = p_.total() - 1;
    const int32_t last = from > life ? from + game::kMinPerDay - 1 : life;
    sp.until = last;
    const int32_t hatch = p_.stageEnd(0);
    const int32_t startMin = static_cast<int32_t>(K_.startMin);
    for (int32_t j = from < hatch ? hatch : from; j <= last; j++) {
        const int32_t abs = startMin + j;
        const int32_t mod = abs % game::kMinPerDay;
        const int32_t d = (abs - mod) / game::kMinPerDay;
        const int dow = static_cast<int>(std::fmod(K_.startDow + d, 7));
        const int we = dow >= 5 ? 1 : 0;
        if ((we == 0 && mod == K_.schuleAb && K_.betrP > 0) || mod == K_.bedtime || j == nightOff_) {
            sp.until = j;
            return sp;
        }
        const double pl = K_.pLook[we * 6 + K_.sec[mod]];
        if (j >= busyUntil_ && pl > 0) {
            if (sp.drawFrom < 0) sp.drawFrom = j;
            if (r.next() < pl) {
                sp.until = j;
                return sp;
            }
        } else if (sp.drawFrom >= 0) {
            sp.until = j;
            return sp;
        }
    }
    return sp;
}

template <class P>
RunResult KidLife<P>::run() {
    P& p = p_;
    p.watch(console::kValSatt, K_.nSatt);
    p.watch(console::kValSpass, K_.nSpass);
    p.watch(console::kValHyg, K_.nHyg);
    p.start(seed_, rnd_, static_cast<int32_t>(K_.startMin));
    const int32_t total = p.total();
    if (tr_) {
        Trace& t = *tr_;
        t = Trace{};
        t.len = total;
        t.startMin = K_.startMin;
        t.startDow = K_.startDow;
        for (int s = 0; s <= game::kStageCount; s++) t.ends.push_back(p.stageEnd(s));
        const size_t n = static_cast<size_t>(total);
        t.satt.assign(n, 0);
        t.fit.assign(n, 0);
        t.spass.assign(n, 0);
        t.hyg.assign(n, 0);
        t.hp.assign(n, 0);
        t.state.assign(n, 0);
    }
    RunResult res;
    while (p.alive()) {
        const game::MinuteInfo& in = p.tick();
        // 1. Kontext
        i_ = in.minute;
        mod_ = in.mod;
        if (in.newDay) {
            day_ = in.day;
            const int dow = static_cast<int>(std::fmod(K_.startDow + day_, 7));
            we_ = dow >= 5 ? 1 : 0;
        }
        stage_ = p.stage();
        if (tr_ && in.poopPlanned > 0) {
            tr_->poopPlans.push_back(i_);
            tr_->poopPlans.push_back(in.poopPlanned);
        }
        if (mod_ == K_.schonAb) nightSlept_ = false;  // neue Nacht
        if (in.egg) {
            endMinute();
            continue;
        }
        sec_ = K_.sec[mod_];
        si_ = we_ * 6 + sec_;
        hi_ = we_ * 24 + mod_ / 60;
        schonWin_ = in.schon;
        A_.alive[si_]++;
        A_.aliveHour[hi_]++;
        A_.aliveStage[stage_]++;
        // Morgen nach unruhiger Nacht (JS: bei "Morgen ab" noch unruhig wach, nicht geschlafen)
        if (mod_ == K_.morgenAb) {
            if (mPend_) A_.morningNoLook++;
            mPend_ = p.restlessNight() && !nightSlept_;
            mStart_ = i_;
            if (mPend_ && tr_) tr_->nights.push_back(i_);
        }
        // Wach-Zeit am Tag (Takt-Kennzahl)
        dayAw_ = in.mode0 == game::kAwake && sec_ != 0;
        if (dayAw_) A_.dayMinStage[stage_]++;

        // 3. Haeufchen: Ausgang der Uhr je Stufe, Trace
        if (in.poopAppeared) A_.poopStage[stage_][kPoopAppeared]++;
        if (in.poopWaits) A_.poopStage[stage_][kPoopWaits]++;
        if (in.poopExpired) A_.poopStage[stage_][kPoopExpired]++;
        if (in.poopSkipped) A_.poopStage[stage_][kPoopSkipped]++;
        if (in.poopAppeared && tr_) {
            poopTr_.push_back(tr_->poops.size());
            tr_->poops.push_back(i_);
            tr_->poops.push_back(-1);
        }
        // 4. Maengel, allein gelassen, Tod
        for (int c = 0; c < game::kCauseCount; c++) {
            if (p.deficit(c)) A_.defMinStage[stage_][c]++;
            if (p.deficitStrong(c)) A_.defStrongMinStage[stage_][c]++;
        }
        if (p.alone()) A_.aloneMin++;
        if (in.died) {
            if (in.schon && p.lampOn() && p.mode() == game::kAwake) A_.deathLightNight++;
            endMinute();
            break;
        }
        // 5. Zufallskrankheit
        if (in.illness) {
            A_.illness++;
            A_.illnessStage[stage_]++;
            if (tr_) {
                tr_->acts.push_back(i_);
                tr_->acts.push_back(9);
            }
        }
        // 6. Mitternacht wach bei Licht; Beginn von Nickerchen und Nachtschlaf
        if (mod_ == 0 && p.lampOn() && in.mode0 != game::kNightSleep && in.mode0 != game::kDaycare) A_.lightNights++;
        if (in.napStart) A_.napStartStage[stage_]++;
        if (in.nightStart) A_.nightStartStage[stage_]++;

        // 7. Bedarfs-Ereignisse
        needStep(0, p.below(console::kValSatt, K_.nSatt));
        needStep(1, p.below(console::kValSpass, K_.nSpass));
        needStep(2, p.below(console::kValHyg, K_.nHyg));
        needStep(3, p.poopCount() > 0);
        needStep(4, p.canMedicine() || p.medicineRefused());  // krank ohne Heil-Buff (auch abgelehnt)
        if (needOpen_[0] || needOpen_[1] || needOpen_[2] || needOpen_[3] || needOpen_[4]) A_.openMin[si_]++;

        // 8. Kind (zuerst: Ende eines Kontroll-Blicks, Licht wieder aus)
        if (nightOff_ == i_) nightLightOff();
        const uint8_t mode = p.mode();
        if (we_ == 0 && mod_ == K_.schuleAb && betrDay_ != day_ && mode != game::kDaycare && K_.betrP > 0 &&
            rnd_.next() < K_.betrP) {
            look(1);
        } else if (mod_ == K_.bedtime && mode != game::kDaycare) {
            if (rnd_.next() >= K_.lichtVerg) look(2);
        } else if (i_ >= busyUntil_) {
            const double pl = K_.pLook[si_];
            if (pl > 0 && rnd_.next() < pl) look(0);
        }
        endMinute();
        if (p.mode() == game::kNightSleep && schonWin_) nightSlept_ = true;  // Stand am Minutenende
    }
    if (mPend_) A_.morningNoLook++;  // Tod bzw. Laufende vor dem ersten Blick nach unruhiger Nacht

    const int32_t endMin = p.endMinute();
    const bool angel = !p.dead();
    const int stage = p.stage();
    A_.runs++;
    A_.lifeMin += endMin;
    if (endMin > A_.maxMin) A_.maxMin = endMin;
    if (angel) {
        A_.angels++;
    } else {
        A_.deaths++;
        A_.deathStage[stage]++;
        A_.deathCause[p.cause()]++;
        A_.deathTimes.push_back(endMin / 1440.0);
    }
    if (tr_) {
        Trace& t = *tr_;
        t.len = angel ? endMin : endMin + 1;  // the angel ends at total, later if the end waited in the daycare
        t.angel = angel;
        t.cause = p.cause();
        t.stage = stage;
        for (size_t k = 1; k < t.poops.size(); k += 2) {
            if (t.poops[k] < 0) t.poops[k] = t.len;
        }
    }
    res.angel = angel;
    res.minutes = endMin;
    res.stage = stage;
    res.cause = p.cause();
    res.careMin = care_;
    return res;
}

}  // namespace sim
}  // namespace tama
