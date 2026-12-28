// Test-Kind ueber das Konsolen-Protokoll: Client, Statuszeile, ProtoPet (Lockstep).

#include "tools/sim/proto.h"

#include <cstring>

#include "tools/sim/config.h"
#include "tools/sim/sim_console.h"

namespace tama {
namespace sim {

namespace {

std::string hexU32(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "0x%x", v);
    return b;
}

std::string exactNum(double v) {
    char b[console::kNumberMax];
    console::formatNumber(v, true, b);
    return b;
}

[[noreturn]] void fail(const std::string& what) { throw ProtoError(what); }

int32_t toI32(const std::string& s, const char* key) {
    int32_t v = 0;
    if (!console::parseI32(s.c_str(), v)) fail(std::string("Statuszeile: ") + key + "=" + s);
    return v;
}

uint32_t toU32(const std::string& s, const char* key) {
    uint32_t v = 0;
    if (!console::parseU32(s.c_str(), v)) fail(std::string("Statuszeile: ") + key + "=" + s);
    return v;
}

}  // namespace

// --- Transport im selben Prozess ------------------------------------------------------------

LoopbackTransport::LoopbackTransport(Balance& bal, console::Host* host) : con_(bal, out_, host) {}

void LoopbackTransport::flush() {
    size_t start = 0;
    for (size_t i = 0; i < in_.size(); i++) {
        if (in_[i] != '\n') continue;
        con_.execute(in_.substr(start, i - start).c_str());
        start = i + 1;
    }
    in_.erase(0, start);
}

bool LoopbackTransport::readLine(std::string& line) {
    flush();
    std::string& t = out_.text;
    const size_t nl = t.find('\n', pos_);
    if (nl == std::string::npos) return false;
    line.assign(t, pos_, nl - pos_);
    pos_ = nl + 1;
    if (pos_ == t.size()) {
        t.clear();
        pos_ = 0;
    }
    return true;
}

// --- Client ---------------------------------------------------------------------------------

void Client::comment(const std::string& text) {
    if (log_) std::fprintf(log_, "# %s\n", text.c_str());
}

void Client::send(const std::string& cmd) {
    t_.write(cmd + "\n");
    if (log_) std::fprintf(log_, "%s\n", cmd.c_str());
    commands_++;
}

void Client::post(const std::string& cmd) {
    send(cmd);
    pending_.push_back(cmd);
}

std::string Client::reply(const std::string& cmd, const std::function<void(const std::string&)>* onEvent) {
    std::string line;
    for (;;) {
        if (!t_.readLine(line)) fail("Verbindung zu (Antwort auf \"" + cmd + "\" fehlt)");
        if (line.compare(0, 4, "> ok") == 0) return line.size() > 5 ? line.substr(5) : std::string();
        if (line.compare(0, 5, "> err") == 0) fail("\"" + cmd + "\": " + line);
        if (line.compare(0, 5, "#evt ") == 0 && onEvent && *onEvent) (*onEvent)(line);
        // sonst: Datenblock bzw. fremde Zeilen (z. B. Log des Geraets) - ueberspringen
    }
}

std::string Client::call(const std::string& cmd, const std::function<void(const std::string&)>& onEvent) {
    send(cmd);
    t_.flush();
    roundTrips_++;
    for (const std::string& p : pending_) reply(p, nullptr);
    pending_.clear();
    return reply(cmd, &onEvent);
}

// --- Statuszeile ----------------------------------------------------------------------------

Status parseStatus(const std::string& text) {
    Status s;
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && text[i] == ' ') i++;
        const size_t end = text.find(' ', i);
        const std::string tok = text.substr(i, end == std::string::npos ? std::string::npos : end - i);
        i = end == std::string::npos ? text.size() : end;
        const size_t eq = tok.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = tok.substr(0, eq), v = tok.substr(eq + 1);
        int val = -1;
        for (int n = 0; n < console::kValCount; n++) {
            static const char* const names[] = {"hp", "satt", "fit", "spass", "hyg"};
            if (k == names[n]) val = n;
        }
        if (val >= 0) {
            if (!console::parseNumber(v.c_str(), s.v[val])) fail("Statuszeile: " + tok);
        } else if (k == "min") {
            s.min = toI32(v, "min");
        } else if (k == "stufe") {
            s.stage = toI32(v, "stufe");
        } else if (k == "modus") {
            s.mode = toI32(v, "modus");
        } else if (k == "haeufchen") {
            s.poops = toI32(v, "haeufchen");
        } else if (k == "licht") {
            s.lamp = v == "1";
        } else if (k == "krank") {
            s.sick = v == "1";
        } else if (k == "kann") {
            s.can = v == "-" ? std::string() : v;
        } else if (k == "zustand") {
            s.word = toU32(v, "zustand");
        } else if (k == "rng") {
            s.rng = toU32(v, "rng");
        } else if (k == "tot") {
            s.dead = v == "1";
        } else if (k == "ende") {
            s.end = toI32(v, "ende");
        } else if (k == "ursache") {
            s.cause = toI32(v, "ursache");
        } else if (k == "medizin_grund") {
            s.medBlock = console::causeIndex(v.c_str());
            if (s.medBlock < -1) fail("Statuszeile: " + tok);
        } else if (k == "gesamt") {
            s.total = toI32(v, "gesamt");
        } else if (k == "stop") {
            s.stop = v;
        } else if (k == "geweckt") {
            s.woke = v == "1";
        } else if (k == "enden") {
            size_t p = 0;
            for (int n = 0; n <= game::kStageCount; n++) {
                const size_t c = v.find(',', p);
                s.ends[n] = toI32(v.substr(p, c == std::string::npos ? std::string::npos : c - p), "enden");
                if (c == std::string::npos) {
                    if (n != game::kStageCount) fail("Statuszeile: enden=" + v);
                    break;
                }
                p = c + 1;
            }
        }
    }
    return s;
}

void setupTarget(Client& c, SimConfig& cfg) {
    c.comment("Ziel einrichten: Zahlen exakt, Ereignisse, Balancing-Parameter");
    c.call("fmt exakt");
    c.call("evt on");
    for (int i = 0; i < schema::kParamCount; i++) {
        const schema::Param& e = schema::kParams[i];
        const double* p = ConfigHost::balanceParam(cfg, e.path);
        if (p) c.post(std::string("set ") + e.path + " " + exactNum(*p));
    }
    c.call("info");
}

// --- ProtoPet -------------------------------------------------------------------------------

void ProtoPet::start(uint32_t seed, rng::Mulberry32& rng, int32_t startMin) {
    rng_ = &rng;
    startMin_ = startMin;
    if (!watchesSent_ || wanted_ != active_) {
        c_.post("evt unter aus");
        static const char* const names[] = {"hp", "satt", "fit", "spass", "hyg"};
        for (const auto& w : wanted_) c_.post(std::string("evt unter ") + names[w.first] + " " + exactNum(w.second));
        active_ = wanted_;
        watchesSent_ = true;
    }
    wanted_.clear();
    // By name: the protocol takes Leicht only as "leicht", not by its number.
    const schema::Level* level = schema::findLevel(level_);
    if (!level) fail("start: keine Stufe " + std::to_string(level_));
    const Status s =
        parseStatus(c_.call("start seed=" + std::to_string(seed) + " stufe=" + level->key + " uhr=" + std::to_string(startMin)));
    for (int k = 0; k <= game::kStageCount; k++) ends_[k] = s.ends[k];
    total_ = s.total;
    cur_ = -1;
    lastDay_ = -1;
    recs_.clear();
    pos_ = 0;
    heldWord_ = s.word;
    heldPoops_ = 0;
    word_ = s.word;
    mode_ = static_cast<uint8_t>(s.mode);
    lamp_ = s.lamp;
    valid_ = false;
    atStop_ = false;
    poops_ = s.poops;
    dead_ = s.dead;
    ended_ = false;
    endMin_ = s.end;
    cause_ = s.cause;
    // Das Tier zieht beim Start die Brutdauer: der Strom muss genau eine Zahl weiter sein.
    rng::Mulberry32 check(seed);
    check.next();
    if (check.state() != s.rng) fail("start: Zufallsstrom des Ziels weicht ab (" + hexU32(s.rng) + ")");
    rng.seed(s.rng);
    consoleRng_ = s.rng;
}

ProtoPet::Rec& ProtoPet::rec(int32_t minute) {
    const int32_t first = cur_ + 1;
    if (minute < first) fail("Ereignis vor dem Abschnitt (Minute " + std::to_string(minute) + ")");
    while (static_cast<int32_t>(recs_.size()) <= minute - first) {
        Rec r;
        const int32_t j = first + static_cast<int32_t>(recs_.size());
        game::MinuteInfo& in = r.info;
        in.minute = j;
        in.abs = startMin_ + j;
        in.mod = in.abs % game::kMinPerDay;
        const int32_t d = (in.abs - in.mod) / game::kMinPerDay;
        if (d != lastDay_) {
            lastDay_ = d;
            in.newDay = true;
        }
        in.day = lastDay_;
        in.egg = j < ends_[0];
        r.word = heldWord_;
        r.poops = heldPoops_;
        recs_.push_back(r);
    }
    return recs_[static_cast<size_t>(minute - first)];
}

void ProtoPet::onEvent(const std::string& line) {
    // "#evt <minute> <name> [wert]"
    const size_t a = line.find(' ', 5);
    if (a == std::string::npos) fail("Ereignis: " + line);
    const int32_t m = toI32(line.substr(5, a - 5), "evt");
    const size_t b = line.find(' ', a + 1);
    const std::string name = line.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1);
    const std::string arg = b == std::string::npos ? std::string() : line.substr(b + 1);
    Rec& r = rec(m);
    game::MinuteInfo& in = r.info;
    if (name == "zustand") {
        r.word = heldWord_ = toU32(arg, "zustand");
    } else if (name == "haeufchen") {
        in.poopAppeared = true;
        r.poops = heldPoops_ = toI32(arg, "haeufchen");
    } else if (name == "haeufchen_plan") {
        in.poopPlanned = toI32(arg, "haeufchen_plan");
    } else if (name == "haeufchen_wartet") {
        in.poopWaits = true;
    } else if (name == "haeufchen_verfallen") {
        in.poopExpired = true;
    } else if (name == "haeufchen_voll") {
        in.poopSkipped = true;
    } else if (name == "krank") {
        in.illness = true;
    } else if (name == "nickerchen") {
        in.napStart = true;
    } else if (name == "nachtschlaf") {
        in.nightStart = true;
    } else if (name == "tod") {
        in.died = true;
    } else if (name == "engel") {
        r.ended = true;
    }
    // schlupf, stufe: aus den Stufen-Enden bzw. der Statuszeile ableitbar
}

void ProtoPet::fetch() {
    if (!sched_) fail("ProtoPet ohne Kind (attach)");
    if (rng_->state() != consoleRng_) {
        c_.post("set rng " + hexU32(rng_->state()));
        consoleRng_ = rng_->state();
    }
    const StopPlan sp = sched_->plan(cur_ + 1, *rng_);
    if (sp.until <= cur_) fail("Halt liegt nicht in der Zukunft");
    std::string cmd = "time run until " + std::to_string(sp.until) + " rng";
    if (sp.drawFrom >= 0) cmd += " draw " + std::to_string(sp.drawFrom);
    recs_.clear();
    pos_ = 0;
    heldPoops_ = poops_;  // nach den Aktionen der letzten Halt-Minute
    const std::string text = c_.call(cmd, [this](const std::string& l) { onEvent(l); });
    stop_ = parseStatus(text);
    if (stop_.min <= cur_ || stop_.min > sp.until) fail("time run: Halt bei Minute " + std::to_string(stop_.min));
    rec(stop_.min);
    if (static_cast<int32_t>(recs_.size()) != stop_.min - cur_) fail("time run: Ereignisse nach dem Halt");
}

const game::MinuteInfo& ProtoPet::tick() {
    if (pos_ >= recs_.size()) fetch();
    const Rec& r = recs_[pos_++];
    info_ = r.info;
    cur_ = info_.minute;
    word_ = r.word;
    poops_ = r.poops;
    info_.mode0 = static_cast<uint8_t>(word_ & 7);
    info_.schon = bit(console::kBitSchon);
    info_.prot = info_.mode0 == game::kNightSleep && info_.schon;
    mode_ = static_cast<uint8_t>((word_ >> console::kBitMode) & 7);
    lamp_ = bit(console::kBitLight);
    valid_ = false;
    atStop_ = pos_ == recs_.size();
    if (info_.died) dead_ = true;
    if (r.ended) ended_ = true;
    if (atStop_) {
        const Status& s = stop_;
        if (s.min != cur_ || s.word != word_ || s.poops != poops_) {
            fail("Halt bei Minute " + std::to_string(cur_) + ": Statuszeile passt nicht zu den Ereignissen");
        }
        apply(s);
        // Ohne Ziehen der Spiellogik in der Halt-Minute muss das Ziel genau die Wuerfel des
        // Kindes verworfen haben, die das Kind bis hier selbst gezogen hat.
        if (s.stop == "ziel" && rng_->state() != s.rng) {
            fail("Minute " + std::to_string(cur_) + ": Zufallsstrom weicht ab (Ziel " + hexU32(s.rng) + ", Kind " +
                 hexU32(rng_->state()) + ")");
        }
        rng_->seed(s.rng);
        consoleRng_ = s.rng;
    }
    return info_;
}

void ProtoPet::apply(const Status& s) {
    for (int k = 0; k < console::kValCount; k++) v_[k] = s.v[k];
    mode_ = static_cast<uint8_t>(s.mode);
    lamp_ = s.lamp;
    can_ = s.can;
    medBlock_ = s.medBlock;
    poops_ = s.poops;
    dead_ = s.dead;
    endMin_ = s.end;
    cause_ = s.cause;
    valid_ = true;
}

int ProtoPet::stage() const {
    int s = 0;
    while (s < game::kStageCount && cur_ >= ends_[s]) s++;
    return s;
}

bool ProtoPet::below(int v, double thr) const {
    for (size_t k = 0; k < active_.size(); k++) {
        if (active_[k].first == v && active_[k].second == thr) return bit(console::kBitWatch + static_cast<uint32_t>(k));
    }
    fail("Schwelle nicht angemeldet (watch)");
}

void ProtoPet::needStop(const char* what) const {
    if (!atStop_) fail(std::string(what) + " in Minute " + std::to_string(cur_) + " ausserhalb eines Halts (Vorhersage falsch)");
}

double ProtoPet::value(int v) const {
    if (!valid_) fail("Werte des Tieres nur am Halt bekannt (Minute " + std::to_string(cur_) + ")");
    return v_[v];
}

int ProtoPet::medicineBlockedBy() const {
    if (!valid_) fail("medizin_grund nur am Halt bekannt (Minute " + std::to_string(cur_) + ")");
    return medBlock_;
}

bool ProtoPet::can(char c) const {
    if (!valid_) fail(std::string("kann ") + c + " nur am Halt bekannt (Minute " + std::to_string(cur_) + ")");
    return can_.find(c) != std::string::npos;
}

bool ProtoPet::act(const std::string& what) {
    needStop(what.c_str());
    const Status s = parseStatus(c_.call("act " + what));
    apply(s);
    return s.woke;
}

void ProtoPet::noteLook() {
    needStop("blick");
    c_.post("act blick");  // aendert keine Werte: Antwort erst mit dem naechsten Befehl
}

bool ProtoPet::play(double skill) { return act("spielen " + exactNum(skill)); }

// Wie game::Pet::clampAll auf dem Stand des Kindes; das Ziel begrenzt vor der naechsten Minute.
void ProtoPet::clampAll() {
    for (int k = console::kValSatt; k < console::kValCount; k++) {
        if (v_[k] > 100) v_[k] = 100;
        else if (v_[k] < 0) v_[k] = 0;
    }
    if (v_[console::kValHp] > 100) v_[console::kValHp] = 100;
}

}  // namespace sim
}  // namespace tama
