// Spiellogik, Uebertragung von compile() und runCompiled() aus dem JS-Simulator.
// Kommentare mit "JS:" verweisen auf die Stelle im sim-core von pflege_sim.html.

#include "src/core/game/game.h"

#include <cmath>

namespace tama {
namespace game {

namespace {

// The factors of a level in percent. A template because the groups of the levels are different types of the balancing (Leicht also
// holds the parameters of its HP guard).
struct Factors {
    double abbau, hpVerlust, krankheit;
};

template <class Group>
Factors factorsOf(const Group& g) {
    return {g.abbau, g.hp_verlust, g.krankheit};
}

Factors levelFactors(const Balance& b, int level) {
    switch (level) {
        case 1:
            return factorsOf(b.schwierigkeit.schwer);
        case 2:
            return factorsOf(b.schwierigkeit.ultra);
        case kLevelEasy:
            return factorsOf(b.schwierigkeit.leicht);
        default:
            return factorsOf(b.schwierigkeit.normal);
    }
}

const cfg::StageParams& stageParams(const Balance& b, int s) {
    switch (s) {
        case 1:
            return b.alter.baby;
        case 2:
            return b.alter.kind;
        case 3:
            return b.alter.jugend;
        case 4:
            return b.alter.erwachsen;
        default:
            return b.alter.alt;
    }
}

}  // namespace

void compile(const Balance& b, Rules& K) {
    K = Rules{};
    // JS: st >= 0 && st < LEVEL_ALL ? st : 0 (plus Leicht, which the JS does not know)
    const double st = b.schwierigkeit.stufe;
    const int stInt = (st >= 0 && st < kLevelEasy + 1) ? static_cast<int>(st) : 0;
    K.level = validLevel(stInt) ? stInt : 0;
    K.easy = K.level == kLevelEasy;
    K.easyHpFloor = b.schwierigkeit.leicht.hp_boden;
    K.easyDays = b.schwierigkeit.leicht.tage_ohne_pflege;
    K.easyBelow = b.schwierigkeit.leicht.werte_unter;
    const Factors lv = levelFactors(b, K.level);
    const double fAbbau = lv.abbau / 100, fHp = lv.hpVerlust / 100, fKrank = lv.krankheit / 100;
    const double sAb = b.schlaf.schonzeit_ab, sBis = b.schlaf.schonzeit_bis;
    const double lAb = b.schlaf.licht_aus_ab;
    K.eiMin = b.alter.ei_min;
    K.eiMax = b.alter.ei_max;
    K.rSatt = fAbbau / b.abbau.satt;
    K.rFit = fAbbau / b.abbau.fitness;
    K.rSpass = fAbbau / b.abbau.spass;
    K.rHyg = fAbbau / b.abbau.hygiene;
    K.brake = b.schlaf.schonzeit_abbau / 100;
    // Spass im Schonzeit-Schlaf: 0 = wie Abbau in der Schonzeit (derselbe Wert), 1 = eigener Wert
    K.brakeSpass = b.schlaf.schonzeit_spass_modus == 1 ? b.schlaf.schonzeit_spass / 100 : K.brake;
    K.gNight = b.schlaf.fitness_nacht / 60;
    K.gNap = b.schlaf.fitness_nickerchen / 60;
    K.fSchwach = b.hp.fitness_schwach / 100;
    K.fSterben = b.hp.fitness_sterben / 100;
    K.krankU = b.hp.krank_unter;
    K.gesundAb = b.hp.gesund_ab;
    K.sterbenU = b.hp.sterben_unter;
    K.hungerU = b.hp.verhungern_unter;
    K.muedeU = b.hp.muede_unter;
    K.lwU = b.hp.langeweile_unter;
    K.dreckU = b.hygiene.dreckig_unter;
    // JS: v(p) * fHp / 60, Reihenfolge wie CAUSE_LABELS
    K.loss[kCauseHunger] = b.hp.verlust_hunger * fHp / 60;
    K.loss[kCauseTired] = b.hp.verlust_muede * fHp / 60;
    K.loss[kCauseBored] = b.hp.verlust_langeweile * fHp / 60;
    K.loss[kCausePoop] = b.hp.verlust_haeufchen * fHp / 60;
    K.loss[kCauseDirt] = b.hp.verlust_dreckig * fHp / 60;
    K.midU = b.hp.mittel_unter;
    K.midF = b.hp.mittel_faktor / 100;
    K.medMode = b.hp.medizin_modus == 1 ? 1 : 0;
    K.midHeal = b.hp.mittel_erholung == 1 ? 1 : 0;
    K.lwPause = b.hp.langeweile_muede_pause == 1 ? 1 : 0;
    K.medRefuse = b.hp.medizin_ablehnen == 1 ? 1 : 0;
    K.lnSatt = b.schlaf.unruhig.satt / 100;
    K.lnSpass = b.schlaf.unruhig.spass / 100;
    K.lnHyg = b.schlaf.unruhig.hygiene / 100;
    K.lnFit = b.schlaf.unruhig.fitness / 100;
    K.lnHp = b.schlaf.unruhig.hp_verlust / 100;
    K.lnBoden = b.schlaf.unruhig.hp_boden;
    K.alAb = b.allein.ab;
    K.alHp = b.allein.hp_verlust / 100;
    K.alBoden = b.allein.hp_boden;
    K.alMax = b.allein.max_pro_tag;
    K.heal = b.hp.erholung / 60;
    K.medHp = b.hp.medizin_hp / 60;
    K.medDur = b.hp.medizin_dauer;
    K.krankInt = b.hp.krankheit_intervall;
    K.krankKeep = 1 - b.hp.krankheit_verlust / 100;
    // Haeufchen nach Mahlzeit: 0 = in der Minute nach der Mahlzeit (siehe ate())
    K.poopSpread = b.hygiene.haeufchen_streuung / 100;
    K.poopAfterMeal = 1 > b.hygiene.haeufchen_nach_mahlzeit ? 1 : b.hygiene.haeufchen_nach_mahlzeit;
    // Schmutz je liegendem Haeufchen: Pkt./h -> je Minute, x Abbau-Faktor (wie die Abbauraten)
    K.poopDrain = b.hygiene.haeufchen_abbau / 60 * fAbbau;
    const double pm = js::round(b.hygiene.haeufchen_max);
    K.poopMax = pm < 1 ? 1 : (pm > kMaxPoops ? kMaxPoops : static_cast<int>(pm));
    const double pn = js::round(b.schlaf.haeufchen_nacht_max);
    K.poopNightMax = pn < 0 ? 0 : (pn > kMaxPoops ? kMaxPoops : static_cast<int>(pn));
    K.poopRest = b.schlaf.schonzeit_haeufchen == 1;
    K.poopTol = b.hygiene.haeufchen_toleranz;
    K.sauberHyg = b.hygiene.sauber;
    K.badenHyg = b.hygiene.baden;
    K.badenUnter = b.hygiene.baden_unter;
    K.feedUnter = b.aktionen.fuettern_unter;
    K.fishSatt = b.aktionen.fisch_satt;
    K.kuchenSatt = b.aktionen.kuchen_satt;
    K.kuchenSpass = b.aktionen.kuchen_spass;
    K.kuchenHp = b.aktionen.kuchen_hp;
    K.kuchenAbHp = b.aktionen.kuchen_ab_hp;
    K.playCost = b.aktionen.spielen_fitness;
    K.playSpass = b.aktionen.spielen_spass;
    K.playBonus = b.aktionen.spielen_bonus;
    K.playHp = b.aktionen.spielen_ab_hp;
    K.playFit = b.aktionen.spielen_ab_fitness;
    K.playSatt = b.aktionen.spielen_ab_satt;
    K.quietSpass = b.aktionen.spielen_krank_spass / 100;
    K.quietFit = b.aktionen.spielen_krank_fitness / 100;
    K.schonAb = sAb;
    K.schonBis = sBis;
    K.lichtAusAb = lAb;
    K.taghell = b.schlaf.taghell_ab;
    K.einschlafen = b.schlaf.einschlafen;
    K.wakeFit = b.schlaf.aufwachen_fitness;
    K.wakeLight = b.schlaf.aufwachen_licht;
    K.napU = b.schlaf.nickerchen_unter;
    K.napRuhe = b.schlaf.nickerchen_ruhe;
    K.napBis = b.schlaf.nickerchen_bis;
    K.weckFit = b.schlaf.wecken_kosten;
    K.weckSpass = b.schlaf.wecken_spass;
    K.lnNap = b.schlaf.unruhig_nickerchen == 1 ? 1 : 0;
    K.reSleepOff = b.schlaf.wieder_einschlafen_aus;
    K.reSleepOn = b.schlaf.wieder_einschlafen_an;
    K.betrMax = static_cast<int32_t>(js::round(b.betreuung.max_dauer * 60));
    K.betrMin = static_cast<int32_t>(js::round(b.betreuung.min_dauer));
    K.bSatt = b.betreuung.satt_min;
    K.bFit = b.betreuung.fitness_min;
    K.bSpass = b.betreuung.spass_min;
    K.betrMode = b.betreuung.modus == 1 ? 1 : 0;
    K.betrAbbau = b.betreuung.abbau / 100;
    K.poopAgeOwn = K.poopRest || K.betrMode == 1;
    K.stHp = b.start.hp;
    K.stSatt = b.start.satt;
    K.stFit = b.start.fitness;
    K.stSpass = b.start.spass;
    K.stHyg = b.start.hygiene;
    for (int s = 1; s <= kStageCount; s++) {
        const cfg::StageParams& sp = stageParams(b, s);
        K.stageDur[s] = static_cast<int32_t>(js::round(sp.dauer * 60));
        K.hungerF[s] = sp.hunger / 100;
        K.spielF[s] = sp.spieltrieb / 100;
        K.krankP[s] = b.hp.krankheit_chance / 10000 * sp.krankheit / 100 * fKrank;
        K.portion[s] = sp.portion / 100;
        K.poopEvery[s] = sp.haeufchen_alle;
        K.hygF[s] = sp.hygiene / 100;
    }
    const double uAb = b.schlaf.unruhig.ab;
    for (int32_t m = 0; m < kMinPerDay; m++) {
        const bool schon = inWindow(m, sAb, sBis);
        K.schon.set(m, schon);
        K.unruhig.set(m, schon && inWindow(m, uAb, sBis));
    }
}

void Pet::start(const Rules& rules, rng::Mulberry32& rng, int32_t startMinute) {
    *this = Pet{};
    r_ = &rules;
    rng_ = &rng;
    startMin_ = startMinute;
    const Rules& K = rules;
    // JS: eggMin = K.eiMin + Math.floor(rnd() * (K.eiMax - K.eiMin + 1))
    const double eggMin = K.eiMin + std::floor(rng.next() * (K.eiMax - K.eiMin + 1));
    int32_t total = static_cast<int32_t>(eggMin);
    ends_[0] = total;
    for (int s = 1; s <= kStageCount; s++) {
        total += K.stageDur[s];
        ends_[s] = total;
    }
    total_ = total;
    endMin_ = total;
    over_ = false;
    hp = K.stHp;
    satt = K.stSatt;
    fit = K.stFit;
    spass = K.stSpass;
    hyg = K.stHyg;
}

bool Pet::wake() {
    bool woke = false;
    if (asleep()) {
        // aus dem Nachtschlaf: schlaeft in der Schonzeit von selbst wieder ein (Schritt 6)
        if (mode_ == kNightSleep) nightWoke_ = true;
        sleepLit_ = false;
        mode_ = kAwake;
        fit -= r_->weckFit;
        if (fit < 0) fit = 0;
        spass -= r_->weckSpass;
        if (spass < 0) spass = 0;
        woke = true;
    }
    lastAct_ = minute_;
    return woke;
}

int Pet::medicineBlockedBy() const {
    const Rules& K = *r_;
    if (K.medRefuse != 1 || !sick_ || buffUntil_ > minute_) return kCauseNone;
    // aktuelle Werte (Aktionen seit dem letzten Minuten-Schritt zaehlen), Pruefung in der
    // Reihenfolge der Pflege (Baden, Fuettern, Spielen)
    if (hyg < K.dreckU) return kCauseDirt;
    if (satt < K.hungerU) return kCauseHunger;
    if (spass < K.lwU && !boredomPaused()) return kCauseBored;
    return kCauseNone;
}

// The conditions of step 4 of tick() for the values as they are now (same thresholds, no hysteresis, nothing is stored).
bool Pet::deficitNow(int c) const {
    if (r_ == nullptr || minute_ < 0 || mode_ == kEgg) return false;  // like deficit(): the egg and the time before the first minute
    const Rules& K = *r_;
    switch (c) {
        case kCauseHunger: return satt < K.hungerU || satt < K.midU;
        case kCauseTired: return fit < K.muedeU;
        case kCauseBored: return spass < K.lwU || spass < K.midU;
        case kCausePoop: return harmfulPoops() > 0;
        case kCauseDirt: return hyg < K.dreckU || hyg < K.midU;
        default: return false;
    }
}

int Pet::harmfulPoops() const {
    if (r_ == nullptr || minute_ < 0 || mode_ == kEgg) return 0;
    int n = 0;
    while (n < poopCount_ && poopLyingTime(n) >= r_->poopTol) ++n;  // oldest first: the first young heap ends the harmful ones
    return n;
}

// Level Leicht: the HP guard lapses when there was no care for easyDays days of game time and satiety, fitness, fun and hygiene are all
// at most easyBelow (HP does not count); the next care sets it again. Not a care: looking at the pet and the lamp (lastCare_).
bool Pet::easyGuardOn(int32_t i) const {
    const Rules& K = *r_;
    const bool noCare = static_cast<double>(i - lastCare_) >= K.easyDays * kMinPerDay;
    const bool allLow = satt <= K.easyBelow && fit <= K.easyBelow && spass <= K.easyBelow && hyg <= K.easyBelow;
    return !(noCare && allLow);
}

bool Pet::giveMedicine() {
    // Nickerchen und Nachtschlaf: wecken wie jede Pflege-Aktion (ein waches Tier: keine Aenderung von lastAct_ wie bisher)
    const bool woke = asleep() ? wake() : false;
    lastCare_ = minute_;
    // Heil-Buff in den Minuten-Schritten minute_+1 .. minute_+medDur (Schritt 4: i <= buffUntil_)
    buffUntil_ = minute_ + r_->medDur;
    return woke;
}

// Haeufchen-Uhr neu stellen: Abstand der aktuellen Stufe, zufaellig um 0 bis Streuung
// verkuerzt (gleichverteilt, ganze Minuten). Wuerfelt immer, auch bei Streuung 0.
void Pet::planPoop() {
    double d = js::round(r_->poopEvery[stage_] * (1 - rng_->next() * r_->poopSpread));
    if (d < 1) d = 1;
    poopDue_ = minute_ + d;
    info_.poopPlanned = static_cast<int32_t>(d);
}

// Richtige Mahlzeit (Fisch/Knochen). Wartet ein Haeufchen, kommt es "Haeufchen nach
// Mahlzeit" nach dieser (ersten) Mahlzeit; weitere Mahlzeiten verschieben es nicht.
void Pet::ate() {
    poopFed_ = true;
    if (poopWait_) {
        poopWait_ = false;
        poopDue_ = minute_ + r_->poopAfterMeal;
    }
}

void Pet::removePoop(int q) {
    for (int k = q + 1; k < poopCount_; k++) {
        poops_[k - 1] = poops_[k];
        poopAge_[k - 1] = poopAge_[k];
    }
    poopCount_--;
}

bool Pet::clean(int q) {
    const bool woke = wake();  // an executed cleaning wakes a sleeping pet like bath, feed, play and medicine (counts as an activity too)
    lastCare_ = minute_;
    removePoop(q);
    hyg += r_->sauberHyg;
    // JS begrenzt Hygiene erst nach allen Haeufchen und dem Baden; die Vergleiche dazwischen
    // (Baden unter <= 100) fallen mit und ohne Begrenzung gleich aus.
    if (hyg > 100) hyg = 100;
    return woke;
}

bool Pet::bath() {
    const bool woke = wake();
    lastCare_ = minute_;
    hyg += r_->badenHyg;
    if (hyg > 100) hyg = 100;
    return woke;
}

bool Pet::feed() {
    const bool woke = wake();
    lastCare_ = minute_;
    satt += r_->fishSatt * r_->portion[stage_];
    // JS begrenzt nach allen Portionen; die Schleifenbedingung (Satt unter <= 100) faellt gleich aus.
    if (satt > 100) satt = 100;
    ate();
    return woke;
}

bool Pet::play(double skill) {
    const bool quiet = playIsQuiet();  // HP aendert sich beim Spielen nicht
    const bool woke = wake();
    lastCare_ = minute_;
    if (quiet) {
        fit -= r_->playCost * r_->quietFit;
        spass += (r_->playSpass + r_->playBonus * skill) * r_->quietSpass;
    } else {
        fit -= r_->playCost;
        spass += r_->playSpass + r_->playBonus * skill;
    }
    return woke;
}

bool Pet::cake() {
    const bool woke = wake();
    lastCare_ = minute_;
    satt += r_->kuchenSatt;
    spass += r_->kuchenSpass;
    hp -= r_->kuchenHp;
    return woke;
}

void Pet::clampAll() {
    if (satt > 100) satt = 100;
    else if (satt < 0) satt = 0;
    if (fit > 100) fit = 100;
    else if (fit < 0) fit = 0;
    if (spass > 100) spass = 100;
    else if (spass < 0) spass = 0;
    if (hyg > 100) hyg = 100;
    else if (hyg < 0) hyg = 0;
    if (hp > 100) hp = 100;
}

void Pet::lightOff() {
    lampOn_ = false;
    lampOffAt_ = minute_;
    lightOnMin_ = 0;
    sleepLit_ = false;  // bei Licht an eingeschlafen: ab dem naechsten Einschalten weckt Licht wieder
}

// Die Lampe war aus, lightOnMin_ steht darum schon auf 0 (Schritt 6 bzw. lightOff); ab der
// naechsten Minute zaehlt sie wie beim Tageslicht hoch.
void Pet::lightOn() {
    lampOn_ = true;
    lightOnMin_ = 0;
}

void Pet::daycareStart() {
    nightWoke_ = false;
    if (r_->betrMode == 1) {
        // sinkt langsam: nichts anheben, Haeufchen bleiben; Boden = min(Wert jetzt, Untergrenze)
        mode_ = kDaycare;
        betrStart_ = minute_;
        betrFloor_[0] = satt < r_->bSatt ? satt : r_->bSatt;
        betrFloor_[1] = fit < r_->bFit ? fit : r_->bFit;
        betrFloor_[2] = spass < r_->bSpass ? spass : r_->bSpass;
        return;
    }
    poopCount_ = 0;
    mode_ = kDaycare;
    betrStart_ = minute_;
    if (satt < r_->bSatt) satt = r_->bSatt;
    if (fit < r_->bFit) fit = r_->bFit;
    if (spass < r_->bSpass) spass = r_->bSpass;
}

void Pet::daycareEnd() {
    mode_ = kAwake;
    lastAct_ = minute_;
}

const MinuteInfo& Pet::tick() {
    const Rules& K = *r_;
    const int32_t i = ++minute_;
    MinuteInfo& in = info_;
    in = MinuteInfo{};
    in.minute = i;

    // 1. Kontext
    const int32_t abs = startMin_ + i + clockOffset_;
    const int32_t mod = abs % kMinPerDay;
    const int32_t d = (abs - mod) / kMinPerDay;
    in.abs = abs;
    in.mod = mod;
    if (d != day_) {
        day_ = d;
        alUsed_ = 0;
        in.newDay = true;
    }
    in.day = day_;
    while (stage_ < kStageCount && i >= ends_[stage_]) {
        stage_++;
        if (stage_ == 1) {  // Schluepfen: Haeufchen-Uhr startet
            mode_ = kAwake;
            lastAct_ = i;
            planPoop();
        }
    }
    // Taghell: the lamp goes on by itself, also in the egg (the lamp is a state of the room, the egg does not notice it).
    if (mod == K.taghell) {
        lampOn_ = true;
        // bei Licht an wieder eingeschlafen: ab Taghell zaehlt das Licht neu (Morgen-Aufwachen)
        if (sleepLit_) {
            sleepLit_ = false;
            lightOnMin_ = 0;
        }
    }
    if (mode_ == kEgg) {
        in.egg = true;
        in.mode0 = mode_;
        return in;
    }
    const bool schonWin = K.schon.has(mod);
    in.schon = schonWin;
    if (mode_ == kDaycare && i - betrStart_ >= K.betrMax) {
        mode_ = kAwake;
        lastAct_ = i;
    }
    const bool prot = mode_ == kNightSleep && schonWin;
    in.prot = prot;
    // unruhige Nacht: wach (mit lnNap auch im Nickerchen) im Fenster "Unruhig ab" bis
    // Schonzeit-Ende (nicht in Betreuung, nicht im Nachtschlaf)
    // Leicht: the lamp has no effect, so there is no restless night (the pet sleeps in the quiet time by the clock)
    ln_ = !K.easy && (mode_ == kAwake || (K.lnNap == 1 && mode_ == kNap)) && K.unruhig.has(mod);
    if (ln_) {
        if (!lnOn_) {
            lnOn_ = true;
            lnFloor_ = hp < K.lnBoden ? hp : K.lnBoden;
        }
    } else {
        lnOn_ = false;
    }
    in.mode0 = mode_;

    // 2. Abbau. Hygiene sinkt zusaetzlich je liegendem Haeufchen (dD), gedaempft wie der
    // Hygiene-Abbau (Schonzeit-Schlaf, unruhige Nacht); in der Betreuung sinkt Hygiene nicht
    // (Modus 0: dort liegen keine Haeufchen; Modus 1: liegende kosten keinen Schmutz). Ohne
    // Haeufchen ist dD 0 und aendert nichts.
    const double fitF = hp < K.sterbenU ? K.fSterben : (hp < K.krankU ? K.fSchwach : 1);
    const double dS = K.rSatt * K.hungerF[stage_], dP = K.rSpass * K.spielF[stage_], dH = K.rHyg * K.hygF[stage_];
    const double dD = K.poopDrain * poopCount_;
    if (mode_ == kDaycare && K.betrMode == 1) {
        // sinkt langsam: Anteil der Tagesrate bis zu den Boeden der Abgabe
        const double f = K.betrAbbau;
        satt -= dS * f;
        if (satt < betrFloor_[0]) satt = betrFloor_[0];
        spass -= dP * f;
        if (spass < betrFloor_[2]) spass = betrFloor_[2];
        fit -= K.rFit * fitF * f;
        if (fit < betrFloor_[1]) fit = betrFloor_[1];
    } else if (mode_ == kDaycare) {
        satt -= dS;
        if (satt < K.bSatt) satt = K.bSatt;
        spass -= dP;
        if (spass < K.bSpass) spass = K.bSpass;
        fit -= K.rFit * fitF;
        if (fit < K.bFit) fit = K.bFit;
    } else if (prot) {
        satt -= dS * K.brake;
        spass -= dP * K.brakeSpass;
        hyg -= dH * K.brake;
        if (!K.poopRest) hyg -= dD * K.brake;
        fit += K.gNight;
    } else if (ln_) {
        satt -= dS * K.lnSatt;
        spass -= dP * K.lnSpass;
        hyg -= dH * K.lnHyg;
        hyg -= dD * K.lnHyg;
        if (mode_ == kNap) fit += K.gNap;  // Nickerchen (lnNap): Fitness steigt wie sonst im Nickerchen
        else fit -= K.rFit * fitF * K.lnFit;
    } else {
        satt -= dS;
        spass -= dP;
        hyg -= dH;
        hyg -= dD;
        if (mode_ == kNightSleep) fit += K.gNight;
        else if (mode_ == kNap) fit += K.gNap;
        else fit -= K.rFit * fitF;
    }
    clampAll();

    // 3. Haeufchen: Uhr abgelaufen bzw. wartendes Haeufchen faellig. Mit mindestens einer
    // richtigen Mahlzeit seit dem letzten Haeufchen kommt es jetzt; ohne wartet es auf die
    // naechste Mahlzeit (ate() stellt die Faelligkeit). In der Betreuung verfaellt es. Liegen
    // schon poopMax Haeufchen (im Schonzeit-Schlaf: poopNightMax, falls gesetzt), bleibt es
    // weg. Nach Haeufchen, Weglassen bzw. Verfall startet die Uhr neu.
    // Liegezeit fuer die Toleranz (nur poopAgeOwn): zaehlt Minuten ausserhalb des Schonzeit-
    // Schlafs (poopRest) bzw. der Betreuung (Modus 1); sonst zaehlt die Zeit seit dem Erscheinen.
    if (K.poopAgeOwn && !(K.poopRest && prot) && !(K.betrMode == 1 && mode_ == kDaycare)) {
        for (int q = 0; q < poopCount_; q++) poopAge_[q]++;
    }
    if (!poopWait_ && i >= poopDue_) {
        if (mode_ == kDaycare) {
            in.poopExpired = true;
        } else if (poopFed_) {
            if (poopCount_ < K.poopMax && !(prot && K.poopNightMax > 0 && poopCount_ >= K.poopNightMax)) {
                poopAge_[poopCount_] = 0;
                poops_[poopCount_++] = i;
                in.poopAppeared = true;
            } else {
                in.poopSkipped = true;
            }
        }
        if (poopFed_ || mode_ == kDaycare) {
            poopFed_ = false;
            planPoop();
        } else {
            poopWait_ = true;
            in.poopWaits = true;
        }
    }

    // 4. HP. Satt, Spass und Hygiene: starke Zone unter der Schwelle (voller Verlust),
    // mittlere Zone darueber bis midU (Anteil midF); die Werte sind begrenzt (>= 0), mit midU 0
    // gibt es darum keine mittlere Zone. Ohne blockierenden Mangel (block) gibt es Erholung.
    defStrong_[kCauseHunger] = satt < K.hungerU;
    defStrong_[kCauseBored] = spass < K.lwU;
    defStrong_[kCauseDirt] = hyg < K.dreckU;
    defMid_[kCauseHunger] = !defStrong_[kCauseHunger] && satt < K.midU;
    defMid_[kCauseBored] = !defStrong_[kCauseBored] && spass < K.midU;
    defMid_[kCauseDirt] = !defStrong_[kCauseDirt] && hyg < K.midU;
    defAct_[kCauseHunger] = defStrong_[kCauseHunger] || defMid_[kCauseHunger];
    defAct_[kCauseTired] = fit < K.muedeU;
    defAct_[kCauseBored] = defStrong_[kCauseBored] || defMid_[kCauseBored];
    defAct_[kCausePoop] = poopCount_ > 0 && poopLyingTime(0) >= K.poopTol;  // i is minute_
    defAct_[kCauseDirt] = defStrong_[kCauseDirt] || defMid_[kCauseDirt];
    // Maengel, die in dieser Minute zaehlen (HP-Verlust, Ursachen-Zaehler, Erholung, Heil-Buff,
    // Todesursache): alle aktiven, ausser ruhender Langeweile (lwPause: Nickerchen bzw. muede);
    // sie bleibt als Mangel sichtbar (deficit, deficitStrong).
    bool eff[kCauseCount];
    for (int c = 0; c < kCauseCount; c++) eff[c] = defAct_[c];
    if (boredomPaused()) eff[kCauseBored] = false;
    const bool anyDef = eff[0] || eff[1] || eff[2] || eff[3] || eff[4];
    // Mangel, der die Erholung blockiert (und fuer Heil-Buff-Modus 1 zaehlt): jeder; mit
    // midHeal 1 nur starke Zone, Muedigkeit und Haeufchen (Maengel nur der mittleren Zone
    // kosten ihren Verlust, die Erholung laeuft weiter).
    const bool block = K.midHeal == 1 ? (defStrong_[kCauseHunger] || eff[kCauseTired] || (defStrong_[kCauseBored] && eff[kCauseBored]) ||
                                         eff[kCausePoop] || defStrong_[kCauseDirt])
                                      : anyDef;
    double soft = 0;  // HP-Verlust dieser Minute aus nicht starken Maengeln (Heil-Buff-Modus 1)
    const double hpStep4 = hp;
    // allein gelassen: lange kein Blick, nicht in Betreuung / Schonzeit-Schlaf / unruhiger
    // Nacht, Tagesbudget
    al_ = mode_ != kDaycare && !prot && !ln_ && i - lastLook_ >= K.alAb && alUsed_ < K.alMax;
    if (al_) {
        alUsed_++;
        if (!alOn_) {
            alOn_ = true;
            alFloor_ = hp < K.alBoden ? hp : K.alBoden;
        }
    } else {
        alOn_ = false;
    }
    if (anyDef) {
        // grace period after the off time (i <= graceUntil_): deficits cost no HP
        if (mode_ != kDaycare && !prot && i > graceUntil_) {
            const double lf = ln_ ? K.lnHp : (al_ ? K.alHp : 1);
            const double floor = ln_ ? lnFloor_ : (al_ ? alFloor_ : 0);
            const double hp0 = hp;
            for (int c = 0; c < kCauseCount; c++) {
                if (eff[c]) {
                    const double l = (defMid_[c] ? K.loss[c] * K.midF : K.loss[c]) * lf;
                    hp -= l;
                    causeLoss_[c] += l;
                    if (!defStrong_[c]) soft += l;
                }
            }
            // HP-Boden: Maengel druecken HP nicht unter min(HP vorher, Boden)
            if (floor > 0 && hp < floor) hp = hp0 < floor ? hp0 : floor;
            // Leicht: the HP guard (not below easyHpFloor, or the HP before if that was lower already)
            if (K.easy && hp < K.easyHpFloor && easyGuardOn(i)) hp = hp0 < K.easyHpFloor ? hp0 : K.easyHpFloor;
            if (soft > hp0 - hp) soft = hp0 - hp;  // am Boden: nur der tatsaechliche Verlust
        }
    }
    if (!block) {
        hp += K.heal;  // mit midHeal 1 ggf. nach den Verlusten der mittleren Zone
        // Mangel-Phase vorbei: Ursachen-Zaehler fuer die naechste Phase leeren (nicht, solange
        // ein Mangel der mittleren Zone besteht; ruhende Langeweile zaehlt nicht)
        if (!anyDef) {
            for (int c = 0; c < kCauseCount; c++) causeLoss_[c] = 0;
        }
    }
    // Heil-Buff (Gabe in Minute m: wirkt in den Schritten m+1 .. m+medDur = buffUntil_, also genau
    // medDur Minuten); Modus 1 bei blockierenden Maengeln: gleicht hoechstens die nicht starken
    // Verluste dieser Minute aus, HP steigt dabei nie (auch nicht um eine Rundungsstelle)
    if (i <= buffUntil_) {
        if (K.medMode == 1 && block) {
            hp += soft < K.medHp ? soft : K.medHp;
            if (hp > hpStep4) hp = hpStep4;
        } else {
            hp += K.medHp;
        }
    }
    if (hp > 100) hp = 100;
    if (hp <= 0) {
        hp = 0;
        dead_ = true;
        endMin_ = i;
        int c;
        for (c = 0; c < kCauseCount; c++) {
            if (eff[c] && (cause_ < 0 || causeLoss_[c] > causeLoss_[cause_])) cause_ = static_cast<int8_t>(c);
        }
        if (cause_ < 0) {
            for (c = 0; c < kCauseCount; c++) {
                if (cause_ < 0 || causeLoss_[c] > causeLoss_[cause_]) cause_ = static_cast<int8_t>(c);
            }
        }
        in.died = true;
        return in;
    }
    if (hp < K.krankU) sick_ = true;
    else if (sick_ && hp >= K.gesundAb) sick_ = false;

    // 5. Zufallskrankheit
    if (mode_ != kDaycare && !prot && std::fmod(static_cast<double>(abs), K.krankInt) == 0 && K.krankP[stage_] > 0) {
        if (rng_->next() < K.krankP[stage_]) {
            const double hpBefore = hp;
            hp *= K.krankKeep;
            if (K.easy && hp < K.easyHpFloor && easyGuardOn(i)) hp = hpBefore < K.easyHpFloor ? hpBefore : K.easyHpFloor;
            in.illness = true;
            if (hp < K.krankU) sick_ = true;
        }
    }

    // 6. Schlaf
    if (lampOn_) lightOnMin_++;
    else lightOnMin_ = 0;
    const uint8_t before = mode_;
    // Aus dem Nachtschlaf geweckt: gilt nur in der Schonzeit (danach normale Regeln)
    if (nightWoke_ && (mode_ != kAwake || !schonWin)) nightWoke_ = false;
    if (K.easy) {
        // Leicht: sleeping follows the clock, the lamp (lampOn_, lightOnMin_, sleepLit_) has no effect. The pet falls asleep einschlafen
        // minutes after the start of the quiet time (after being woken: einschlafen minutes after the wake-up), wakes up in the
        // daylight (Taghell plus "Licht an länger als" minutes, until the quiet time starts) when its fitness is above the wake-up value.
        const int32_t sinceQuiet = ((mod - static_cast<int32_t>(K.schonAb)) % kMinPerDay + kMinPerDay) % kMinPerDay;
        const int32_t sinceDawn = ((mod - static_cast<int32_t>(K.taghell)) % kMinPerDay + kMinPerDay) % kMinPerDay + 1;
        const bool daylight = inWindow(mod, K.taghell, K.schonAb);
        if (mode_ == kAwake) {
            if (nightWoke_) {
                if (schonWin && i - lastAct_ >= K.einschlafen) mode_ = kNightSleep;
            } else if (schonWin && !daylight && sinceQuiet >= K.einschlafen) {
                mode_ = kNightSleep;
            } else if (!schonWin && fit < K.napU && i - lastAct_ >= K.napRuhe) {
                mode_ = kNap;
            }
            if (mode_ == kNightSleep) nightWoke_ = false;
        } else if (mode_ == kNightSleep) {
            if (fit > K.wakeFit && daylight && sinceDawn > K.wakeLight) mode_ = kAwake;
        } else if (mode_ == kNap) {
            if (schonWin && sinceQuiet >= K.einschlafen) mode_ = kNightSleep;
            else if (fit >= K.napBis) mode_ = kAwake;
        }
    } else if (mode_ == kAwake) {
        const int32_t sinceOff = i - (lampOffAt_ > lastAct_ ? lampOffAt_ : lastAct_);
        if (nightWoke_ && !lampOn_ && K.reSleepOff > 0) {
            // wieder einschlafen bei Licht aus: seit max(Licht aus, letzte Aktion)
            if (sinceOff >= K.reSleepOff) mode_ = kNightSleep;
        } else if (nightWoke_ && lampOn_) {
            // wieder einschlafen bei Licht an (0 = aus: bleibt wach); dann weckt das Licht nicht
            if (K.reSleepOn > 0 && i - lastAct_ >= K.reSleepOn) {
                mode_ = kNightSleep;
                sleepLit_ = true;
            }
        } else if (!lampOn_ && schonWin && i - lampOffAt_ >= K.einschlafen) {
            mode_ = kNightSleep;
        } else if (!schonWin && fit < K.napU && i - lastAct_ >= K.napRuhe) {
            mode_ = kNap;
        }
        if (mode_ == kNightSleep) nightWoke_ = false;
    } else if (mode_ == kNightSleep) {
        if (fit > K.wakeFit && lightOnMin_ > K.wakeLight && !sleepLit_) mode_ = kAwake;
    } else if (mode_ == kNap) {
        if (!lampOn_ && schonWin) mode_ = kNightSleep;
        else if (fit >= K.napBis) mode_ = kAwake;
    }
    in.napStart = mode_ == kNap && before != kNap;
    in.nightStart = mode_ == kNightSleep && before != kNightSleep;
    // End of the life span: the angel. In the daycare the end waits (the stage stays the last one, the minutes go on) until
    // a minute step ends with the pet back in the room (picked up or maximum duration over); without a daycare this is
    // minute total_ - 1 as always, endMin_ is then total_.
    if (i + 1 >= total_ && mode_ != kDaycare) {
        over_ = true;
        endMin_ = i + 1;
    }
    return in;
}

}  // namespace game
}  // namespace tama
