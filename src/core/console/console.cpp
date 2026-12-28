// Konsolen-Protokoll der Spiellogik. Befehle und Antwortformat: PROTOCOL.md.

#include "src/core/console/console.h"

#include <cmath>
#include <cstring>

namespace tama {
namespace console {

namespace {

constexpr int32_t kRunMax = 10000000;  // hoechstens so viele Minuten je time run

bool eq(const char* a, const char* b) { return std::strcmp(a, b) == 0; }
bool isDigit(char c) { return c >= '0' && c <= '9'; }
int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

const double kPow10[] = {1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
                         1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};

double scale10(double v, int e) {
    while (e > 22) {
        v *= 1e22;
        e -= 22;
    }
    while (e < -22) {
        v /= 1e22;
        e += 22;
    }
    return e >= 0 ? v * kPow10[e] : v / kPow10[-e];
}

bool parseHexFloat(const char* s, bool neg, double& out) {
    // s zeigt hinter "0x"
    uint64_t mant = 0;
    int digits = 0, shift = 0;  // shift: Exponent-Korrektur in Bits
    bool any = false;
    for (; hexVal(*s) >= 0; s++) {
        any = true;
        if (digits < 15) {
            mant = mant * 16 + static_cast<uint64_t>(hexVal(*s));
            if (mant) digits++;
        } else {
            shift += 4;
        }
    }
    if (*s == '.') {
        s++;
        for (; hexVal(*s) >= 0; s++) {
            any = true;
            if (digits < 15) {
                mant = mant * 16 + static_cast<uint64_t>(hexVal(*s));
                if (mant) digits++;
                shift -= 4;
            }
        }
    }
    if (!any) return false;
    int exp = 0;
    if (*s == 'p' || *s == 'P') {
        s++;
        int32_t e = 0;
        if (!parseI32(s, e)) return false;
        exp = e;
        s += std::strlen(s);
    }
    if (*s) return false;
    const double v = std::ldexp(static_cast<double>(mant), exp + shift);
    out = neg ? -v : v;
    return true;
}

// Bedingungen von time run until
enum StopBit : uint32_t {
    kStopRng = 1u << 0,
    kStopPoop = 1u << 1,
    kStopIll = 1u << 2,
    kStopSleep = 1u << 3,
    kStopStage = 1u << 4,
    kStopWord = 1u << 5,
};
struct StopName {
    const char* name;
    uint32_t bit;
};
const StopName kStopNames[] = {{"rng", kStopRng},     {"haeufchen", kStopPoop}, {"krank", kStopIll},
                               {"schlaf", kStopSleep}, {"stufe", kStopStage},   {"zustand", kStopWord}};

const char* const kValueNames[kValCount] = {"hp", "satt", "fit", "spass", "hyg"};
const char* const kCauseNames[game::kCauseCount] = {"hunger", "muedigkeit", "langeweile", "haeufchen", "schmutz"};
struct LevelName {
    const char* name;
    int level;
};
// The levels by number (game::validLevel): Normal 0, Schwer 1, Ultra 2, Leicht 4 (3 is "Alle" of the simulator).
const LevelName kLevelNames[] = {{"normal", 0}, {"schwer", 1}, {"ultra", 2}, {"leicht", game::kLevelEasy}};

const char* levelName(int level) {
    for (const LevelName& n : kLevelNames) {
        if (n.level == level) return n.name;
    }
    return kLevelNames[0].name;
}

bool parseLevel(const char* s, int& level) {
    for (const LevelName& n : kLevelNames) {
        if (eq(s, n.name)) {
            level = n.level;
            return true;
        }
    }
    // by number only the levels with factors of their own (Leicht only by name: 3 is "Alle" of the simulator, 4 would be a typo)
    if (isDigit(s[0]) && s[1] == 0 && s[0] - '0' < game::kLevelCount) {
        level = s[0] - '0';
        return true;
    }
    return false;
}

// CRC-32 (IEEE, bitwise: the save data are small and checked rarely) over <count> 32-bit words, each as four bytes little endian.
uint32_t crc32Words(const uint32_t* words, size_t count) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < count; i++) {
        for (int b = 0; b < 4; b++) {
            crc ^= (words[i] >> (8 * b)) & 0xFFu;
            for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

const char* const kHelp[] = {
    "help                         diese Liste",
    "info                         Protokoll, Leben, Startwert, Schwierigkeit, Startuhrzeit, evt, fmt",
    "fmt dez|exakt                Zahlen: zwei Nachkommastellen bzw. Hex-Gleitkomma (verlustfrei)",
    "start [seed=<n>] [stufe=<leicht|normal|schwer|ultra>] [uhr=<hh:mm>]   neues Leben (Ei)",
    "reset                        neues Leben mit den Werten des letzten start",
    "state                        alle Werte als Block (name=wert)",
    "get [name]                   Statuszeile bzw. ein Wert (auch Balancing-Parameter)",
    "set <name> <wert>            hp|satt|fit|spass|hyg (0-100), rng, seed, Balancing-Parameter",
    "act <aktion> [arg]           blick, fuettern, kuchen, spielen [geschick 0-1], baden,",
    "                             sauber [index], medizin, licht (= licht_aus), licht_an,",
    "                             abgabe, abholen (nach der Mindestdauer), wecken",
    "time                         Spielminute, Tag, Uhrzeit",
    "time run <dauer> [until ...] [draw <ab>]   Lockstep: rechnen bis Dauer bzw. Bedingung",
    "time run until <minute|rng|haeufchen|krank|schlaf|stufe|zustand>... [draw <ab>]",
    "time warp <dauer>            rechnen ohne Ereignisse und Bedingungen",
    "time off <dauer>             das Geraet war aus: Uhr laeuft, Spielminute steht, Beduerfnisse sinken gebremst, Schonfrist",
    "evt on|off                   Ereignisstrom #evt <minute> <name> <werte>",
    "evt unter <wert> <schwelle>  Schwelle im Zustandswort melden (max. 4); evt unter aus",
    "B_L|B_M|B_R|B_LR [ms], btn <L|M|R|LR> [ms]   Taste (im SIL nicht verfuegbar)",
};

}  // namespace

// --- Save data ------------------------------------------------------------------------------

uint32_t saveChecksum(const SaveData& d) {
    constexpr size_t kFirst = 3;  // magic, version, checksum
    uint32_t words[sizeof(SaveData) / 4];
    std::memcpy(words, &d, sizeof d);
    return crc32Words(words + kFirst, sizeof(SaveData) / 4 - kFirst);
}

// --- Ursachen -------------------------------------------------------------------------------

const char* causeName(int cause) { return cause >= 0 && cause < game::kCauseCount ? kCauseNames[cause] : "-"; }

int causeIndex(const char* name) {
    if (eq(name, "-")) return -1;
    for (int c = 0; c < game::kCauseCount; c++) {
        if (eq(name, kCauseNames[c])) return c;
    }
    return -2;
}

// --- Zahlen ---------------------------------------------------------------------------------

bool parseI32(const char* s, int32_t& out) {
    bool neg = false;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    if (!isDigit(*s)) return false;
    int64_t v = 0;
    for (; isDigit(*s); s++) {
        v = v * 10 + (*s - '0');
        if (v > 2147483648LL) return false;
    }
    if (*s) return false;
    if (neg) v = -v;
    if (v > 2147483647LL) return false;
    out = static_cast<int32_t>(v);
    return true;
}

bool parseU32(const char* s, uint32_t& out) {
    uint64_t v = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
        if (hexVal(*s) < 0) return false;
        for (; hexVal(*s) >= 0; s++) {
            v = v * 16 + static_cast<uint64_t>(hexVal(*s));
            if (v > 0xFFFFFFFFull) return false;
        }
    } else {
        if (!isDigit(*s)) return false;
        for (; isDigit(*s); s++) {
            v = v * 10 + static_cast<uint64_t>(*s - '0');
            if (v > 0xFFFFFFFFull) return false;
        }
    }
    if (*s) return false;
    out = static_cast<uint32_t>(v);
    return true;
}

bool parseNumber(const char* s, double& out) {
    bool neg = false;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) return parseHexFloat(s + 2, neg, out);
    uint64_t mant = 0;
    int digits = 0, exp10 = 0;
    bool any = false;
    for (; isDigit(*s); s++) {
        any = true;
        if (digits < 18) {
            mant = mant * 10 + static_cast<uint64_t>(*s - '0');
            if (mant) digits++;
        } else {
            exp10++;
        }
    }
    if (*s == '.') {
        s++;
        for (; isDigit(*s); s++) {
            any = true;
            if (digits < 18) {
                mant = mant * 10 + static_cast<uint64_t>(*s - '0');
                if (mant) digits++;
                exp10--;
            }
        }
    }
    if (!any) return false;
    if (*s == 'e' || *s == 'E') {
        int32_t e = 0;
        if (!parseI32(s + 1, e) || e > 400 || e < -400) return false;
        exp10 += e;
        s += std::strlen(s);
    }
    if (*s) return false;
    const double v = scale10(static_cast<double>(mant), exp10);
    if (!std::isfinite(v)) return false;
    out = neg ? -v : v;
    return true;
}

bool parseDuration(const char* s, int32_t& minutes) {
    if (*s == '+') s++;
    if (!isDigit(*s)) return false;
    int64_t v = 0;
    for (; isDigit(*s); s++) {
        v = v * 10 + (*s - '0');
        if (v > kRunMax) return false;
    }
    int64_t f = 1;
    if (*s == 'm') {
        s++;
    } else if (*s == 'h') {
        f = 60;
        s++;
    } else if (*s == 'd') {
        f = game::kMinPerDay;
        s++;
    }
    if (*s) return false;
    v *= f;
    if (v > kRunMax) return false;
    minutes = static_cast<int32_t>(v);
    return true;
}

bool parseClock(const char* s, int32_t& minuteOfDay) {
    const char* colon = std::strchr(s, ':');
    if (!colon) {
        int32_t m = 0;
        if (!parseI32(s, m) || m < 0 || m >= game::kMinPerDay) return false;
        minuteOfDay = m;
        return true;
    }
    const size_t hl = static_cast<size_t>(colon - s);
    if (hl < 1 || hl > 2 || std::strlen(colon + 1) != 2) return false;
    int h = 0;
    for (size_t i = 0; i < hl; i++) {
        if (!isDigit(s[i])) return false;
        h = h * 10 + (s[i] - '0');
    }
    if (!isDigit(colon[1]) || !isDigit(colon[2])) return false;
    const int m = (colon[1] - '0') * 10 + (colon[2] - '0');
    if (h > 23 || m > 59) return false;
    minuteOfDay = h * 60 + m;
    return true;
}

size_t formatNumber(double v, bool exact, char* out) {
    char* p = out;
    if (std::isnan(v)) {
        std::memcpy(out, "nan", 4);
        return 3;
    }
    if (std::isinf(v)) {
        const char* t = v < 0 ? "-inf" : "inf";
        const size_t n = std::strlen(t);
        std::memcpy(out, t, n + 1);
        return n;
    }
    if (!exact && std::fabs(v) < 1e15) {
        const double a = std::fabs(v);
        uint64_t s = static_cast<uint64_t>(std::floor(a * 100 + 0.5));
        if (v < 0 && s) *p++ = '-';
        uint64_t ip = s / 100;
        int frac = static_cast<int>(s % 100);
        char tmp[24];
        int n = 0;
        do {
            tmp[n++] = static_cast<char>('0' + ip % 10);
            ip /= 10;
        } while (ip);
        while (n) *p++ = tmp[--n];
        if (frac) {
            *p++ = '.';
            *p++ = static_cast<char>('0' + frac / 10);
            if (frac % 10) *p++ = static_cast<char>('0' + frac % 10);
        }
        *p = 0;
        return static_cast<size_t>(p - out);
    }
    // Hex-Gleitkomma wie printf("%a"): [-]0x1.<hex>p<exp>
    uint64_t b = 0;
    std::memcpy(&b, &v, sizeof b);
    if (b >> 63) *p++ = '-';
    const int e = static_cast<int>((b >> 52) & 0x7FF);
    const uint64_t m = b & 0xFFFFFFFFFFFFFull;
    *p++ = '0';
    *p++ = 'x';
    if (e == 0 && m == 0) {
        std::memcpy(p, "0p+0", 5);
        return static_cast<size_t>(p - out) + 4;
    }
    *p++ = e ? '1' : '0';
    if (m) {
        *p++ = '.';
        int last = 0;
        char d[13];
        for (int k = 0; k < 13; k++) {
            const int nib = static_cast<int>((m >> (4 * (12 - k))) & 0xF);
            d[k] = "0123456789abcdef"[nib];
            if (nib) last = k + 1;
        }
        for (int k = 0; k < last; k++) *p++ = d[k];
    }
    *p++ = 'p';
    int ex = e ? e - 1023 : -1022;
    *p++ = ex < 0 ? '-' : '+';
    if (ex < 0) ex = -ex;
    char tmp[8];
    int n = 0;
    do {
        tmp[n++] = static_cast<char>('0' + ex % 10);
        ex /= 10;
    } while (ex);
    while (n) *p++ = tmp[--n];
    *p = 0;
    return static_cast<size_t>(p - out);
}

// --- Writer ---------------------------------------------------------------------------------

void Console::Writer::flush() {
    if (len_) o_.write(buf_, len_);
    len_ = 0;
}

Console::Writer& Console::Writer::ch(char c) {
    if (len_ == sizeof buf_) flush();
    buf_[len_++] = c;
    return *this;
}

Console::Writer& Console::Writer::str(const char* s) {
    while (*s) ch(*s++);
    return *this;
}

Console::Writer& Console::Writer::u32(uint32_t u) {
    char tmp[12];
    int n = 0;
    do {
        tmp[n++] = static_cast<char>('0' + u % 10);
        u /= 10;
    } while (u);
    while (n) ch(tmp[--n]);
    return *this;
}

Console::Writer& Console::Writer::i32(int32_t v) {
    if (v < 0) ch('-');
    return u32(v < 0 ? 0u - static_cast<uint32_t>(v) : static_cast<uint32_t>(v));
}

Console::Writer& Console::Writer::hex(uint32_t v) {
    str("0x");
    bool any = false;
    for (int k = 7; k >= 0; k--) {
        const uint32_t nib = (v >> (4 * k)) & 0xF;
        if (nib || any || k == 0) {
            ch("0123456789abcdef"[nib]);
            any = true;
        }
    }
    return *this;
}

Console::Writer& Console::Writer::num(double v, bool exact) {
    char tmp[kNumberMax];
    formatNumber(v, exact, tmp);
    return str(tmp);
}

Console::Writer& Console::Writer::clock(int32_t m) {
    m = ((m % game::kMinPerDay) + game::kMinPerDay) % game::kMinPerDay;
    const int h = m / 60, mi = m % 60;
    ch(static_cast<char>('0' + h / 10));
    ch(static_cast<char>('0' + h % 10));
    ch(':');
    ch(static_cast<char>('0' + mi / 10));
    ch(static_cast<char>('0' + mi % 10));
    return *this;
}

Console::Writer& Console::Writer::key(const char* k) {
    ch(' ');
    str(k);
    return ch('=');
}

void Console::Writer::end() {
    ch('\n');
    flush();
}

// --- Konsole --------------------------------------------------------------------------------

Console::Console(Balance& bal, Output& out, Host* host) : bal_(bal), out_(out), host_(host), w_(out) {
    const double st = bal_.schwierigkeit.stufe;
    level_ = (st >= 0 && st < game::kLevelEasy + 1 && game::validLevel(static_cast<int>(st))) ? static_cast<int>(st) : 0;
}

bool Console::setLevel(int level) {
    if (!game::validLevel(level)) return false;
    level_ = level;
    return true;
}

void Console::replyOk(const char* text) {
    w_.str("> ok");
    if (text && *text) w_.ch(' ').str(text);
    w_.end();
}

void Console::replyErr(const char* cmd, const char* msg) { w_.str("> err ").str(cmd).str(": ").str(msg).end(); }

void Console::line(const char* text) { w_.str(text).end(); }

void Console::feed(char c) {
    if (c == '\n' || c == '\r') {
        if (feedOverflow_) {
            replyErr("zeile", "zu lang");
        } else {
            feedBuf_[feedLen_] = 0;
            execute(feedBuf_);
        }
        feedLen_ = 0;
        feedOverflow_ = false;
        return;
    }
    if (feedLen_ < kLineMax) feedBuf_[feedLen_++] = c;
    else feedOverflow_ = true;
}

void Console::execute(const char* text) {
    size_t n = 0;
    while (text[n] && n <= kLineMax) n++;
    if (n > kLineMax) {
        replyErr("zeile", "zu lang");
        return;
    }
    std::memcpy(lineBuf_, text, n);
    lineBuf_[n] = 0;
    char* argv[kArgMax];
    int argc = 0;
    char* p = lineBuf_;
    for (;;) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') *p++ = 0;
        if (!*p) break;
        if (argc == kArgMax) {
            replyErr(argv[0], "zu viele Argumente");
            std::memset(lineBuf_, 0, n + 1);  // the line may hold a secret typed by mistake
            return;
        }
        argv[argc++] = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
    }
    if (argc == 0 || argv[0][0] == '#') return;
    dispatch(argc, argv);
    std::memset(lineBuf_, 0, n + 1);  // the line may hold a secret typed by mistake (firmware): do not keep it
}

void Console::dispatch(int argc, char** argv) {
    const char* c = argv[0];
    if (eq(c, "help")) cmdHelp();
    else if (eq(c, "info")) cmdInfo();
    else if (eq(c, "fmt")) cmdFmt(argc, argv);
    else if (eq(c, "start")) cmdStart(argc, argv, false);
    else if (eq(c, "reset")) cmdStart(argc, argv, true);
    else if (eq(c, "state")) cmdState();
    else if (eq(c, "get")) cmdGet(argc, argv);
    else if (eq(c, "set")) cmdSet(argc, argv);
    else if (eq(c, "act")) cmdAct(argc, argv);
    else if (eq(c, "time")) cmdTime(argc, argv);
    else if (eq(c, "evt")) cmdEvt(argc, argv);
    else if (eq(c, "B_L") || eq(c, "B_M") || eq(c, "B_R") || eq(c, "B_LR") || eq(c, "btn")) cmdButton(argc, argv);
    else if (!(host_ && host_->command(argc, argv, *this))) replyErr(c, "unbekannter Befehl (help)");
}

void Console::cmdHelp() {
    line("#begin help");
    for (const char* h : kHelp) line(h);
    if (host_) host_->help(*this);
    line("#end");
    replyOk();
}

void Console::cmdInfo() {
    w_.str("> ok").key("proto").i32(kProtocolVersion).key("leben").i32(started_ ? 1 : 0);
    w_.key("seed").u32(seed_);
    w_.key("schwierigkeit").str(levelName(level_)).key("start").clock(clock_);
    w_.key("evt").i32(evt_ ? 1 : 0).key("fmt").str(exact_ ? "exakt" : "dez").end();
}

void Console::cmdFmt(int argc, char** argv) {
    if (argc != 2 || !(eq(argv[1], "dez") || eq(argv[1], "exakt"))) {
        replyErr("fmt", "fmt dez|exakt");
        return;
    }
    exact_ = eq(argv[1], "exakt");
    w_.str("> ok").key("fmt").str(argv[1]).end();
}

bool Console::needLife(const char* cmd) {
    if (started_) return true;
    replyErr(cmd, "kein Leben (start)");
    return false;
}

// The checks before every command on the life: a life, a game minute, alive, no egg (eggOk: the egg is fine, for the lamp).
Refusal Console::gate(bool eggOk) const {
    if (!started_) return Refusal::NoLife;
    if (pet_.minute() < 0) return Refusal::NoMinute;
    if (pet_.dead()) return Refusal::Dead;
    if (pet_.mode() == game::kEgg && !eggOk) return Refusal::Egg;
    return Refusal::None;
}

namespace {

// Reply text of a refusal of gate() (the protocol texts, unchanged).
const char* gateText(Refusal r) {
    switch (r) {
        case Refusal::NoLife: return "kein Leben (start)";
        case Refusal::NoMinute: return "noch keine Spielminute (time run)";
        case Refusal::Dead: return "Tier ist tot";
        case Refusal::Egg: return "noch ein Ei";
        default: return "";
    }
}

// Reply text of a refusal by the rules of an action (after "> err act: <action>: "), the protocol texts, unchanged. buf takes
// the text built from the cause (medicine).
const char* refusalText(const ActResult& r, char* buf, size_t size) {
    switch (r.reason) {
        case Refusal::Full: return "nicht moeglich (satt)";
        case Refusal::CakeWeak: return "nicht moeglich (zu schwach)";
        case Refusal::PlayHp:
        case Refusal::PlayFitness:
        case Refusal::PlayHungry: return "nicht moeglich (HP, Fitness bzw. Satt zu niedrig)";
        case Refusal::BathClean: return "nicht moeglich (sauber genug)";
        case Refusal::NoPoop: return "kein Haeufchen";
        case Refusal::PoopIndex: return "Index ausserhalb";
        case Refusal::MedicineDeficit:
            if (size < 32) return "abgelehnt";
            std::strcpy(buf, "abgelehnt (");
            std::strcat(buf, causeName(r.cause));
            std::strcat(buf, ")");
            return buf;
        case Refusal::MedicineNotSick:
        case Refusal::MedicineActive: return "nicht moeglich (nicht krank bzw. wirkt noch)";
        case Refusal::LightAlreadyOff: return "nicht moeglich (schon aus)";
        case Refusal::LightAlreadyOn: return "nicht moeglich (schon an)";
        case Refusal::AlreadyInDaycare: return "schon in Betreuung";
        case Refusal::NotInDaycare: return "nicht in Betreuung";
        case Refusal::DaycareTooShort: return "noch nicht moeglich (Mindestdauer)";
        case Refusal::NoDaycare: return "keine Betreuung auf Leicht";
        default: return "";
    }
}

}  // namespace

bool Console::needMinute(const char* cmd) {
    const Refusal r = gate(false);
    if (r == Refusal::None) return true;
    replyErr(cmd, gateText(r));
    return false;
}

void Console::beginLife() {
    bal_.schwierigkeit.stufe = level_;
    game::compile(bal_, rules_);
    rng_.seed(seed_);
    pet_.start(rules_, rng_, clock_);
    started_ = true;
    lifeCount_++;
    word_ = 0;
    wordValid_ = false;
}

void Console::begin(uint32_t seed, int32_t clockMinute) {
    seed_ = seed;
    clock_ = ((clockMinute % game::kMinPerDay) + game::kMinPerDay) % game::kMinPerDay;  // minute of the day 0-1439
    beginLife();
}

void Console::startLife() {
    beginLife();
    w_.str("> ok").key("seed").u32(seed_);
    w_.key("schwierigkeit").str(levelName(level_)).key("uhr").clock(clock_);
    w_.key("enden");
    for (int s = 0; s <= game::kStageCount; s++) {
        if (s) w_.ch(',');
        w_.i32(pet_.stageEnd(s));
    }
    w_.key("gesamt").i32(pet_.total());
    status(w_);
    w_.end();
}

void Console::cmdStart(int argc, char** argv, bool reset) {
    const char* cmd = argv[0];
    if (reset) {
        if (argc != 1) {
            replyErr(cmd, "reset ohne Argumente");
            return;
        }
        startLife();
        return;
    }
    uint32_t seed = seed_;
    int level = level_;
    int32_t clock = clock_;
    for (int i = 1; i < argc; i++) {
        char* a = argv[i];
        char* v = std::strchr(a, '=');
        if (!v) {
            replyErr(cmd, "Argument name=wert erwartet (seed, stufe, uhr)");
            return;
        }
        *v++ = 0;
        if (eq(a, "seed")) {
            if (!parseU32(v, seed)) {
                replyErr(cmd, "seed: Ganzzahl 0-4294967295 erwartet");
                return;
            }
        } else if (eq(a, "stufe")) {
            if (!parseLevel(v, level)) {
                replyErr(cmd, "stufe: leicht, normal, schwer, ultra bzw. 0-2");
                return;
            }
        } else if (eq(a, "uhr")) {
            if (!parseClock(v, clock)) {
                replyErr(cmd, "uhr: hh:mm bzw. Minute 0-1439");
                return;
            }
        } else {
            replyErr(cmd, "unbekanntes Argument (seed, stufe, uhr)");
            return;
        }
    }
    seed_ = seed;
    level_ = level;
    clock_ = clock;
    startLife();
}

uint32_t Console::stateWord() const {
    const game::MinuteInfo& in = pet_.info();
    uint32_t w = static_cast<uint32_t>(in.mode0 & 7) << kBitMode0;
    w |= static_cast<uint32_t>(pet_.mode() & 7) << kBitMode;
    if (in.schon) w |= 1u << kBitSchon;
    if (pet_.lampOn()) w |= 1u << kBitLight;
    if (pet_.restlessNight()) w |= 1u << kBitRestless;
    if (pet_.alone()) w |= 1u << kBitAlone;
    for (int c = 0; c < game::kCauseCount; c++) {
        if (pet_.deficit(c)) w |= 1u << (kBitDeficit + c);
        if (pet_.deficitStrong(c)) w |= 1u << (kBitStrong + c);
    }
    if (pet_.poopCount() > 0) w |= 1u << kBitPoop;
    if (pet_.canMedicine()) w |= 1u << kBitMedicine;
    if (pet_.medicineBlockedBy() >= 0) w |= 1u << kBitMedRefused;
    for (int k = 0; k < watchCount_; k++) {
        const double v = watchVar_[k] == kValHp     ? pet_.hp
                         : watchVar_[k] == kValSatt ? pet_.satt
                         : watchVar_[k] == kValFit  ? pet_.fit
                         : watchVar_[k] == kValSpass ? pet_.spass
                                                     : pet_.hyg;
        if (v < watchThr_[k]) w |= 1u << (kBitWatch + k);
    }
    return w;
}

void Console::emitEvents(const game::MinuteInfo& in, int stageBefore, uint32_t word) {
    if (!evt_) return;
    const int32_t m = in.minute;
    auto ev = [this, m](const char* name) -> Writer& { return w_.str("#evt ").i32(m).ch(' ').str(name); };
    if (pet_.stage() != stageBefore) {
        if (stageBefore == 0) ev("schlupf").end();
        ev("stufe").ch(' ').i32(pet_.stage()).end();
    }
    if (in.poopPlanned > 0) ev("haeufchen_plan").ch(' ').i32(in.poopPlanned).end();
    if (in.poopAppeared) ev("haeufchen").ch(' ').i32(pet_.poopCount()).end();
    if (in.poopWaits) ev("haeufchen_wartet").end();
    if (in.poopExpired) ev("haeufchen_verfallen").end();
    if (in.poopSkipped) ev("haeufchen_voll").end();
    if (in.illness) ev("krank").end();
    if (in.napStart) ev("nickerchen").end();
    if (in.nightStart) ev("nachtschlaf").end();
    if (in.died) ev("tod").ch(' ').i32(pet_.cause()).end();
    else if (!pet_.alive()) ev("engel").end();
    if (!wordValid_ || word != wordSent_) {
        ev("zustand").ch(' ').hex(word).end();
        wordSent_ = word;
        wordValid_ = true;
    }
}

// Ein Minuten-Schritt, gemeinsam fuer runMinutes (time run/warp) und advance(): begrenzen,
// tick, Zustandswort, Ereignisse (wenn nicht silent und evt an). Nur aufrufen, solange alive().
Console::MinuteStep Console::stepMinute(bool silent) {
    // Aktionen begrenzen nicht sofort (wie im Simulator erst nach dem Blick): vor der
    // naechsten Minute auf 0-100 begrenzen. Auf schon begrenzten Werten ohne Wirkung.
    pet_.clampAll();
    MinuteStep s;
    const uint32_t r0 = rng_.state();
    s.stageBefore = pet_.stage();
    s.wordBefore = word_;
    const game::MinuteInfo& in = pet_.tick();
    s.drew = rng_.state() != r0;
    word_ = stateWord();
    if (!silent) emitEvents(in, s.stageBefore, word_);
    if (minuteHook_ != nullptr) minuteHook_();
    return s;
}

int32_t Console::catchUp(int32_t minutes, bool powered) {
    if (!started_ || minutes <= 0) return 0;
    if (powered) {
        int32_t ran = 0;
        while (ran < minutes && pet_.alive()) {
            stepMinute(false);
            ran++;
        }
        return ran;
    }
    if (!pet_.alive()) return 0;
    pet_.clampAll();  // actions do not limit the values at once (see stepMinute)
    const game::OffReport rep = pet_.restOff(minutes);
    word_ = stateWord();
    emitOff(rep);
    return rep.minutes;
}

// "#evt <minute> aus dauer=<min> haeufchen=<new heaps> wach=<0|1> betreuung_ende=<0|1>" and, if it changed, the state word.
void Console::emitOff(const game::OffReport& rep) {
    if (!evt_) return;
    w_.str("#evt ").i32(pet_.minute()).str(" aus").key("dauer").i32(rep.minutes).key("haeufchen").i32(rep.poops);
    w_.key("wach").i32(rep.woke ? 1 : 0).key("betreuung_ende").i32(rep.daycareEnded ? 1 : 0).end();
    if (!wordValid_ || word_ != wordSent_) {
        w_.str("#evt ").i32(pet_.minute()).str(" zustand ").hex(word_).end();
        wordSent_ = word_;
        wordValid_ = true;
    }
}

void Console::save(SaveData& out, uint32_t flags, uint32_t stamp) const {
    out.magic = kSaveMagic;
    out.version = kSaveVersion;
    out.flags = flags;
    out.stamp = stamp;
    out.seed = seed_;
    out.clock = static_cast<uint32_t>(clock_);
    out.level = static_cast<uint32_t>(level_);
    out.rngState = rng_.state();
    out.lifeCount = lifeCount_;
    out.started = started_ ? 1u : 0u;
    out.word = word_;
    out.wordSent = wordSent_;
    out.wordValid = wordValid_ ? 1u : 0u;
    pet_.snapshot(out.pet);
    out.checksum = saveChecksum(out);
}

SaveStatus Console::restore(const SaveData& in) {
    if (in.magic != kSaveMagic) return SaveStatus::BadMagic;
    if (in.version != kSaveVersion) return SaveStatus::BadVersion;
    if (in.checksum != saveChecksum(in)) return SaveStatus::BadChecksum;
    if (in.started > 1 || in.wordValid > 1 || in.level > static_cast<uint32_t>(game::kLevelEasy) ||
        !game::validLevel(static_cast<int>(in.level)) ||
        in.clock >= static_cast<uint32_t>(game::kMinPerDay)) {
        return SaveStatus::Invalid;
    }
    // the rules come from the balancing and the saved level; the pet attaches to them (and takes the old ones back on failure)
    const int oldLevel = level_;
    bal_.schwierigkeit.stufe = static_cast<double>(in.level);
    game::compile(bal_, rules_);
    if (!pet_.restore(in.pet, rules_, rng_)) {
        bal_.schwierigkeit.stufe = oldLevel;
        game::compile(bal_, rules_);
        return SaveStatus::Invalid;
    }
    seed_ = in.seed;
    clock_ = static_cast<int32_t>(in.clock);
    level_ = static_cast<int>(in.level);
    rng_.seed(in.rngState);
    lifeCount_ = in.lifeCount;
    started_ = in.started == 1;
    word_ = in.word;
    wordSent_ = in.wordSent;
    wordValid_ = in.wordValid == 1;
    return SaveStatus::Ok;
}

void Console::runMinutes(const RunOpts& o) {
    int32_t ran = 0;
    const char* stop = "ziel";
    for (;;) {
        const MinuteStep step = stepMinute(o.silent);
        const game::MinuteInfo& in = pet_.info();
        const int s0 = step.stageBefore;
        const uint32_t w0 = step.wordBefore;
        const bool drew = step.drew;
        ran++;
        if (in.died) {
            stop = "tod";
            break;
        }
        if (!pet_.alive()) {
            stop = "ende";
            break;
        }
        if (!o.silent && o.stopMask) {
            const char* hit = nullptr;
            if ((o.stopMask & kStopRng) && drew) hit = "rng";
            else if ((o.stopMask & kStopPoop) && in.poopAppeared) hit = "haeufchen";
            else if ((o.stopMask & kStopIll) && in.illness) hit = "krank";
            else if ((o.stopMask & kStopSleep) && (in.napStart || in.nightStart)) hit = "schlaf";
            else if ((o.stopMask & kStopStage) && pet_.stage() != s0) hit = "stufe";
            else if ((o.stopMask & kStopWord) && word_ != w0) hit = "zustand";
            if (hit) {
                stop = hit;
                break;
            }
        }
        if (o.target >= 0 && in.minute >= o.target) break;
        // Wuerfel des Test-Kinds: eine Zufallszahl je Minute verwerfen (gemeinsamer Strom)
        if (o.drawFrom >= 0 && in.minute >= o.drawFrom) rng_.next();
    }
    w_.str("> ok").key("stop").str(stop).key("lief").i32(ran);
    status(w_);
    w_.end();
}

void Console::status(Writer& w) {
    const game::Pet& p = pet_;
    w.key("min").i32(p.minute()).key("stufe").i32(p.stage()).key("modus").i32(p.mode());
    w.key("hp").num(p.hp, exact_).key("satt").num(p.satt, exact_).key("fit").num(p.fit, exact_);
    w.key("spass").num(p.spass, exact_).key("hyg").num(p.hyg, exact_);
    w.key("haeufchen").i32(p.poopCount()).key("licht").i32(p.lampOn() ? 1 : 0).key("krank").i32(p.sick() ? 1 : 0);
    w.key("kann");
    canLetters(w);
    w.key("medizin_grund").str(causeName(p.minute() >= 0 && !p.dead() && p.mode() != game::kEgg ? p.medicineBlockedBy() : -1));
    w.key("zustand").hex(word_).key("rng").hex(rng_.state());
    w.key("tot").i32(p.dead() ? 1 : 0).key("ende").i32(p.endMinute()).key("ursache").i32(p.cause());
}

// Moegliche Aktionen als Buchstaben: M Medizin, B Baden, F Fuettern, S Spielen, K Kuchen,
// L Licht aus, E Licht an (ein), H Abholen aus der Betreuung, R Spielen waere ruhiges Spiel
// (nur zusammen mit S); "-" = keine bzw. keine Spielminute (Ei, tot, vor der ersten Minute).
void Console::canLetters(Writer& w) {
    const game::Pet& p = pet_;
    int n = 0;
    if (p.minute() >= 0 && !p.dead() && p.mode() != game::kEgg) {
        const bool play = p.canPlay();
        const bool can[] = {p.canMedicine(), p.canBath(),     p.canFeed(),    play,
                            p.canCake(),     p.canLightOff(), p.canLightOn(), p.canDaycareEnd(),
                            play && p.playIsQuiet()};
        for (int k = 0; k < 9; k++) {
            if (can[k]) {
                w.ch("MBFSKLEHR"[k]);
                n++;
            }
        }
    }
    if (!n) w.ch('-');
}

int Console::petValueIndex(const char* name) {
    for (int v = 0; v < kValCount; v++) {
        if (eq(name, kValueNames[v])) return v;
    }
    return -1;
}

double* Console::petValue(int v) {
    switch (v) {
        case kValHp:
            return &pet_.hp;
        case kValSatt:
            return &pet_.satt;
        case kValFit:
            return &pet_.fit;
        case kValSpass:
            return &pet_.spass;
        default:
            return &pet_.hyg;
    }
}

namespace {
const char* const kStateNames[] = {"min",    "tag",     "uhr",   "stufe",  "modus",       "hp",      "satt",
                                   "fit",    "spass",   "hyg",   "haeufchen", "licht",    "krank",   "medizin_bis",
                                   "medizin_grund", "unruhig", "allein", "mangel", "mangel_stark", "kann", "zustand",
                                   "rng",    "tot",     "ende",  "ursache", "gesamt", "enden", "seed", "schwierigkeit",
                                   "start"};
}

bool Console::value(const char* name, Writer& w) {
    const game::Pet& p = pet_;
    if (eq(name, "seed")) {
        w.str(name).ch('=').u32(seed_);
        return true;
    }
    if (eq(name, "schwierigkeit")) {
        w.str(name).ch('=').str(levelName(level_));
        return true;
    }
    if (eq(name, "start")) {
        w.str(name).ch('=').clock(clock_);
        return true;
    }
    if (eq(name, "rng")) {
        w.str(name).ch('=').hex(rng_.state());
        return true;
    }
    bool known = false;
    for (const char* s : kStateNames) known = known || eq(s, name);
    if (!known || !started_) return false;
    w.str(name).ch('=');
    const int v = petValueIndex(name);
    if (v >= 0) {
        w.num(*petValue(v), exact_);
    } else if (eq(name, "min")) {
        w.i32(p.minute());
    } else if (eq(name, "tag")) {
        w.i32(p.minute() >= 0 ? p.info().day : 0);
    } else if (eq(name, "uhr")) {
        w.clock(p.minute() >= 0 ? p.info().mod : clock_ + p.clockOffset());
    } else if (eq(name, "stufe")) {
        w.i32(p.stage());
    } else if (eq(name, "modus")) {
        w.i32(p.mode());
    } else if (eq(name, "haeufchen")) {
        w.i32(p.poopCount());
    } else if (eq(name, "licht")) {
        w.i32(p.lampOn() ? 1 : 0);
    } else if (eq(name, "krank")) {
        w.i32(p.sick() ? 1 : 0);
    } else if (eq(name, "medizin_bis")) {
        w.num(p.buffUntil(), exact_);
    } else if (eq(name, "medizin_grund")) {
        w.str(causeName(p.minute() >= 0 && !p.dead() && p.mode() != game::kEgg ? p.medicineBlockedBy() : -1));
    } else if (eq(name, "unruhig")) {
        w.i32(p.restlessNight() ? 1 : 0);
    } else if (eq(name, "allein")) {
        w.i32(p.alone() ? 1 : 0);
    } else if (eq(name, "mangel")) {
        uint32_t m = 0;
        for (int c = 0; c < game::kCauseCount; c++) m |= p.deficit(c) ? 1u << c : 0u;
        w.hex(m);
    } else if (eq(name, "mangel_stark")) {
        uint32_t m = 0;
        for (int c = 0; c < game::kCauseCount; c++) m |= p.deficitStrong(c) ? 1u << c : 0u;
        w.hex(m);
    } else if (eq(name, "kann")) {
        canLetters(w);
    } else if (eq(name, "zustand")) {
        w.hex(word_);
    } else if (eq(name, "tot")) {
        w.i32(p.dead() ? 1 : 0);
    } else if (eq(name, "ende")) {
        w.i32(p.endMinute());
    } else if (eq(name, "ursache")) {
        w.i32(p.cause());
    } else if (eq(name, "gesamt")) {
        w.i32(p.total());
    } else if (eq(name, "enden")) {
        for (int s = 0; s <= game::kStageCount; s++) {
            if (s) w.ch(',');
            w.i32(p.stageEnd(s));
        }
    }
    return true;
}

void Console::cmdState() {
    if (!needLife("state")) return;
    line("#begin state");
    for (const char* n : kStateNames) {
        value(n, w_);
        w_.end();
    }
    line("#end");
    replyOk();
}

void Console::cmdGet(int argc, char** argv) {
    if (argc == 1) {
        if (!started_) {
            replyOk("leben=0");
            return;
        }
        w_.str("> ok");
        status(w_);
        w_.end();
        return;
    }
    if (argc != 2) {
        replyErr("get", "get [name]");
        return;
    }
    const char* name = argv[1];
    // Name pruefen, bevor etwas geschrieben wird
    bool known = eq(name, "seed") || eq(name, "schwierigkeit") || eq(name, "start") || eq(name, "rng");
    bool pet = false;
    for (const char* s : kStateNames) pet = pet || eq(s, name);
    if (known || pet) {
        if (!known && !started_) {
            replyErr("get", "kein Leben (start)");
            return;
        }
        w_.str("> ok ");
        value(name, w_);
        w_.end();
        return;
    }
    char buf[64];
    if (host_ && host_->getParam(name, exact_, buf, sizeof buf)) {
        w_.str("> ok ").str(name).ch('=').str(buf).end();
        return;
    }
    replyErr("get", "unbekannter Name");
}

void Console::cmdSet(int argc, char** argv) {
    if (argc != 3) {
        replyErr("set", "set <name> <wert>");
        return;
    }
    const char* name = argv[1];
    const char* text = argv[2];
    const int v = petValueIndex(name);
    if (v >= 0) {
        if (!needLife("set")) return;
        double x = 0;
        if (!parseNumber(text, x)) {
            replyErr("set", "Zahl erwartet");
            return;
        }
        if (!(x >= 0 && x <= 100)) {
            replyErr("set", "ausserhalb 0..100");
            return;
        }
        *petValue(v) = x;
        w_.str("> ok ").str(name).ch('=').num(x, exact_).end();
        return;
    }
    if (eq(name, "rng") || eq(name, "seed")) {
        uint32_t u = 0;
        if (!parseU32(text, u)) {
            replyErr("set", "Ganzzahl 0-4294967295 bzw. 0x... erwartet");
            return;
        }
        if (eq(name, "rng")) rng_.seed(u);
        else seed_ = u;
        w_.str("> ok ").str(name).ch('=').hex(u).end();
        return;
    }
    char msg[96] = {};
    const Host::SetResult r = host_ ? host_->setParam(name, text, msg, sizeof msg) : Host::kSetUnknown;
    if (r == Host::kSetOk) {
        const double st = bal_.schwierigkeit.stufe;
        if (st >= 0 && st < game::kLevelEasy + 1 && game::validLevel(static_cast<int>(st))) level_ = static_cast<int>(st);
        bal_.schwierigkeit.stufe = level_;
        game::compile(bal_, rules_);
        w_.str("> ok ").str(name).ch('=').str(text).end();
    } else if (r == Host::kSetInvalid) {
        replyErr("set", msg[0] ? msg : "ungueltiger Wert");
    } else {
        replyErr("set", "unbekannter Name");
    }
}

void Console::cmdAct(int argc, char** argv) {
    if (argc < 2) {
        replyErr("act", "act <aktion> (help)");
        return;
    }
    struct ActName {
        const char* name;
        Action act;
        bool arg;  // ein optionales Argument
    };
    static const ActName kActs[] = {{"blick", Action::Look, false},        {"fuettern", Action::Feed, false},
                                    {"kuchen", Action::Cake, false},       {"spielen", Action::Play, true},
                                    {"baden", Action::Bath, false},        {"sauber", Action::Clean, true},
                                    {"medizin", Action::Medicine, false},  {"licht", Action::LightOff, false},
                                    {"licht_aus", Action::LightOff, false}, {"licht_an", Action::LightOn, false},
                                    {"abgabe", Action::DaycareIn, false},  {"betreuung", Action::DaycareIn, false},
                                    {"abholen", Action::DaycareOut, false}, {"wecken", Action::Wake, false}};
    const char* a = argv[1];
    const ActName* an = nullptr;
    for (const ActName& x : kActs) {
        if (eq(a, x.name)) an = &x;
    }
    if (!an) {
        replyErr("act", "unbekannte Aktion (help)");
        return;
    }
    if (argc > (an->arg ? 3 : 2)) {
        replyErr("act", "zu viele Argumente");
        return;
    }
    double skill = 1;  // spielen: Geschick des Minispiels (Ergebnis 0-1)
    int32_t q = -1;    // sauber: Index des Haeufchens, Standard das juengste
    if (argc == 3 && an->act == Action::Play && !(parseNumber(argv[2], skill) && skill >= 0 && skill <= 1)) {
        replyErr("act", "spielen: Geschick 0-1 erwartet");
        return;
    }
    if (argc == 3 && an->act == Action::Clean && !(parseI32(argv[2], q) && q >= 0)) {
        replyErr("act", "sauber: Index ab 0 erwartet");
        return;
    }
    const ActResult r = act(an->act, skill, q);
    if (r.reason == Refusal::NoLife || r.reason == Refusal::NoMinute || r.reason == Refusal::Dead || r.reason == Refusal::Egg) {
        replyErr("act", gateText(r.reason));
        return;
    }
    if (!r.done) {
        char why[32];  // Medizin: das fehlende Beduerfnis nennen (wie medizin_grund)
        const char* deny = refusalText(r, why, sizeof why);
        w_.str("> err act: ").str(a).str(": ").str(deny).end();
        return;
    }
    w_.str("> ok").key("act").str(a).key("geweckt").i32(r.woke ? 1 : 0);
    status(w_);
    w_.end();
}

ActResult Console::refuse(Refusal reason, int cause) const {
    ActResult r;
    r.reason = reason;
    r.cause = static_cast<int8_t>(cause);
    return r;
}

ActResult Console::check(Action action, int index) const {
    const bool lamp = action == Action::LightOff || action == Action::LightOn || action == Action::LightToggle;
    const Refusal gateReason = gate(lamp);  // the egg takes no care, only the lamp is a state of the room
    if (gateReason != Refusal::None) return refuse(gateReason);
    const game::Pet& p = pet_;
    if (action == Action::LightToggle) action = p.lampOn() ? Action::LightOff : Action::LightOn;
    if (action == Action::Clean && index < 0) index = p.poopCount() - 1;
    const bool asleep = p.asleep();
    auto deny = [&](Refusal reason, int cause = -1) {
        ActResult d = refuse(reason, cause);
        d.asleep = asleep;
        return d;
    };
    // Refusals of the rules of the action
    switch (action) {
        case Action::Feed:
            if (!p.canFeed()) return deny(Refusal::Full);
            break;
        case Action::Cake:
            // the conditions of Pet::canCake(), HP first: too weak wins over too full
            if (p.hp < rules_.kuchenAbHp) return deny(Refusal::CakeWeak);
            if (!p.canCake()) return deny(Refusal::Full);
            break;
        case Action::Play:
            if (!p.canPlay()) {
                // the first cause in the order HP, fitness, satiety (the conditions of Pet::canPlay)
                if (!(p.hp >= rules_.playHp || rules_.quietSpass > 0)) return deny(Refusal::PlayHp);
                if (p.fit < rules_.playFit) return deny(Refusal::PlayFitness);
                return deny(Refusal::PlayHungry);
            }
            break;
        case Action::Bath:
            if (!p.canBath()) return deny(Refusal::BathClean);
            break;
        case Action::Clean:
            if (p.poopCount() == 0) return deny(Refusal::NoPoop);
            if (index >= p.poopCount()) return deny(Refusal::PoopIndex);
            break;
        case Action::CleanAll:
            if (p.poopCount() == 0) return deny(Refusal::NoPoop);
            break;
        case Action::Medicine:
            if (p.medicineBlockedBy() >= 0) return deny(Refusal::MedicineDeficit, p.medicineBlockedBy());
            if (!p.canMedicine()) return deny(p.sick() ? Refusal::MedicineActive : Refusal::MedicineNotSick);
            break;
        case Action::LightOff:
            if (!p.canLightOff()) return deny(Refusal::LightAlreadyOff);
            break;
        case Action::LightOn:
            if (!p.canLightOn()) return deny(Refusal::LightAlreadyOn);
            break;
        case Action::DaycareIn:
            if (rules_.easy) return deny(Refusal::NoDaycare);
            if (p.mode() == game::kDaycare) return deny(Refusal::AlreadyInDaycare);
            break;
        case Action::DaycareOut:
            if (p.mode() != game::kDaycare) return deny(Refusal::NotInDaycare);
            if (!p.canDaycareEnd()) return deny(Refusal::DaycareTooShort);
            break;
        default:
            break;
    }
    ActResult r;
    r.done = true;
    r.asleep = asleep;
    return r;
}

ActResult Console::act(Action action, double skill, int index) {
    ActResult r = check(action, index);
    game::Pet& p = pet_;
    if (!r.done) {
        // A sleeping pet (nap or night sleep) is woken by feed, cake, bath, play and medicine even when the action is refused (the awake
        // pet then shakes its head). An executed cleaning wakes it too (Pet::clean), but a refused cleaning (no heap) leaves it asleep.
        // asleep is false for a refusal of the gate.
        const bool wakesWhenRefused = action == Action::Feed || action == Action::Cake || action == Action::Bath || action == Action::Play ||
                                      action == Action::Medicine;
        if (r.asleep && wakesWhenRefused) r.woke = p.wake();
        return r;
    }
    if (action == Action::LightToggle) action = p.lampOn() ? Action::LightOff : Action::LightOn;
    if (action == Action::Clean && index < 0) index = p.poopCount() - 1;
    switch (action) {
        case Action::Look:
            p.noteLook();
            break;
        case Action::Feed:
            r.woke = p.feed();
            break;
        case Action::Cake:
            r.woke = p.cake();
            break;
        case Action::Play:
            r.woke = p.play(skill);
            break;
        case Action::Bath:
            r.woke = p.bath();
            break;
        case Action::Clean:
            r.woke = p.clean(index);
            break;
        case Action::CleanAll:
            while (p.poopCount() > 0) r.woke = p.clean(p.poopCount() - 1) || r.woke;
            break;
        case Action::Medicine:
            r.woke = p.giveMedicine();
            break;
        case Action::LightOff:
            p.lightOff();
            break;
        case Action::LightOn:
            p.lightOn();
            break;
        case Action::DaycareIn:
            p.daycareStart();
            break;
        case Action::DaycareOut:
            p.daycareEnd();
            break;
        case Action::Wake:
            r.woke = p.wake();
            break;
        case Action::LightToggle:  // resolved above
            break;
    }
    return r;
}

ActResult Console::bookPlay(double skill) {
    const Refusal gateReason = gate(false);
    if (gateReason != Refusal::None) return refuse(gateReason);
    ActResult r;
    r.done = true;
    r.asleep = pet_.asleep();
    r.woke = pet_.play(skill);
    pet_.clampAll();  // unlike the actions of act(): no rule has made sure that the values stay in range
    return r;
}

void Console::cmdTime(int argc, char** argv) {
    if (argc == 1) {
        if (!needLife("time")) return;
        const game::Pet& p = pet_;
        w_.str("> ok").key("min").i32(p.minute()).key("tag").i32(p.minute() >= 0 ? p.info().day : 0);
        w_.key("uhr").clock(p.minute() >= 0 ? p.info().mod : clock_ + p.clockOffset()).end();
        return;
    }
    const char* sub = argv[1];
    const bool run = eq(sub, "run"), warp = eq(sub, "warp");
    if (eq(sub, "off")) {
        cmdTimeOff(argc, argv);
        return;
    }
    if (!run && !warp) {
        if (!(host_ && host_->command(argc, argv, *this))) replyErr("time", "Unterbefehl unbekannt bzw. nicht verfuegbar (run, warp, off)");
        return;
    }
    if (!needLife("time")) return;
    if (!pet_.alive()) {
        replyErr("time", pet_.dead() ? "Tier ist tot" : "Leben zu Ende (Engel)");
        return;
    }
    const int32_t cur = pet_.minute();
    RunOpts o;
    o.silent = warp;
    int i = 2;
    if (i < argc && !eq(argv[i], "until") && !eq(argv[i], "draw")) {
        int32_t d = 0;
        if (!parseDuration(argv[i], d) || d < 1) {
            replyErr("time", "Dauer erwartet (90, 90m, 2h, 3d; mindestens 1 Minute)");
            return;
        }
        o.target = cur + d;
        i++;
    }
    if (warp) {
        if (o.target < 0 || i != argc) {
            replyErr("time", "time warp <dauer>");
            return;
        }
        runMinutes(o);
        return;
    }
    if (i < argc && eq(argv[i], "until")) {
        i++;
        int n = 0;
        for (; i < argc && !eq(argv[i], "draw"); i++, n++) {
            const char* c = argv[i];
            if (isDigit(c[0])) {
                int32_t m = 0;
                if (!parseI32(c, m)) {
                    replyErr("time", "until: Spielminute erwartet");
                    return;
                }
                if (m <= cur) {
                    replyErr("time", "until: Spielminute liegt nicht in der Zukunft");
                    return;
                }
                if (o.target < 0 || m < o.target) o.target = m;
                continue;
            }
            uint32_t bit = 0;
            for (const StopName& s : kStopNames) {
                if (eq(c, s.name)) bit = s.bit;
            }
            if (!bit) {
                replyErr("time", "until: unbekannte Bedingung (Minute, rng, haeufchen, krank, schlaf, stufe, zustand)");
                return;
            }
            o.stopMask |= bit;
        }
        if (n == 0) {
            replyErr("time", "until ohne Bedingung");
            return;
        }
    }
    if (i < argc && eq(argv[i], "draw")) {
        int32_t from = 0;
        if (i + 1 >= argc || !parseI32(argv[i + 1], from) || from < 0) {
            replyErr("time", "draw <ab-Minute> erwartet");
            return;
        }
        o.drawFrom = from;
        i += 2;
    }
    if (i != argc) {
        replyErr("time", "unerwartetes Argument");
        return;
    }
    if (o.target < 0 && o.stopMask == 0) {
        replyErr("time", "time run <dauer> bzw. time run until <bedingung>");
        return;
    }
    runMinutes(o);
}

// time off <dauer>: the device was off for that long (Console::catchUp(minutes, false)); reply like time run with stop=aus.
void Console::cmdTimeOff(int argc, char** argv) {
    int32_t d = 0;
    if (argc != 3 || !parseDuration(argv[2], d) || d < 1) {
        replyErr("time", "time off <dauer> (90, 90m, 2h, 3d; mindestens 1 Minute)");
        return;
    }
    if (!needLife("time")) return;
    if (!pet_.alive()) {
        replyErr("time", pet_.dead() ? "Tier ist tot" : "Leben zu Ende (Engel)");
        return;
    }
    const int32_t ran = catchUp(d, false);
    w_.str("> ok").key("stop").str("aus").key("lief").i32(ran);
    status(w_);
    w_.end();
}

void Console::cmdEvt(int argc, char** argv) {
    if (argc == 1) {
        w_.str("> ok").key("evt").i32(evt_ ? 1 : 0).key("unter");
        if (!watchCount_) w_.ch('-');
        for (int k = 0; k < watchCount_; k++) {
            if (k) w_.ch(',');
            w_.str(kValueNames[watchVar_[k]]).ch('<').num(watchThr_[k], exact_);
        }
        w_.end();
        return;
    }
    if (argc == 2 && (eq(argv[1], "on") || eq(argv[1], "off"))) {
        evt_ = eq(argv[1], "on");
        wordValid_ = false;
        w_.str("> ok").key("evt").i32(evt_ ? 1 : 0).end();
        return;
    }
    if (eq(argv[1], "unter")) {
        if (argc == 3 && eq(argv[2], "aus")) {
            watchCount_ = 0;
            wordValid_ = false;
            replyOk("unter=-");
            return;
        }
        const int v = argc == 4 ? petValueIndex(argv[2]) : -1;
        double thr = 0;
        if (v < 0 || !parseNumber(argv[3], thr)) {
            replyErr("evt", "evt unter <hp|satt|fit|spass|hyg> <schwelle> bzw. evt unter aus");
            return;
        }
        if (watchCount_ == kWatchMax) {
            replyErr("evt", "hoechstens 4 Schwellen (evt unter aus)");
            return;
        }
        watchVar_[watchCount_] = v;
        watchThr_[watchCount_] = thr;
        w_.str("> ok").key("unter").i32(watchCount_).end();
        watchCount_++;
        wordValid_ = false;
        return;
    }
    replyErr("evt", "evt on|off, evt unter <wert> <schwelle>, evt unter aus");
}

void Console::cmdButton(int argc, char** argv) {
    const char* cmd = argv[0];
    int i = 1;
    Button b = Button::kL;
    const char* name = cmd;
    if (eq(cmd, "btn")) {
        if (argc < 2) {
            replyErr(cmd, "btn <L|M|R|LR> [ms]");
            return;
        }
        name = argv[1];
        i = 2;
    } else {
        name = cmd + 2;  // hinter "B_"
    }
    if (eq(name, "L")) b = Button::kL;
    else if (eq(name, "M")) b = Button::kM;
    else if (eq(name, "R")) b = Button::kR;
    else if (eq(name, "LR")) b = Button::kLR;
    else {
        replyErr(cmd, "Taste L, M, R bzw. LR");
        return;
    }
    uint32_t ms = 100;
    if (i < argc) {
        if (!parseU32(argv[i], ms) || ms < 1 || ms > 60000) {
            replyErr(cmd, "Dauer 1-60000 ms erwartet");
            return;
        }
        i++;
    }
    if (i != argc) {
        replyErr(cmd, "zu viele Argumente");
        return;
    }
    if (host_ && host_->button(b, ms)) {
        replyOk();
        return;
    }
    replyErr(cmd, "im SIL nicht verfuegbar (kein Menue-Modell; Tasten kommen mit der Firmware)");
}

}  // namespace console
}  // namespace tama
