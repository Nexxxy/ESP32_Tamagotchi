// Pflege-Simulator: Kind-Regeln, Auswertung, Job. Uebertragung aus pflege_sim.html (sim-core);
// Kommentare mit "JS:" verweisen auf die entsprechende Stelle. Das Kind-Modell eines Lebens
// (Schritte 7-8) liegt in kid.h (KidLife), hier mit dem Tier im selben Prozess (DirectPet).

#include "tools/sim/sim.h"

#include <algorithm>
#include <cmath>

#include "src/core/rng/jsmath.h"
#include "src/core/rng/rng.h"
#include "tools/sim/config.h"
#include "tools/sim/jsfmt.h"
#include "tools/sim/kid.h"

namespace tama {
namespace sim {

namespace {

const cfg::KidProfile& profileOf(const SimConfig& cfg, int pk) {
    switch (pk) {
        case 0:
            return cfg.sim.profile.aktiv;
        case 1:
            return cfg.sim.profile.normal;
        default:
            return cfg.sim.profile.faul;
    }
}

int sectionOf(int m, const double* tb) {
    if (m < tb[0] || m >= tb[5]) return 0;
    if (m < tb[1]) return 1;
    if (m < tb[2]) return 2;
    if (m < tb[3]) return 3;
    if (m < tb[4]) return 4;
    return 5;
}

double sum(const double* a, int from, int to) {
    double s = 0;
    for (int i = from; i < to; i++) s += a[i];
    return s;
}
double sum(const std::vector<double>& a) {
    double s = 0;
    for (double x : a) s += x;
    return s;
}

// Quantil q mit linearer Interpolation; Null bei leerer Liste (JS: quantile).
Value quantile(const std::vector<double>& a, double q) {
    if (a.empty()) return Value::null();
    std::vector<double> b = a;
    std::sort(b.begin(), b.end());
    const double p = (static_cast<double>(b.size()) - 1) * q, lo = std::floor(p), hi = std::ceil(p);
    const double blo = b[static_cast<size_t>(lo)], bhi = b[static_cast<size_t>(hi)];
    return Value::number(blo + (bhi - blo) * (p - lo));
}

Value num(double x) { return Value::number(x); }
Value numOrNull(bool ok, double x) { return ok ? Value::number(x) : Value::null(); }

Value numArray(const double* a, int n) {
    Value v = Value::array();
    for (int i = 0; i < n; i++) v.push(Value::number(a[i]));
    return v;
}
Value numArray(const std::vector<double>& a) { return numArray(a.data(), static_cast<int>(a.size())); }

// Feld je Altersstufe [6][N] als Liste von 6 Listen.
template <int N>
Value stageArray(const double (&a)[6][N]) {
    Value v = Value::array();
    for (int s = 0; s < 6; s++) v.push(numArray(a[s], N));
    return v;
}

template <typename T>
void appendIntArray(std::string& out, const std::vector<T>& a, size_t n) {
    out += '[';
    for (size_t i = 0; i < n; i++) {
        if (i) out += ',';
        out += std::to_string(a[i]);
    }
    out += ']';
}

void appendFloatArray(std::string& out, const std::vector<float>& a, size_t n) {
    out += '[';
    for (size_t i = 0; i < n; i++) {
        if (i) out += ',';
        out += js::floatToString(a[i]);
    }
    out += ']';
}

}  // namespace

void compileKid(const SimConfig& cfg, const game::Rules& R, int pk, KidRules& K) {
    K = KidRules{};
    const SimParams& s = cfg.sim;
    const cfg::KidProfile& pp = profileOf(cfg, pk);
    const double tb[6] = {s.tagesabschnitte.morgen_ab,     s.tagesabschnitte.schule_ab, s.tagesabschnitte.mittag_ab,
                          s.tagesabschnitte.nachmittag_ab, s.tagesabschnitte.abend_ab,  s.tagesabschnitte.nacht_ab};
    K.startMin = s.simulation.start_uhrzeit;
    K.startDow = s.simulation.start_wochentag;
    K.nSatt = s.auswertung.bedarf_satt;
    K.nSpass = s.auswertung.bedarf_spass;
    K.nHyg = s.auswertung.bedarf_hygiene;
    K.cFeed = s.zeitaufwand.fuettern;
    K.cSauber = s.zeitaufwand.sauber;
    K.cBaden = s.zeitaufwand.baden;
    K.cMed = s.zeitaufwand.medizin;
    K.cPlay = s.zeitaufwand.spielen;
    K.cLicht = s.zeitaufwand.licht;
    K.cBetr = s.zeitaufwand.betreuung;
    K.cDrauf = s.zeitaufwand.draufschauen;
    K.schuleAb = tb[1];
    K.morgenAb = tb[0];
    K.schonAb = R.schonAb;
    K.pFeed = pp.reaktion.fuettern_unter;
    K.pPlay = pp.reaktion.spielen_unter;
    K.pBaden = pp.reaktion.baden_unter;
    K.pZiel = pp.reaktion.spiel_ziel;
    K.rounds = pp.reaktion.max_runden;
    K.skillMean = pp.reaktion.geschick / 100;
    K.skillSd = pp.reaktion.geschick_streuung / 100;
    K.verg = pp.verhalten.vergessen / 100;
    K.medVerg = pp.verhalten.medizin_vergessen / 100;
    K.lichtVerg = pp.verhalten.licht_vergessen / 100;
    // Leicht has no daycare: the kid never hands the pet over there. 0 draws no random number, like verhalten.betreuung = 0.
    K.betrP = R.easy ? 0 : pp.verhalten.betreuung / 100;
    K.kuchenP = pp.verhalten.kuchen / 100;
    K.respekt = pp.verhalten.schlaf_respekt / 100;
    K.lichtMorgen = pp.verhalten.licht_morgen / 100;
    K.nachtLicht = pp.verhalten.nacht_licht / 100;
    K.betrKeep = R.betrMode == 1;
    for (int m = 0; m < game::kMinPerDay; m++) K.sec[m] = static_cast<uint8_t>(sectionOf(m, tb));
    // Abend-Ritual: bei "Nacht ab", fruehestens wenn Licht aus moeglich ist
    for (int m = 0; m < game::kMinPerDay; m++) K.lightWin.set(m, game::inWindow(m, R.lichtAusAb, R.taghell));
    K.bedtime = K.lightWin.has(static_cast<int32_t>(tb[5])) ? tb[5] : R.lichtAusAb;
    for (int m = 0; m < game::kMinPerDay; m++) K.pastBed.set(m, game::inWindow(m, K.bedtime, tb[0]));
    const double iv[6] = {pp.blick.nacht, pp.blick.morgen, pp.blick.schule, pp.blick.mittag, pp.blick.nachmittag, pp.blick.abend};
    for (int i = 0; i < 6; i++) {
        const double wd = iv[i], we = i == 2 ? pp.blick.vormittag_we : iv[i];
        K.pLook[i] = wd > 0 ? 1 / wd : 0;
        K.pLook[6 + i] = we > 0 ? 1 / we : 0;
    }
}

RunResult runLife(const game::Rules& rules, const KidRules& kid, uint32_t seed, Agg& agg, Trace* trace) {
    DirectPet pet(rules);
    KidLife<DirectPet> life(pet, kid, seed, agg, trace);
    return life.run();
}

Value summarize(const Agg& A) {
    const double days = sum(A.alive, 0, 12) / 1440;
    const double dayDt[2] = {sum(A.alive, 0, 6) / 1440, sum(A.alive, 6, 12) / 1440};
    auto perDay = [days](double x) { return days > 0 ? x / days : 0; };
    const double horizon = std::max(1.0, std::ceil(A.maxMin / 1440 * 4) / 4);
    std::vector<double> dt = A.deathTimes;
    std::sort(dt.begin(), dt.end());
    Value survival = Value::array();
    size_t j = 0;
    for (double t = 0; t <= horizon + 1e-9; t += 0.25) {
        while (j < dt.size() && dt[j] <= t) j++;
        Value pt = Value::array();
        pt.push(num(t));
        pt.push(num(A.runs ? 100 * (A.runs - static_cast<double>(j)) / A.runs : 0));
        survival.push(std::move(pt));
    }
    Value stages = Value::array();
    for (int s = 1; s <= 5; s++) {
        const double sd = A.aliveStage[s] / 1440, dm = A.dayMinStage[s];
        Value o = Value::object();
        o.set("days", num(sd));
        o.set("minPerDay", numOrNull(sd > 0, A.kidStage[s] / sd));
        o.set("eventsPerDay", numOrNull(sd > 0, A.eventsStage[s] / sd));
        o.set("looksPerDay", numOrNull(sd > 0, A.looksStage[s] / sd));
        o.set("deaths", num(A.deathStage[s]));
        o.set("awakeHoursPerDay", numOrNull(sd > 0, dm / 60 / sd));
        o.set("actEvery", numOrNull(A.dayActStage[s] > 0, dm / A.dayActStage[s]));
        o.set("needEvery", numOrNull(A.dayEvStage[s] > 0, dm / A.dayEvStage[s]));
        stages.push(std::move(o));
    }
    const double nm = static_cast<double>(A.morning[0].size());
    Value morning = Value::object();
    morning.set("nights", num(nm));
    morning.set("noLook", num(A.morningNoLook));
    morning.set("perLife", num(A.runs ? nm / A.runs : 0));
    Value mean = Value::array(), q10 = Value::array();
    for (const std::vector<double>& vals : A.morning) {
        mean.push(vals.empty() ? Value::null() : num(sum(vals) / static_cast<double>(vals.size())));
        q10.push(quantile(vals, 0.1));
    }
    morning.set("mean", std::move(mean));
    morning.set("q10", std::move(q10));
    morning.set("delay", numOrNull(nm > 0, sum(A.morningDelay) / nm));

    Value o = Value::object();
    o.set("runs", num(A.runs));
    o.set("deaths", num(A.deaths));
    o.set("angels", num(A.angels));
    o.set("deathRate", num(A.runs ? 100 * A.deaths / A.runs : 0));
    o.set("angelRate", num(A.runs ? 100 * A.angels / A.runs : 0));
    o.set("lifeDays", num(A.runs ? A.lifeMin / A.runs / 1440 : 0));
    o.set("aliveDays", num(days));
    o.set("minPerDay", num(perDay(sum(A.kidAct, 0, 8))));
    o.set("looksPerDay", num(perDay(sum(A.looks, 0, 12))));
    o.set("eventsPerDay", num(perDay(sum(A.events, 0, 12))));
    o.set("openMinPerDay", num(perDay(sum(A.openMin, 0, 12))));
    const double wc = sum(A.waitCnt, 0, 12);
    o.set("meanWait", numOrNull(wc != 0, sum(A.waitSum, 0, 12) / wc));
    o.set("illnessPerLife", num(A.runs ? A.illness / A.runs : 0));
    o.set("lightNightsPerLife", num(A.runs ? A.lightNights / A.runs : 0));
    o.set("deathLightNightRate", num(A.runs ? 100 * A.deathLightNight / A.runs : 0));
    o.set("alonePerDay", num(perDay(A.aloneMin)));
    o.set("morning", std::move(morning));
    Value kindPerDay = Value::array(), actPerDay = Value::array();
    for (double x : A.eventsKind) kindPerDay.push(num(perDay(x)));
    for (double x : A.kidAct) actPerDay.push(num(perDay(x)));
    o.set("kindPerDay", std::move(kindPerDay));
    o.set("actPerDay", std::move(actPerDay));
    o.set("stages", std::move(stages));
    Value hour = Value::array();
    for (int d = 0; d < 2; d++) {
        Value h = Value::array();
        for (int k = 0; k < 24; k++) {
            const double m = A.aliveHour[d * 24 + k];
            h.push(numOrNull(m > 0, A.eventsHour[d * 24 + k] / (m / 60)));
        }
        hour.push(std::move(h));
    }
    o.set("hour", std::move(hour));
    Value sections = Value::array();
    for (int d = 0; d < 2; d++) {
        Value sv = Value::array();
        for (int sc = 0; sc < 6; sc++) {
            const int k = d * 6 + sc;
            const double n = dayDt[d];
            if (n > 0 && A.alive[k] > 0) {
                Value x = Value::object();
                x.set("events", num(A.events[k] / n));
                x.set("looks", num(A.looks[k] / n));
                x.set("minutes", num(A.kidSec[k] / n));
                x.set("open", num(A.openMin[k] / n));
                x.set("wait", numOrNull(A.waitCnt[k] != 0, A.waitSum[k] / A.waitCnt[k]));
                sv.push(std::move(x));
            } else {
                sv.push(Value::null());
            }
        }
        sections.push(std::move(sv));
    }
    o.set("sections", std::move(sections));
    o.set("dayTypeDays", numArray(dayDt, 2));
    o.set("deathStage", numArray(A.deathStage, 6));
    o.set("deathCause", numArray(A.deathCause, 5));
    o.set("survival", std::move(survival));
    return o;
}

Value aggToValue(const Agg& A) {
    Value o = Value::object();
    o.set("runs", num(A.runs));
    o.set("deaths", num(A.deaths));
    o.set("angels", num(A.angels));
    o.set("lifeMin", num(A.lifeMin));
    o.set("maxMin", num(A.maxMin));
    o.set("illness", num(A.illness));
    o.set("lightNights", num(A.lightNights));
    o.set("deathLightNight", num(A.deathLightNight));
    o.set("deathTimes", numArray(A.deathTimes));
    o.set("deathStage", numArray(A.deathStage, 6));
    o.set("deathCause", numArray(A.deathCause, 5));
    o.set("alive", numArray(A.alive, 12));
    o.set("aliveHour", numArray(A.aliveHour, 48));
    o.set("aliveStage", numArray(A.aliveStage, 6));
    o.set("events", numArray(A.events, 12));
    o.set("eventsHour", numArray(A.eventsHour, 48));
    o.set("eventsKind", numArray(A.eventsKind, 5));
    o.set("eventsStage", numArray(A.eventsStage, 6));
    o.set("looks", numArray(A.looks, 12));
    o.set("looksStage", numArray(A.looksStage, 6));
    o.set("kidAct", numArray(A.kidAct, 8));
    o.set("kidSec", numArray(A.kidSec, 12));
    o.set("kidStage", numArray(A.kidStage, 6));
    o.set("openMin", numArray(A.openMin, 12));
    o.set("waitSum", numArray(A.waitSum, 12));
    o.set("waitCnt", numArray(A.waitCnt, 12));
    o.set("aloneMin", num(A.aloneMin));
    Value morning = Value::array();
    for (const std::vector<double>& m : A.morning) morning.push(numArray(m));
    o.set("morning", std::move(morning));
    o.set("morningDelay", numArray(A.morningDelay));
    o.set("morningNoLook", num(A.morningNoLook));
    o.set("dayMinStage", numArray(A.dayMinStage, 6));
    o.set("dayActStage", numArray(A.dayActStage, 6));
    o.set("dayEvStage", numArray(A.dayEvStage, 6));
    // je Altersstufe fuer die Analyse (Bedeutung der Spalten: sim.h, Agg)
    o.set("actStage", stageArray(A.actStage));
    o.set("eventsKindStage", stageArray(A.eventsKindStage));
    o.set("defMinStage", stageArray(A.defMinStage));
    o.set("defStrongMinStage", stageArray(A.defStrongMinStage));
    o.set("poopStage", stageArray(A.poopStage));
    o.set("illnessStage", numArray(A.illnessStage, 6));
    o.set("wokeStage", numArray(A.wokeStage, 6));
    o.set("modeStage", stageArray(A.modeStage));
    o.set("napStartStage", numArray(A.napStartStage, 6));
    o.set("nightStartStage", numArray(A.nightStartStage, 6));
    return o;
}

void appendTraceJson(std::string& out, const Trace& t) {
    const size_t n = static_cast<size_t>(t.len);
    out += "{\"len\":" + std::to_string(t.len);
    out += ",\"startMin\":" + js::numberToString(t.startMin);
    out += ",\"startDow\":" + js::numberToString(t.startDow);
    out += ",\"ends\":";
    appendIntArray(out, t.ends, t.ends.size());
    out += ",\"satt\":";
    appendFloatArray(out, t.satt, n);
    out += ",\"fit\":";
    appendFloatArray(out, t.fit, n);
    out += ",\"spass\":";
    appendFloatArray(out, t.spass, n);
    out += ",\"hyg\":";
    appendFloatArray(out, t.hyg, n);
    out += ",\"hp\":";
    appendFloatArray(out, t.hp, n);
    out += ",\"state\":";
    {
        out += '[';
        for (size_t i = 0; i < n; i++) {
            if (i) out += ',';
            out += std::to_string(static_cast<int>(t.state[i]));
        }
        out += ']';
    }
    out += ",\"acts\":";
    appendIntArray(out, t.acts, t.acts.size());
    out += ",\"poops\":";
    appendIntArray(out, t.poops, t.poops.size());
    out += std::string(",\"end\":\"") + (t.angel ? "engel" : "tod") + "\"";
    out += ",\"cause\":" + std::to_string(t.cause);
    out += ",\"stage\":" + std::to_string(t.stage);
    out += ",\"poopPlans\":";
    appendIntArray(out, t.poopPlans, t.poopPlans.size());
    out += ",\"nights\":";
    appendIntArray(out, t.nights, t.nights.size());
    out += ",\"morning\":[";
    for (size_t i = 0; i < t.morning.size(); i++) {
        if (i) out += ',';
        out += js::jsonNumber(t.morning[i]);
    }
    out += "]}";
}

std::vector<int> levelsToRun(const SimConfig& cfg) {
    const int sel = static_cast<int>(cfg.bal.schwierigkeit.stufe);
    if (sel != schema::kLevelAll) return {sel};
    std::vector<int> levels;
    for (const schema::Level& l : schema::kLevels) levels.push_back(l.number);
    return levels;
}

JobResult runJob(const SimConfig& cfg, const JobOptions& opt) {
    JobResult job;
    const double N = cfg.sim.simulation.laeufe, base = cfg.sim.simulation.seed;
    const double sel = cfg.bal.schwierigkeit.stufe;
    job.all = sel == schema::kLevelAll;
    const std::vector<int> levels = levelsToRun(cfg);
    int profiles = 0;
    for (bool b : opt.profiles) profiles += b ? 1 : 0;
    const long total = static_cast<long>(N) * profiles * static_cast<long>(levels.size());
    long done = 0;
    for (int level : levels) {
        job.levels.emplace_back();
        LevelResult& lr = job.levels.back();
        lr.level = level;
        SimConfig lcfg = cfg;
        if (job.all) lcfg.bal.schwierigkeit.stufe = level;
        game::Rules R;
        game::compile(lcfg.bal, R);
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            if (!opt.profiles[pk]) continue;
            KidRules K;
            compileKid(lcfg, R, pk, K);
            ProfileResult& pr = lr.profiles[pk];
            int firstDeath = -1;
            for (int r = 0; r < N; r++) {
                const bool want = r == 0 && opt.traces;
                const RunResult res = runLife(R, K, rng::seedFor(base, r), pr.agg, want ? &pr.first : nullptr);
                if (want) pr.hasFirst = true;
                if (!res.angel && firstDeath < 0) firstDeath = r;
                done++;
                if (opt.progress) opt.progress(done, total);
            }
            pr.deathRun = firstDeath;
            if (opt.traces) {
                if (firstDeath == 0) {
                    pr.death = pr.first;
                    pr.hasDeath = true;
                } else if (firstDeath > 0) {
                    Agg scratch;
                    runLife(R, K, rng::seedFor(base, firstDeath), scratch, &pr.death);
                    pr.hasDeath = true;
                }
            }
            pr.summary = summarize(pr.agg);
            pr.done = true;
        }
    }
    return job;
}

Value comparison(const SimConfig& cfg, const JobResult& job) {
    if (!job.all) return Value::null();
    Value levels = Value::array();
    for (const LevelResult& lr : job.levels) {
        Value o = Value::object();
        o.set("stufe", num(lr.level));
        Value profiles = Value::object();
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            if (lr.profiles[pk].done) profiles.set(schema::kProfileKeys[pk], lr.profiles[pk].summary);
        }
        o.set("profiles", std::move(profiles));
        const std::string group = std::string("schwierigkeit.") + schema::findLevel(lr.level)->key + ".";
        Value factors = Value::object();
        for (const char* f : {"abbau", "hp_verlust", "krankheit"}) factors.set(f, num(getNum(cfg, group + f)));
        o.set("factors", std::move(factors));
        levels.push(std::move(o));
    }
    Value out = Value::object();
    out.set("levels", std::move(levels));
    return out;
}

std::string summaryHash(const LevelResult& lr) {
    Value full = Value::object();
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        if (!lr.profiles[pk].done) return "";
        full.set(schema::kProfileKeys[pk], lr.profiles[pk].summary);
    }
    return js::hashText(full.toJson());
}

}  // namespace sim
}  // namespace tama
