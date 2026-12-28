// Tests: Konsolen-Protokoll (src/core/console), Test-Kind ueber das Protokoll, Replay.
//
// Die Konsole laeuft im selben Prozess (Session bzw. LoopbackTransport); dieselben Befehle
// spricht pflege_sim --console auf stdin/stdout.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "src/core/console/console.h"
#include "src/core/rng/rng.h"
#include "tools/sim/config.h"
#include "tools/sim/kid.h"
#include "tools/sim/proto.h"
#include "tools/sim/sim.h"
#include "tools/sim/sim_console.h"
#include "tools/sim/test_session.h"
#include "tools/sim/test_util.h"

namespace tama {
namespace test {

namespace {

// Session, field(), fieldInt(): test_session.h

void testNumbers() {
    struct D {
        const char* s;
        double v;
    };
    const D ds[] = {{"0", 0},       {"42", 42},       {"-12.5", -12.5},   {"+3", 3},          {".5", 0.5},
                    {"1e2", 100},   {"2.5E-1", 0.25}, {"0x1p+0", 1},      {"0x1.8p+1", 3},    {"-0x1.4p-2", -0.3125},
                    {"0x0p+0", 0},  {"100.00", 100},  {"0X1P-1", 0.5},    {"55.5", 55.5}};
    for (const D& d : ds) {
        double v = -1;
        check(console::parseNumber(d.s, v) && v == d.v, std::string("parseNumber(") + d.s + ")");
    }
    for (const char* bad : {"", "-", "abc", "1.2.3", "0x", "1e", "12a", "0xg", "1e999", " 1"}) {
        double v = 0;
        check(!console::parseNumber(bad, v), std::string("parseNumber ungueltig: '") + bad + "'");
    }
    // Hex-Gleitkomma verlustfrei, auch fuer krumme und subnormale Werte
    rng::Mulberry32 r(99);
    int bad = 0;
    for (int i = 0; i < 2000; i++) {
        const double x = (r.next() - 0.3) * std::pow(10.0, static_cast<int>(r.next() * 40) - 20);
        char b[console::kNumberMax];
        console::formatNumber(x, true, b);
        double y = 0;
        if (!console::parseNumber(b, y) || std::memcmp(&x, &y, sizeof x) != 0) bad++;
    }
    for (double x : {5e-324, -2.2250738585072014e-308, 1.7976931348623157e308, -0.0, 100.0, 0.1}) {
        char b[console::kNumberMax];
        console::formatNumber(x, true, b);
        double y = 1;
        if (!console::parseNumber(b, y) || std::memcmp(&x, &y, sizeof x) != 0) bad++;
    }
    check(bad == 0, "formatNumber/parseNumber exakt: " + std::to_string(bad) + " Abweichungen");
    struct F {
        double v;
        const char* s;
    };
    const F fs[] = {{87.533333, "87.53"}, {100, "100"}, {-0.5, "-0.5"}, {0.004, "0"}, {12.3, "12.3"}, {0.125, "0.13"}};
    for (const F& f : fs) {
        char b[console::kNumberMax];
        console::formatNumber(f.v, false, b);
        check(std::strcmp(b, f.s) == 0, std::string("formatNumber dez ") + f.s + ": " + b);
    }
    struct I {
        const char* s;
        int32_t v;
        bool ok;
    };
    const I durs[] = {{"90", 90, true},   {"90m", 90, true}, {"+2h", 120, true}, {"3d", 4320, true}, {"0", 0, true},
                      {"-5", 0, false},   {"2x", 0, false},  {"", 0, false},     {"h", 0, false},    {"99999999d", 0, false}};
    for (const I& d : durs) {
        int32_t v = -1;
        const bool ok = console::parseDuration(d.s, v);
        check(ok == d.ok && (!ok || v == d.v), std::string("parseDuration(") + d.s + ")");
    }
    const I clocks[] = {{"15:00", 900, true}, {"7:05", 425, true}, {"00:00", 0, true}, {"1439", 1439, true},
                        {"24:00", 0, false},  {"12:60", 0, false}, {"1440", 0, false}, {"12:5", 0, false}, {"-1", 0, false}};
    for (const I& c : clocks) {
        int32_t v = -1;
        const bool ok = console::parseClock(c.s, v);
        check(ok == c.ok && (!ok || v == c.v), std::string("parseClock(") + c.s + ")");
    }
    uint32_t u = 0;
    check(console::parseU32("0xffffffff", u) && u == 0xFFFFFFFFu, "parseU32 0xffffffff");
    check(console::parseU32("4294967295", u) && u == 4294967295u, "parseU32 4294967295");
    check(!console::parseU32("4294967296", u) && !console::parseU32("-1", u) && !console::parseU32("0x", u), "parseU32 ungueltig");
    int32_t s = 0;
    check(console::parseI32("-2147483648", s) && s == INT32_MIN && !console::parseI32("2147483648", s), "parseI32 Grenzen");
}

void testCommands() {
    Session S;
    check(S.send("").empty() && S.send("   ").empty() && S.send("# Kommentar").empty(), "Leerzeile und Kommentar ohne Antwort");
    check(S.err("quatsch", "unbekannter Befehl"), "unbekannter Befehl");
    check(S.reply("get") == "> ok leben=0", "get vor start");
    check(S.err("act fuettern", "kein Leben"), "act vor start");
    check(S.err("time run 5", "kein Leben"), "time run vor start");
    check(S.err("state", "kein Leben"), "state vor start");
    const std::vector<std::string> help = S.send("help");
    check(help.size() > 5 && help.front() == "#begin help" && help[help.size() - 2] == "#end" && help.back() == "> ok", "help als Block");
    check(S.ok("info") && contains(S.reply("info"), "proto=1"), "info");
    check(S.err("fmt foo") && S.ok("fmt dez"), "fmt");
    // start
    check(S.err("start seed=abc", "seed"), "start seed ungueltig");
    check(S.err("start stufe=4", "stufe"), "start stufe ungueltig");
    check(S.err("start uhr=25:00", "uhr"), "start uhr ungueltig");
    check(S.err("start foo=1", "unbekanntes Argument"), "start unbekanntes Argument");
    check(S.err("start 5", "name=wert"), "start ohne name=wert");
    const std::string st = S.reply("start seed=12345 stufe=schwer uhr=15:00");
    check(startsWith(st, "> ok") && field(st, "seed") == "12345" && field(st, "schwierigkeit") == "schwer" && field(st, "uhr") == "15:00" &&
              fieldInt(st, "min") == -1 && !field(st, "enden").empty() && fieldInt(st, "gesamt") > 0,
          "start: " + st);
    check(S.err("act fuettern", "noch keine Spielminute"), "act vor der ersten Minute");
    check(S.ok("reset") && S.err("reset 1"), "reset");
    // get/set
    check(S.ok("set hp 50") && S.reply("get hp") == "> ok hp=50", "set/get hp");
    check(S.err("set hp 101", "ausserhalb") && S.err("set satt -1", "ausserhalb") && S.err("set hp abc", "Zahl"), "set hp Grenzen");
    check(S.err("set hp", "set <name> <wert>") && S.err("set hp 1 2"), "set Argumente");
    check(S.ok("set rng 0x1234") && S.reply("get rng") == "> ok rng=0x1234", "set/get rng");
    check(S.err("set rng 0x100000000"), "set rng Grenze");
    check(S.ok("set hp.erholung 3") && S.reply("get hp.erholung") == "> ok hp.erholung=3", "Balancing-Parameter ueber den Gastgeber");
    check(S.err("set hp.erholung 999", "ausserhalb") && S.err("set hp.erholung x", "Zahl"), "Balancing-Parameter Grenzen");
    check(S.ok("set schlaf.schonzeit_ab 18:30") && S.reply("get schlaf.schonzeit_ab") == "> ok schlaf.schonzeit_ab=1110",
          "Uhrzeit-Parameter als hh:mm");
    check(S.err("set simulation.laeufe 10", "unbekannter Name") && S.err("get profile.aktiv.name", "unbekannter Name"),
          "nur Balancing-Parameter");
    check(S.err("get quatsch", "unbekannter Name") && S.err("get a b"), "get ungueltig");
    const std::vector<std::string> state = S.send("state");
    check(state.size() > 20 && state.front() == "#begin state" && state[state.size() - 2] == "#end" && state.back() == "> ok", "state als Block");
    // Tasten: im Parser vollstaendig, im SIL nicht verfuegbar
    for (const char* b : {"B_L", "B_M", "B_R", "B_LR", "B_LR 500", "btn M", "btn LR 2000"}) {
        check(S.err(b, "nicht verfuegbar"), std::string(b) + ": nicht verfuegbar im SIL");
    }
    check(S.err("btn Q", "Taste") && S.err("btn", "btn <L") && S.err("B_L 0", "Dauer") && S.err("B_L 70000", "Dauer") &&
              S.err("B_L 5 6", "zu viele"),
          "Tasten: Syntax");
    check(S.err("B_X", "unbekannter Befehl"), "B_X unbekannt");
    // Zeilenlaenge und Argumente
    check(S.err(std::string(250, 'a'), "zu lang"), "Zeile zu lang");
    check(S.err("get a b c d e f g h i j k l m n o p q", "zu viele Argumente"), "zu viele Argumente");
    // zeichenweise Eingabe
    {
        Session F;
        for (const char c : std::string("start seed=7\r\ntime run 3\n")) F.con().feed(c);
        check(F.reply("time") == "> ok min=2 tag=0 uhr=00:02", "feed(): Zeilen mit \\r\\n");
    }
}

void testActions() {
    Session S;
    S.ok("start seed=1 uhr=12:00");
    const std::string hatch = S.reply("time run until rng");
    const int32_t hatchMin = fieldInt(hatch, "min");
    check(field(hatch, "stop") == "rng" && hatchMin >= 2 && hatchMin <= 4 && fieldInt(hatch, "stufe") == 1,
          "time run until rng haelt beim Schluepfen (Haeufchen-Uhr wuerfelt): " + hatch);
    check(S.err("act quatsch", "unbekannte Aktion") && S.err("act", "act <aktion>"), "act ungueltig");
    check(S.err("act fuettern", "satt"), "act fuettern bei vollem Bauch");
    check(S.err("act medizin", "nicht krank") && S.err("act abholen", "nicht in Betreuung") && S.err("act sauber", "kein Haeufchen"),
          "act: nicht moegliche Aktionen");
    check(S.err("act fuettern 1", "zu viele") && S.err("act spielen 2", "Geschick") && S.err("act sauber -1", "Index"), "act: Argumente");
    S.ok("set satt 10");
    const std::string fed = S.reply("act fuettern");
    check(startsWith(fed, "> ok act=fuettern geweckt=0") && contains(field(fed, "kann"), "F"), "act fuettern: " + fed);
    // Spielen begrenzt nicht sofort, erst vor der naechsten Minute (wie im Simulator)
    S.ok("set spass 95");
    S.ok("set satt 90");
    const std::string pl = S.reply("act spielen 1");
    double sp = 0;
    console::parseNumber(field(pl, "spass").c_str(), sp);
    check(sp > 100, "act spielen: Spass unbegrenzt bis zur naechsten Minute (" + field(pl, "spass") + ")");
    const std::string next = S.reply("time run 1");
    console::parseNumber(field(next, "spass").c_str(), sp);
    check(sp <= 100, "nach time run 1 begrenzt (" + field(next, "spass") + ")");
    check(S.ok("act abgabe") && S.err("act abgabe", "schon in Betreuung"), "Betreuung abgeben");
    // Abholen erst nach der Mindestdauer (Standard 60 min); "kann" meldet es mit H
    check(S.err("act abholen", "Mindestdauer") && !contains(field(S.reply("get"), "kann"), "H"), "abholen vor der Mindestdauer");
    S.ok("time run 59");
    check(S.err("act abholen", "Mindestdauer"), "abholen nach 59 min");
    S.ok("time run 1");
    check(contains(field(S.reply("get"), "kann"), "H") && S.ok("act abholen"), "abholen nach 60 min");
    check(S.ok("set betreuung.min_dauer 0") && S.ok("act abgabe") && S.ok("act abholen"), "Mindestdauer 0: sofort abholbar");
    // Licht an: nur wenn aus (E in "kann"); licht_aus wie licht
    check(S.err("act licht_an", "schon an") && !contains(field(S.reply("get"), "kann"), "E"), "licht_an bei brennendem Licht");
    // Licht an in der Nacht: weckt ein fittes Tier nach mehr als "Aufwachen: Licht an" (Standard 3 min)
    Session N;
    N.ok("start seed=1 uhr=19:00");
    N.reply("time run until 60");  // 20:00, geschluepft
    check(N.ok("act licht_aus") && contains(field(N.reply("get"), "kann"), "E"), "licht_aus, dann E in kann");
    const std::string slept = N.reply("time run 10");
    check(fieldInt(slept, "modus") == game::kNightSleep && field(slept, "licht") == "0", "Nachtschlaf: " + slept);
    N.ok("set fit 95");
    const std::string on = N.reply("act licht_an");
    check(startsWith(on, "> ok act=licht_an") && field(on, "licht") == "1" && fieldInt(on, "modus") == game::kNightSleep,
          "licht_an weckt nicht sofort: " + on);
    check(fieldInt(N.reply("time run 1"), "modus") == game::kNightSleep, "1 min Licht: schlaeft");
    check(fieldInt(N.reply("time run 2"), "modus") == game::kNightSleep, "3 min Licht: schlaeft");
    check(fieldInt(N.reply("time run 1"), "modus") == game::kAwake, "4 min Licht: wach");
    // ruhiges Spiel: unter der HP-Grenze (Standard 50) S und R in "kann" (nur mit aktionen.spielen_krank_spass > 0,
    // Standard 50 %)
    N.ok("set hp 40");
    N.ok("set fit 100");
    N.ok("set satt 100");
    const std::string k0 = field(N.reply("get"), "kann");
    check(contains(k0, "S") && contains(k0, "R") && N.ok("act spielen 1"), "HP 40, Standard: ruhiges Spiel, S und R (" + k0 + ")");
    N.ok("set aktionen.spielen_krank_spass 0");
    N.ok("set fit 100");
    const std::string k1 = field(N.reply("get"), "kann");
    check(!contains(k1, "S") && !contains(k1, "R") && N.err("act spielen", "nicht moeglich"),
          "HP 40, ruhiges Spiel aus: kein Spielen (" + k1 + ")");
    N.ok("set hp 90");
    const std::string k2 = field(N.reply("get"), "kann");
    check(contains(k2, "S") && !contains(k2, "R"), "HP 90: normales Spiel, kein R (" + k2 + ")");
    check(S.ok("get mangel_stark"), "get mangel_stark");
    // Default rule (hp.medizin_ablehnen 0): a sick, starving, filthy pet takes the pill
    {
        Session D;
        D.ok("start seed=1 uhr=12:00");
        D.reply("time run until rng");
        D.ok("set hp 40");
        D.ok("time run 1");
        D.ok("set satt 0");
        D.ok("set hyg 0");
        D.ok("set spass 0");
        const std::string st = D.reply("get");
        check(field(st, "krank") == "1" && contains(field(st, "kann"), "M") && field(st, "medizin_grund") == "-",
              "Standard: krank mit starkem Mangel nimmt die Medizin (" + st + ")");
        check(startsWith(D.reply("act medizin"), "> ok act=medizin"), "Standard: act medizin trotz Mangel");
    }
    // Medizin-Ablehnung (hp.medizin_ablehnen 1): krank (HP 40), Satt 5 -> kein M in
    // "kann", Grund hunger; nach dem Fuettern sofort moeglich
    {
        Session M;
        M.ok("start seed=1 uhr=12:00");
        M.reply("time run until rng");
        M.ok("set hp.medizin_ablehnen 1");
        check(M.reply("get medizin_grund") == "> ok medizin_grund=-" && field(M.reply("get"), "medizin_grund") == "-", "gesund: medizin_grund=-");
        M.ok("set hp 40");
        M.ok("time run 1");
        M.ok("set satt 5");
        const std::string st = M.reply("get");
        check(field(st, "krank") == "1" && !contains(field(st, "kann"), "M") && field(st, "medizin_grund") == "hunger",
              "krank, Satt 5: Medizin abgelehnt (" + st + ")");
        check(M.reply("get medizin_grund") == "> ok medizin_grund=hunger", "get medizin_grund");
        check(M.err("act medizin", "abgelehnt (hunger)"), "act medizin: abgelehnt mit Grund");
        M.ok("set hyg 5");
        check(M.reply("get medizin_grund") == "> ok medizin_grund=schmutz", "Hygiene 5 und Satt 5: zuerst schmutz");
        M.ok("set hyg 100");
        const std::string fed = M.reply("act fuettern");
        check(contains(field(fed, "kann"), "M") && field(fed, "medizin_grund") == "-", "nach dem Fuettern: Medizin moeglich (" + fed + ")");
        check(startsWith(M.reply("act medizin"), "> ok act=medizin geweckt=0"), "act medizin");
        M.ok("set hp.medizin_ablehnen 0");
        M.ok("set satt 5");
        check(field(M.reply("get"), "medizin_grund") == "-", "Regel aus: kein Grund");
        // Zustandswort: Bit 26 = Medizin abgelehnt
        M.ok("set hp.medizin_ablehnen 1");
        M.ok("time run 61");  // the buff is over (it has healed the pet in the meantime)
        M.ok("set hp 40");
        const std::string w = M.reply("time run 1");
        uint32_t word = 0;
        console::parseU32(field(w, "zustand").c_str(), word);
        check(field(w, "medizin_grund") == "hunger" && ((word >> console::kBitMedRefused) & 1u) && !((word >> console::kBitMedicine) & 1u),
              "Zustandswort: Bit 26 bei Ablehnung (" + w + ")");
    }
    // Medizin weckt im Nachtschlaf (und im Nickerchen)
    {
        Session W;
        W.ok("start seed=1 uhr=19:00");
        W.reply("time run until 60");
        W.ok("act licht_aus");
        W.ok("time run 10");
        W.ok("set hp 40");
        const std::string s = W.reply("time run 1");
        check(fieldInt(s, "modus") == game::kNightSleep && field(s, "krank") == "1", "krank im Nachtschlaf: " + s);
        const std::string med = W.reply("act medizin");
        check(startsWith(med, "> ok act=medizin geweckt=1") && fieldInt(med, "modus") == game::kAwake, "Medizin weckt: " + med);
    }
    check(S.ok("act blick") && S.ok("act wecken"), "blick, wecken");
    check(S.ok("fmt exakt") && startsWith(field(S.reply("get"), "hp"), "0x"), "fmt exakt: Hex-Gleitkomma");
}

// Lamp in the egg (the egg takes no care, but the lamp is a state of the room), Taghell in the egg, and Console::act().
void testLampInEgg() {
    using console::Action;
    using console::Refusal;
    // before the first game minute even the lamp is refused; every care action in the egg keeps the old text
    {
        Session S;
        S.ok("start seed=1 uhr=21:00");
        check(S.err("act licht", "noch keine Spielminute") && S.err("act licht_an", "noch keine Spielminute"), "Ei vor der ersten Minute: auch Licht abgelehnt");
        S.ok("time run 1");
        check(S.reply("act fuettern") == "> err act: noch ein Ei", "Ei: fuettern wie bisher abgelehnt");
        check(S.reply("act blick") == "> err act: noch ein Ei" && S.reply("act spielen") == "> err act: noch ein Ei", "Ei: blick, spielen abgelehnt");
        check(S.reply("act baden") == "> err act: noch ein Ei" && S.reply("act medizin") == "> err act: noch ein Ei", "Ei: baden, medizin abgelehnt");
        check(S.reply("act sauber") == "> err act: noch ein Ei" && S.reply("act wecken") == "> err act: noch ein Ei", "Ei: sauber, wecken abgelehnt");
        check(S.reply("act abgabe") == "> err act: noch ein Ei" && S.reply("act kuchen") == "> err act: noch ein Ei", "Ei: abgabe, kuchen abgelehnt");
        check(S.pet().mode() == game::kEgg && S.pet().lampOn(), "Ei, Lampe an");
        check(S.err("act licht_an", "schon an"), "Ei: licht_an bei brennender Lampe: Regel des Lichts, nicht Ei");
        const std::string off = S.reply("act licht_aus");
        check(startsWith(off, "> ok act=licht_aus geweckt=0") && field(off, "licht") == "0" && !S.pet().lampOn(), "Ei: licht_aus nachts: " + off);
        check(S.err("act licht", "schon aus"), "Ei: licht bei ausgeschalteter Lampe: schon aus");
        const std::string on = S.reply("act licht_an");
        check(startsWith(on, "> ok act=licht_an geweckt=0") && field(on, "licht") == "1" && S.pet().lampOn(), "Ei: licht_an: " + on);
        check(S.ok("act licht") && !S.pet().lampOn(), "Ei: licht (aus) wie licht_aus");
        check(S.pet().mode() == game::kEgg, "das Ei merkt nichts");
        // the lamp stays off after the hatch (no rule of the egg switches it on)
        S.reply("time run until rng");
        check(S.pet().mode() != game::kEgg && S.pet().stage() == 1 && !S.pet().lampOn(), "geschluepft, die Lampe bleibt aus");
    }
    // Daytime: the lamp is a state of the room, licht in the egg goes off at noon too
    {
        Session S;
        S.ok("start seed=1 uhr=12:00");
        S.ok("time run 1");
        check(S.ok("act licht") && !S.pet().lampOn(), "Ei am Tag: Licht aus geht");
        check(S.err("act licht_aus", "schon aus"), "Ei am Tag: Lampe schon aus");
        check(S.ok("act licht_an") && S.pet().lampOn(), "Ei am Tag: Licht an");
    }
    // Taghell (08:00) switches the lamp on in the egg
    {
        Session S;
        S.ok("set alter.ei_min 4");
        S.ok("set alter.ei_max 4");
        S.ok("start seed=1 uhr=07:57");
        S.ok("time run 1");  // minute 0 = 07:57
        check(S.pet().mode() == game::kEgg && S.ok("act licht_aus") && !S.pet().lampOn(), "07:57 im Ei: Lampe aus");
        S.ok("time run 2");  // 07:58, 07:59
        check(S.pet().mode() == game::kEgg && !S.pet().lampOn(), "07:59 im Ei: Lampe noch aus");
        S.ok("time run 1");  // 08:00
        check(S.pet().mode() == game::kEgg && S.pet().minute() == 3 && S.pet().info().mod == 480 && S.pet().lampOn(), "08:00 im Ei: Taghell schaltet die Lampe an");
    }
    // dead pet: nothing, not even the lamp
    {
        Session S;
        S.ok("start seed=1 uhr=21:00");
        S.reply("time run until rng");
        S.ok("set hp 0");
        S.ok("set satt 0");
        const std::string run = S.reply("time run 5");
        check(S.pet().dead(), "tot: " + run);
        check(S.err("act licht", "Tier ist tot") && S.err("act fuettern", "Tier ist tot"), "tot: alles abgelehnt");
    }
}

// Console::act(): the reasons of the refusals and the effects (the texts of "act" come from the same function).
void testActFunction() {
    using console::Action;
    using console::ActResult;
    using console::Refusal;
    auto refused = [](const ActResult& r, Refusal why) { return !r.done && r.reason == why && !r.woke; };
    {
        Session S;
        console::Console& C = S.con();
        check(refused(C.act(Action::Feed), Refusal::NoLife) && refused(C.act(Action::LightOn), Refusal::NoLife), "ohne Leben: NoLife");
        check(S.take().empty(), "act schreibt keine Zeile");
        S.ok("start seed=1 uhr=21:00");
        S.take();
        check(refused(C.act(Action::Look), Refusal::NoMinute) && refused(C.act(Action::LightToggle), Refusal::NoMinute), "ohne Spielminute: NoMinute");
        S.ok("time run 1");
        S.take();
        check(refused(C.act(Action::Feed), Refusal::Egg) && refused(C.act(Action::Play), Refusal::Egg) && refused(C.act(Action::Look), Refusal::Egg) &&
                  refused(C.act(Action::CleanAll), Refusal::Egg) && refused(C.act(Action::Wake), Refusal::Egg) &&
                  refused(C.act(Action::DaycareIn), Refusal::Egg),
              "Ei: Egg");
        // lamp in the egg
        ActResult r = C.act(Action::LightToggle);
        check(r.done && !S.pet().lampOn(), "Ei: LightToggle (an -> aus)");
        r = C.act(Action::LightOff);
        check(refused(r, Refusal::LightAlreadyOff), "Ei: LightOff bei ausgeschalteter Lampe: LightAlreadyOff");
        r = C.act(Action::LightToggle);
        check(r.done && S.pet().lampOn(), "Ei: LightToggle (aus -> an)");
        check(refused(C.act(Action::LightOn), Refusal::LightAlreadyOn), "LightOn bei brennender Lampe: LightAlreadyOn");
        check(S.take().empty(), "act schreibt keine Zeile (Ei)");
        S.reply("time run until rng");
        S.take();
        check(S.pet().mode() != game::kEgg, "geschluepft");
        // Satt, HP, Fitness
        S.ok("set satt 95");
        // cake: HP is checked first (CakeWeak), then satiety (Full, the reason of feeding); both at once: CakeWeak
        check(S.pet().hp >= 60, "HP ueber der Kuchen-Grenze");
        check(refused(C.act(Action::Feed), Refusal::Full) && refused(C.act(Action::Cake), Refusal::Full), "satt, HP ok: Full fuer Fuettern und Kuchen");
        check(S.err("act kuchen", "nicht moeglich (satt)"), "Kuchen satt: Text wie beim Fuettern");
        S.ok("set hp 30");
        check(refused(C.act(Action::Cake), Refusal::CakeWeak) && refused(C.act(Action::Feed), Refusal::Full),
              "satt und HP zu niedrig: Kuchen CakeWeak (HP zuerst), Fuettern Full");
        S.ok("set satt 10");
        check(refused(C.act(Action::Cake), Refusal::CakeWeak) && S.err("act kuchen", "nicht moeglich (zu schwach)"),
              "nicht satt, HP zu niedrig: CakeWeak mit eigenem Text");
        S.ok("set hp 100");
        check(C.act(Action::Cake).done, "nicht satt, HP ok: Kuchen ok");
        S.ok("set satt 10");
        check(C.act(Action::Feed).done && S.pet().satt > 10, "fuettern ok");
        S.ok("set hyg 100");
        check(refused(C.act(Action::Bath), Refusal::BathClean), "sauber genug: BathClean");
        check(refused(C.act(Action::Clean), Refusal::NoPoop) && refused(C.act(Action::CleanAll), Refusal::NoPoop) &&
                  refused(C.act(Action::Clean, 1.0, 0), Refusal::NoPoop),
              "kein Haeufchen: NoPoop");
        check(refused(C.act(Action::DaycareOut), Refusal::NotInDaycare), "NotInDaycare");
        check(C.act(Action::Look).done, "Look ok");
        // Medicine, with the rule "refuses on a strong deficit" (off by default)
        S.ok("set hp.medizin_ablehnen 1");
        check(refused(C.act(Action::Medicine), Refusal::MedicineNotSick), "gesund: MedicineNotSick");
        S.ok("set hp 40");
        S.ok("time run 1");
        S.ok("set satt 5");
        r = C.act(Action::Medicine);
        check(refused(r, Refusal::MedicineDeficit) && r.cause == game::kCauseHunger, "krank und hungrig: MedicineDeficit, Ursache hunger");
        S.ok("set hyg 5");
        r = C.act(Action::Medicine);
        check(refused(r, Refusal::MedicineDeficit) && r.cause == game::kCauseDirt, "Hygiene vor Hunger: Ursache schmutz");
        S.ok("set hyg 100");
        S.ok("set satt 100");
        S.ok("set spass 100");
        r = C.act(Action::Medicine);
        check(r.done && r.reason == Refusal::None && r.cause == -1, "Medizin ok");
        check(refused(C.act(Action::Medicine), Refusal::MedicineActive), "Heil-Buff laeuft: MedicineActive");
    }
    {
        // Play: the first cause in the order HP, fitness, satiety
        Session S;
        console::Console& C = S.con();
        S.ok("start seed=1 uhr=12:00");
        S.reply("time run until rng");
        S.ok("set aktionen.spielen_krank_spass 0");
        S.ok("set hp 10");
        S.ok("set fit 0");
        S.ok("set satt 0");
        check(refused(C.act(Action::Play), Refusal::PlayHp), "HP, Fitness und Satt zu niedrig: PlayHp zuerst");
        S.ok("set hp 100");
        check(refused(C.act(Action::Play), Refusal::PlayFitness), "Fitness und Satt zu niedrig: PlayFitness");
        S.ok("set fit 100");
        check(refused(C.act(Action::Play), Refusal::PlayHungry), "nur Satt zu niedrig: PlayHungry");
        S.ok("set satt 100");
        check(S.pet().canPlay() && C.act(Action::Play, 0.5).done, "spielen ok");
        // quiet play under the HP limit counts as possible (rule on): no PlayHp
        S.ok("set aktionen.spielen_krank_spass 50");
        S.ok("set hp 10");
        S.ok("set fit 100");
        S.ok("set satt 100");
        check(C.act(Action::Play).done, "ruhiges Spiel: kein PlayHp");
        // Light by day and by night
        check(S.pet().lampOn() && S.pet().info().mod >= 480 && S.pet().info().mod < 1080, "tagsueber, Lampe an");
        check(C.act(Action::LightOff).done && !S.pet().lampOn(), "mittags: Licht aus geht (Zimmer-Zustand, kein Zeitfenster)");
        check(refused(C.act(Action::LightOff), Refusal::LightAlreadyOff), "Lampe aus: LightAlreadyOff");
        check(C.act(Action::LightToggle).done && S.pet().lampOn(), "LightToggle: wieder an");
        check(C.act(Action::LightToggle).done && !S.pet().lampOn() && C.act(Action::LightOn).done && S.pet().lampOn(), "LightToggle aus, LightOn an");
        check(refused(C.act(Action::LightOn), Refusal::LightAlreadyOn), "Lampe an: LightAlreadyOn");
        // Daycare
        check(C.act(Action::DaycareIn).done && refused(C.act(Action::DaycareIn), Refusal::AlreadyInDaycare), "Betreuung: abgeben, AlreadyInDaycare");
        check(refused(C.act(Action::DaycareOut), Refusal::DaycareTooShort), "DaycareTooShort");
        S.ok("time run 60");
        check(C.act(Action::DaycareOut).done, "Abholen nach 60 min");
    }
    {
        // Heaps: CleanAll takes every heap (always the youngest), Clean with an index beyond the heaps is refused
        Session S;
        console::Console& C = S.con();
        S.ok("start seed=1 uhr=12:00");
        S.reply("time run until rng");
        for (int i = 0; i < 1500 && S.pet().poopCount() < 2; i++) {
            if (S.pet().satt < 50) {
                S.ok("set satt 10");
                C.act(Action::Feed);
            }
            S.ok("set hyg 100");
            S.ok("set hp 100");
            S.ok("set spass 100");
            S.ok("set fit 100");
            S.ok("time run 1");
        }
        const int heaps = S.pet().poopCount();
        check(heaps >= 1, "ein Haeufchen liegt (" + std::to_string(heaps) + ")");
        check(refused(C.act(Action::Clean, 1.0, heaps), Refusal::PoopIndex), "Index hinter den Haeufchen: PoopIndex");
        check(refused(C.act(Action::Clean, 1.0, 99), Refusal::PoopIndex), "Index 99: PoopIndex");
        const ActResult all = C.act(Action::CleanAll);
        check(all.done && S.pet().poopCount() == 0, "CleanAll nimmt alle Haeufchen weg");
        check(refused(C.act(Action::CleanAll), Refusal::NoPoop), "danach NoPoop");
    }
    {
        // woke: an action wakes a sleeping pet, CleanAll too
        Session S;
        console::Console& C = S.con();
        S.ok("start seed=1 uhr=19:00");
        S.reply("time run until 60");
        S.ok("act licht_aus");
        S.ok("time run 10");
        check(S.pet().mode() == game::kNightSleep, "Nachtschlaf");
        S.ok("set hyg 5");
        const ActResult r = C.act(Action::Bath);
        check(r.done && r.woke && S.pet().mode() == game::kAwake, "baden im Schlaf: geweckt");
        check(!C.act(Action::Look).woke, "Look weckt nicht");
    }
}

// A sleeping pet: nap (noon, low fitness) or night sleep (lamp off in the evening). withHeap: a heap lies (cleaning needs one).
// Returns false when the pet does not sleep in the end.
bool makeSleeper(Session& S, bool night, bool withHeap) {
    console::Console& C = S.con();
    if (!night && !withHeap) {
        S.ok("start seed=1 uhr=12:00");
        S.reply("time run until rng");
    } else if (night && !withHeap) {
        S.ok("start seed=1 uhr=19:00");
        S.reply("time run until 60");  // 20:00, hatched
    } else {
        S.ok("start seed=1 uhr=12:00");
        S.reply("time run until rng");
        for (int i = 0; i < 300 && S.pet().poopCount() < 1; i++) {
            if (S.pet().satt < 50) {
                S.ok("set satt 10");
                C.act(console::Action::Feed);
            }
            S.ok("set hyg 100");
            S.ok("set hp 100");
            S.ok("set spass 100");
            S.ok("set fit 100");
            S.ok("time run 1");
        }
        if (S.pet().poopCount() < 1) return false;
        if (night) {
            const int32_t toEvening = 420 - S.pet().minute();  // 19:00
            if (toEvening < 1) return false;
            S.ok("time run " + std::to_string(toEvening));
            S.ok("time run 60");  // 20:00
        }
    }
    S.ok("set hp 100");
    S.ok("set satt 100");
    S.ok("set hyg 100");
    S.ok("set spass 80");
    if (night) {
        S.ok("set fit 60");
        S.ok("act licht_aus");
        S.ok("time run 10");
        return S.pet().mode() == game::kNightSleep;
    }
    S.ok("set fit 20");
    S.ok("time run 20 until schlaf");
    return S.pet().mode() == game::kNap;
}

// Sleeping pet and care actions: an executed cleaning wakes (cost fitness and fun once, also for CleanAll), a refused cleaning (no heap)
// does not wake and costs nothing; feed, cake, bath, play and medicine always wake, also when they are refused (the awake pet shakes
// its head); waking costs fitness and fun.
void testSleepCare() {
    using console::Action;
    using console::ActResult;
    using console::Refusal;
    for (const bool night : {false, true}) {
        const std::string w = night ? "Nachtschlaf: " : "Nickerchen: ";
        const uint8_t sleepMode = night ? game::kNightSleep : game::kNap;
        {
            Session S;
            check(makeSleeper(S, night, true), w + "Tier schlaeft, Haeufchen liegt");
            const game::Pet& p = S.pet();
            const double fit = p.fit, spass = p.spass;
            const int heaps = p.poopCount();
            check(heaps >= 1, w + "Haeufchen");
            const ActResult r = S.con().act(Action::Clean);
            check(r.done && r.woke && r.asleep && p.mode() == game::kAwake && p.poopCount() == heaps - 1, w + "sauber machen weckt");
            check(p.fit == fit - 5 && p.spass == spass - 3, w + "sauber machen: Wecken-Kosten Fitness -5, Spass -3");
        }
        {
            Session S;
            check(makeSleeper(S, night, true), w + "Tier schlaeft, Haeufchen liegt (CleanAll)");
            const game::Pet& p = S.pet();
            const double fit = p.fit, spass = p.spass;
            const ActResult r = S.con().act(Action::CleanAll);
            check(r.done && r.woke && r.asleep && p.mode() == game::kAwake && p.poopCount() == 0, w + "CleanAll weckt");
            // several heaps: only the first cleaning wakes and costs, the pet is awake afterwards
            check(p.fit == fit - 5 && p.spass == spass - 3, w + "CleanAll: Wecken-Kosten genau einmal (Fitness -5, Spass -3)");
            // an awake pet: a refused cleaning (no heap) wakes nothing, costs nothing, shows asleep = false
            for (const Action a : {Action::Clean, Action::CleanAll}) {
                const ActResult n = S.con().act(a);
                check(!n.done && n.reason == Refusal::NoPoop && !n.woke && !n.asleep, w + "sauber ohne Haeufchen (wach): abgelehnt");
            }
            check(p.fit == fit - 5 && p.spass == spass - 3, w + "abgelehntes Saubermachen (wach): keine Kosten");
        }
        {
            // a sleeping pet without a heap: a refused cleaning leaves it asleep, no cost, asleep without woke (the UI shows nothing)
            Session S;
            check(makeSleeper(S, night, false), w + "Tier schlaeft, kein Haeufchen");
            const game::Pet& p = S.pet();
            check(p.mode() == sleepMode && p.poopCount() == 0, w + "schlaeft ohne Haeufchen");
            const double fit = p.fit, spass = p.spass;
            for (const Action a : {Action::Clean, Action::CleanAll}) {
                const ActResult n = S.con().act(a);
                check(!n.done && n.reason == Refusal::NoPoop && !n.woke && n.asleep && p.mode() == sleepMode,
                      w + "sauber ohne Haeufchen: abgelehnt, schlaeft weiter");
            }
            check(p.fit == fit && p.spass == spass, w + "abgelehntes Saubermachen: keine Wecken-Kosten");
            const ActResult idx = S.con().act(Action::Clean, 1.0, 7);
            check(!idx.done && idx.reason == Refusal::NoPoop && !idx.woke && p.mode() == sleepMode,
                  w + "sauber (Index) ohne Haeufchen: schlaeft weiter");
        }
        // refused feed, cake, bath, play, medicine: wake, cost fitness 5 and fun 3, woke = true, the reason stays
        struct Case {
            const char* name;
            Action action;
            Refusal why;
            const char* setup[3];
        };
        const Case cases[] = {{"fuettern", Action::Feed, Refusal::Full, {"set satt 100", "set hp 100", "set hp 100"}},
                              {"kuchen (satt)", Action::Cake, Refusal::Full, {"set satt 100", "set hp 100", "set hp 100"}},
                              {"kuchen (zu schwach)", Action::Cake, Refusal::CakeWeak, {"set satt 10", "set hp 30", "set hp 30"}},
                              {"kuchen (zu schwach und satt)", Action::Cake, Refusal::CakeWeak, {"set satt 100", "set hp 30", "set hp 30"}},
                              {"baden", Action::Bath, Refusal::BathClean, {"set hyg 100", "set hp 100", "set hp 100"}},
                              {"spielen", Action::Play, Refusal::PlayFitness, {"set fit 30", "set hp 100", "set satt 100"}},
                              {"medizin", Action::Medicine, Refusal::MedicineNotSick, {"set hp 100", "set hp 100", "set hp 100"}}};
        for (const Case& c : cases) {
            Session S;
            check(makeSleeper(S, night, false), w + std::string("Tier schlaeft (") + c.name + ")");
            for (const char* cmd : c.setup) S.ok(cmd);
            const game::Pet& p = S.pet();
            check(p.mode() == sleepMode, w + c.name + ": schlaeft vor der Aktion");
            const double fit = p.fit, spass = p.spass;
            const ActResult r = S.con().act(c.action);
            check(!r.done && r.reason == c.why && r.woke && r.asleep, w + c.name + ": abgelehnt (Grund) und geweckt");
            check(p.mode() == game::kAwake, w + c.name + ": wach");
            check(p.fit == fit - 5 && p.spass == spass - 3,
                  w + c.name + ": Fitness " + num(p.fit) + " statt " + num(fit - 5) + ", Spass " + num(p.spass) + " statt " + num(spass - 3));
            // an awake pet: the same refusal wakes nothing and costs nothing
            const double fit2 = p.fit, spass2 = p.spass;
            const ActResult again = S.con().act(c.action);
            check(!again.done && again.reason == c.why && !again.woke && !again.asleep && p.fit == fit2 && p.spass == spass2,
                  w + c.name + ": wach abgelehnt: kein Wecken, keine Kosten");
        }
        {
            // medicine refused by a strong deficit wakes too (reason MedicineDeficit)
            Session S;
            check(makeSleeper(S, night, false), w + "Tier schlaeft (Medizin, Mangel)");
            S.ok("set hp.medizin_ablehnen 1");
            S.ok("set hp 40");
            S.ok("time run 1");
            check(S.pet().mode() == sleepMode && S.pet().sick(), w + "schlaeft und krank");
            S.ok("set satt 5");
            const ActResult r = S.con().act(Action::Medicine);
            check(!r.done && r.reason == Refusal::MedicineDeficit && r.woke && S.pet().mode() == game::kAwake,
                  w + "Medizin bei Mangel: abgelehnt und geweckt");
        }
        {
            // done: feed wakes (fitness 5, fun 3); medicine (sick) wakes in the nap and in the night sleep
            Session S;
            check(makeSleeper(S, night, false), w + "Tier schlaeft (fuettern ok)");
            S.ok("set satt 10");
            const double fit = S.pet().fit, spass = S.pet().spass;
            const ActResult r = S.con().act(Action::Feed);
            check(r.done && r.woke && r.asleep && S.pet().mode() == game::kAwake && S.pet().fit == fit - 5 && S.pet().spass == spass - 3,
                  w + "fuettern weckt: Fitness -5, Spass -3");
        }
        {
            Session S;
            check(makeSleeper(S, night, false), w + "Tier schlaeft (Medizin ok)");
            S.ok("set hp 40");
            S.ok("time run 1");
            check(S.pet().mode() == sleepMode && S.pet().canMedicine(), w + "schlaeft, krank, Medizin moeglich");
            const double fit = S.pet().fit, spass = S.pet().spass;
            const ActResult r = S.con().act(Action::Medicine);
            check(r.done && r.woke && S.pet().mode() == game::kAwake && S.pet().fit == fit - 5 && S.pet().spass == spass - 3,
                  w + "Medizin weckt (Nickerchen wie Nachtschlaf): Fitness -5, Spass -3");
        }
        {
            // the fun does not go below 0
            Session S;
            check(makeSleeper(S, night, false), w + "Tier schlaeft (Spass 0)");
            S.ok("set spass 1");
            S.ok("set satt 100");
            const ActResult r = S.con().act(Action::Feed);
            check(!r.done && r.woke && S.pet().spass == 0, w + "Spass nicht unter 0");
        }
    }
    {
        // the command "act": the refusal text stays, the sleeping pet is awake afterwards
        Session S;
        check(makeSleeper(S, false, false), "Kommando: Nickerchen");
        S.ok("set satt 100");
        check(S.err("act fuettern", "nicht moeglich (satt)") && S.pet().mode() == game::kAwake, "act fuettern abgelehnt: das Tier ist wach");
    }
    {
        // the lamp is a state of the room: light off at noon is done, also for a pet that sleeps (nap), and does not wake it
        Session S;
        check(makeSleeper(S, false, false), "Licht: Nickerchen");
        const ActResult r = S.con().act(Action::LightOff);
        check(r.done && !r.woke && !S.pet().lampOn() && S.pet().mode() == game::kNap, "Licht aus mittags im Nickerchen: geht, weckt nicht");
    }
}

void testTimeRun() {
    Session S;
    S.ok("start seed=5 uhr=15:00");
    check(S.err("time run 0", "Dauer") && S.err("time run -5", "Dauer") && S.err("time run x"), "time run: Dauer ungueltig");
    check(S.err("time run until", "ohne Bedingung") && S.err("time run until foo", "unbekannte Bedingung"), "time run until ungueltig");
    check(S.err("time run 5 draw", "draw") && S.err("time run 5 draw -1", "draw") && S.err("time run 5 extra", "unerwartet"),
          "time run: draw/Argumente");
    check(S.err("time run", "time run <dauer>"), "time run ohne Dauer");
    check(S.err("time warp", "time warp <dauer>") && S.err("time warp 5 until rng"), "time warp ungueltig");
    check(S.err("time set 2026-01-01 12:00", "nicht verfuegbar"), "time set im SIL nicht verfuegbar");
    const std::string a = S.reply("time run 90m");
    check(fieldInt(a, "min") == 89 && field(a, "stop") == "ziel" && fieldInt(a, "lief") == 90, "time run 90m: " + a);
    check(S.err("time run until 50", "nicht in der Zukunft") && S.err("time run until 89"), "until in der Vergangenheit");
    const std::string b = S.reply("time run until 200");
    check(fieldInt(b, "min") == 200 && fieldInt(b, "lief") == 111, "time run until 200: " + b);
    const std::string c = S.reply("time run 10 until 205");
    check(fieldInt(c, "min") == 205, "Dauer und Minute: die fruehere gilt: " + c);
    check(S.reply("time") == "> ok min=205 tag=0 uhr=18:25", "time");
    // Ereignisse
    check(S.ok("evt on"), "evt on");
    const std::vector<std::string> ev = S.send("time run 6h");
    int evts = 0, words = 0;
    int32_t last = -1;
    bool ordered = true;
    for (const std::string& l : ev) {
        if (!startsWith(l, "#evt ")) continue;
        evts++;
        int32_t m = -1;
        console::parseI32(l.substr(5, l.find(' ', 5) - 5).c_str(), m);
        ordered = ordered && m >= last && m > 205 && m <= 205 + 360;
        last = m;
        if (contains(l, " zustand 0x")) words++;
    }
    check(evts > 0 && words > 0 && ordered && startsWith(ev.back(), "> ok"), "Ereignisse aufsteigend vor der Antwort (" + std::to_string(evts) + ")");
    note(std::to_string(evts) + " Ereignisse in 6 h, davon " + std::to_string(words) + " Zustandswechsel");
    {
        // Haeufchen kommt erst nach einer Mahlzeit; time warp ohne Ereignisse
        Session T;
        T.ok("start seed=5 uhr=09:00");
        T.ok("evt on");
        T.ok("time run until rng");
        T.ok("set satt 50");
        T.ok("act fuettern");
        const std::vector<std::string> pp = T.send("time run 6h until haeufchen");
        bool poopEvt = false;
        for (const std::string& l : pp) poopEvt = poopEvt || contains(l, " haeufchen 1");
        check(field(pp.back(), "stop") == "haeufchen" && field(pp.back(), "haeufchen") == "1" && poopEvt,
              "time run until haeufchen: " + pp.back());
        T.ok("act sauber");
        const std::vector<std::string> warp = T.send("time warp 2h");
        check(warp.size() == 1 && startsWith(warp[0], "> ok") && fieldInt(warp[0], "lief") == 120, "time warp ohne Ereignisse");
    }
    check(S.ok("evt unter satt 50") && S.ok("evt unter hyg 0x1.4p+5") && contains(S.reply("evt"), "unter=satt<50,hyg<40"),
          "evt unter: Schwellen");
    for (int k = 0; k < 2; k++) S.ok("evt unter hp 1");
    check(S.err("evt unter fit 1", "hoechstens 4") && S.ok("evt unter aus") && contains(S.reply("evt"), "unter=-"), "evt unter: Grenze, aus");
    check(S.err("evt unter quatsch 1") && S.err("evt foo"), "evt ungueltig");
    // draw: verwirft eine Zahl je Minute ab der Minute
    Session A, B;
    A.ok("start seed=3");
    B.ok("start seed=3");
    const std::string ra = A.reply("time run 10"), rb = B.reply("time run 10 draw 4");
    uint32_t sa = 0, sb = 0;
    console::parseU32(field(ra, "rng").c_str(), sa);
    console::parseU32(field(rb, "rng").c_str(), sb);
    rng::Mulberry32 m(sa);
    for (int k = 0; k < 5; k++) m.next();  // Minuten 4-8 (an der Halt-Minute 9 nicht)
    check(m.state() == sb, "draw 4: fuenf Zahlen verworfen (Minuten 4-8)");
    // bis zum Ende: ohne Pflege stirbt das Tier
    const std::string end = S.reply("time run 60d");
    check(field(end, "stop") == "tod" && field(end, "tot") == "1" && fieldInt(end, "ursache") >= 0, "ohne Pflege: Tod (" + end + ")");
    check(S.err("time run 1", "tot") && S.err("act blick", "tot"), "nach dem Tod: keine Zeit, keine Aktionen");
}

// The end of the life span waits in the daycare: time run goes on beyond "gesamt"; the end (event engel, stop=ende) comes in the
// first minute step in which the pet is back (picked up, or the maximum duration is over).
void testLifeEndInDaycare() {
    for (int variant = 0; variant < 2; variant++) {
        Session S;
        const std::string started = S.reply("start seed=1 uhr=09:00");
        const int32_t total = fieldInt(started, "gesamt");
        check(total > 100 && S.ok("evt on"), "Lebensende in der Betreuung: Leben gestartet");
        // keep the pet well until 5 minutes before the end of the life span
        while (S.pet().minute() < total - 5) {
            for (const char* v : {"set hp 100", "set satt 100", "set fit 100", "set spass 100", "set hyg 100"}) S.ok(v);
            const int32_t to = std::min(S.pet().minute() + 20, total - 5);
            S.ok("time run until " + std::to_string(to));
        }
        check(S.pet().alive() && S.pet().minute() == total - 5, "Lebensende in der Betreuung: 5 Minuten vor dem Ende");
        check(S.ok("act abgabe"), "Lebensende in der Betreuung: abgegeben");
        const std::string beyond = S.reply("time run 20");
        check(field(beyond, "stop") == "ziel" && fieldInt(beyond, "min") == total + 15 && field(beyond, "tot") == "0" &&
                  fieldInt(beyond, "modus") == game::kDaycare,
              "Lebensende in der Betreuung: die Zeit laeuft ueber gesamt hinaus: " + beyond);
        if (variant == 0) {
            // picked up after the end of the life span: the next minute step ends the life as an angel
            S.ok("time run 50");  // minimum duration (60 min) over
            check(S.pet().alive() && contains(field(S.reply("get"), "kann"), "H"), "Lebensende in der Betreuung: abholbar, Tier lebt");
            check(S.ok("act abholen") && S.pet().alive(), "Lebensende in der Betreuung: abgeholt, das Ende kommt im naechsten Minuten-Schritt");
            const int32_t now = S.pet().minute();
            const std::vector<std::string> end = S.send("time run 5");
            bool angel = false;
            for (const std::string& l : end) angel = angel || (startsWith(l, "#evt " + std::to_string(now + 1) + " engel"));
            check(angel && field(end.back(), "stop") == "ende" && fieldInt(end.back(), "lief") == 1 && field(end.back(), "tot") == "0" &&
                      fieldInt(end.back(), "ende") == now + 2,
                  "Lebensende in der Betreuung: Engel im ersten Minuten-Schritt nach dem Abholen: " + end.back());
        } else {
            // the maximum duration (10 h after the hand-over) brings the pet back: the angel in that minute step
            const std::vector<std::string> end = S.send("time run 700");
            check(field(end.back(), "stop") == "ende" && fieldInt(end.back(), "lief") == 580 && field(end.back(), "tot") == "0" &&
                      fieldInt(end.back(), "min") == total - 5 + 600 && fieldInt(end.back(), "ende") == total - 5 + 601 &&
                      fieldInt(end.back(), "modus") == game::kAwake,
                  "Lebensende in der Betreuung: Engel mit der Rueckkehr nach der Hoechstdauer: " + end.back());
        }
        check(!S.pet().alive() && !S.pet().dead() && S.err("time run 1", "Engel"),
              "Lebensende in der Betreuung: danach keine Zeit mehr (Leben zu Ende)");
    }
}

// Host calls (firmware): begin, advance, lifeCount, setEvents behave like the commands start and time run, without a reply line.
void testHostCalls() {
    // begin + advance equal start + time run: same events, same values, same random state
    Session A, B;
    check(A.ok("start seed=9 uhr=10:00") && A.ok("evt on"), "A: start, evt on");
    const std::vector<std::string> run = A.send("time run 300");
    std::string evtA;
    for (const std::string& l : run) {
        if (startsWith(l, "#evt ")) evtA += l + "\n";
    }
    check(!evtA.empty(), "A: events were written");
    B.con().begin(9, 600);
    B.con().setEvents(true);
    check(B.take().empty(), "begin and setEvents write nothing");
    check(B.con().started() && B.con().pet().minute() == -1, "begin: a life without a minute");
    check(B.con().catchUp(300, true) == 300, "advance runs the minutes");
    const std::string evtB = B.take();
    check(evtB == evtA, "advance writes the same events as time run (and no reply line)");
    check(B.con().rngState() == A.con().rngState(), "same random state");
    check(B.con().pet().minute() == 299 && A.con().pet().minute() == 299, "minute 299");
    check(B.con().pet().hp == A.con().pet().hp && B.con().pet().satt == A.con().pet().satt && B.con().pet().fit == A.con().pet().fit &&
              B.con().pet().spass == A.con().pet().spass && B.con().pet().hyg == A.con().pet().hyg,
          "same values");
    check(B.reply("time") == A.reply("time"), "same time and clock");
    check(B.reply("get seed") == "> ok seed=9", "begin: the seed is the one of the life (" + B.reply("get seed") + ")");
    // advance in pieces equals advance at once
    Session C;
    C.con().begin(9, 600);
    for (int i = 0; i < 30; i++) C.con().catchUp(10, true);
    check(C.con().rngState() == B.con().rngState() && C.con().pet().hp == B.con().pet().hp, "10 x 10 minutes equals 300 minutes");
    // life count: commands and begin
    Session L;
    check(L.con().lifeCount() == 0, "lifeCount starts at 0");
    L.ok("start seed=1");
    check(L.con().lifeCount() == 1, "start counts");
    L.ok("reset");
    check(L.con().lifeCount() == 2, "reset counts");
    L.con().begin(2, 0);
    check(L.con().lifeCount() == 3, "begin counts");
    L.err("start seed=x");
    check(L.con().lifeCount() == 3, "a failed start does not count");
    // begin keeps the difficulty and takes the clock modulo one day
    Session D;
    D.ok("start seed=1 stufe=schwer");
    D.con().begin(5, 1440 + 75);
    check(D.reply("get schwierigkeit") == "> ok schwierigkeit=schwer", "begin keeps the difficulty");
    check(D.reply("get start") == "> ok start=01:15", "clock 1515 -> 01:15");
    D.con().begin(5, -60);
    check(D.reply("get start") == "> ok start=23:00", "clock -60 -> 23:00");
    // no life, end of the life, events off
    Session E;
    check(E.con().catchUp(10, true) == 0, "advance without a life runs nothing");
    E.con().begin(3, 600);
    E.take();
    E.con().setEvents(false);
    check(E.con().catchUp(10, true) == 10 && E.take().empty(), "events off: no output");
    check(E.con().catchUp(0, true) == 0 && E.con().catchUp(-5, true) == 0, "advance(0) and advance(<0) run nothing");
    const int32_t ran = E.con().catchUp(60 * 1440, true);
    check(!E.con().pet().alive() && E.con().pet().dead() && ran > 0 && ran < 60 * 1440, "without care the pet dies before 60 days (ran " + std::to_string(ran) + ")");
    check(E.con().catchUp(10, true) == 0, "advance after the end runs nothing");
    check(E.take().empty(), "still no output");
    E.con().begin(3, 600);
    check(E.con().catchUp(5, true) == 5 && E.con().pet().alive(), "a new life runs again");
}

// Host hooks of the firmware: command() for what the console does not know, help() adds lines inside the help block.
void testHostHooks() {
    struct FwHost : console::Host {
        bool command(int argc, char** argv, console::Console& c) override {
            if (argc >= 1 && std::strcmp(argv[0], "fw") == 0) {
                c.replyOk("fw");
                return true;
            }
            return false;
        }
        void help(console::Console& c) override { c.line("fw                           firmware command"); }
    };
    struct Sink : console::Output {
        std::string text;
        void write(const char* d, size_t n) override { text.append(d, n); }
    };
    SimConfig cfg;
    Sink out;
    FwHost host;
    console::Console con(cfg.bal, out, &host);
    con.execute("help");
    const size_t fw = out.text.find("fw                           firmware command\n");
    const size_t end = out.text.find("#end\n");
    check(fw != std::string::npos && end != std::string::npos && fw < end, "help: the host's lines come before #end");
    check(out.text.compare(out.text.size() - 5, 5, "> ok\n") == 0, "help: one reply at the end");
    out.text.clear();
    con.execute("fw 1 2");
    check(out.text == "> ok fw\n", "an unknown command reaches Host::command");
    out.text.clear();
    con.execute("nope");
    check(startsWith(out.text, "> err nope:"), "an unknown command nobody takes is an error");
    // Without help lines (the default of the host in the simulator) the block is the console's own.
    Session S;
    const std::vector<std::string> lines = S.send("help");
    check(lines.size() > 3 && lines.front() == "#begin help" && lines[lines.size() - 2] == "#end" && lines.back() == "> ok",
          "help without host lines: block unchanged");
    check(contains(lines[lines.size() - 3], "B_L|B_M|B_R|B_LR"), "help without host lines: the last entry is the console's own");
}

// Ein Profil ueber das Protokoll (im selben Prozess) und direkt: gleiches Aggregat.
bool sameAsDirect(const SimConfig& c, int pk, int runs, std::string& info, std::string* transcript = nullptr,
                  std::FILE* log = nullptr) {
    SimConfig target;
    sim::ConfigHost host(target);
    sim::LoopbackTransport lt(target.bal, &host);
    lt.keepTranscript(transcript);
    sim::Client client(lt);
    client.setLog(log);
    SimConfig cfg = c;
    sim::setupTarget(client, cfg);
    game::Rules R;
    game::compile(cfg.bal, R);
    sim::KidRules K;
    sim::compileKid(cfg, R, pk, K);
    sim::ProtoPet pet(client);
    const double st = cfg.bal.schwierigkeit.stufe;
    pet.setLevel(game::validLevel(static_cast<int>(st)) ? static_cast<int>(st) : 0);
    sim::Agg viaProto, direct;
    double care = 0;
    for (int r = 0; r < runs; r++) {
        const uint32_t seed = rng::seedFor(cfg.sim.simulation.seed, r);
        sim::KidLife<sim::ProtoPet> life(pet, K, seed, viaProto, nullptr);
        const sim::RunResult a = life.run();
        const sim::RunResult b = sim::runLife(R, K, seed, direct, nullptr);
        if (a.minutes != b.minutes || a.angel != b.angel || a.cause != b.cause || a.careMin != b.careMin) {
            info = "Leben " + std::to_string(r) + " weicht ab";
            return false;
        }
        care += a.careMin;
    }
    info = std::to_string(runs) + " Leben, " + std::to_string(client.roundTrips()) + " Rundlaeufe, Pflege " +
           std::to_string(static_cast<long>(care)) + " min";
    return sim::aggToValue(viaProto).toJson() == sim::aggToValue(direct).toJson() &&
           sim::summarize(viaProto).toJson() == sim::summarize(direct).toJson();
}

void testKidViaProtocol() {
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        std::string info;
        bool same = false;
        try {
            same = sameAsDirect(SimConfig{}, pk, 12, info);
        } catch (const sim::ProtoError& e) {
            info = std::string("Protokollfehler: ") + e.what();
        }
        check(same, std::string("Standardwerte, ") + schema::kProfileKeys[pk] + ": " + info);
        note(std::string(schema::kProfileKeys[pk]) + ": " + info);
    }
    // Werte vor dem Balancing (alte Regeln: Betreuung Untergrenzen, Allein-Schutz, keine Zonen ...)
    {
        SimConfig old;
        setPreBalancing(old);
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            std::string oi;
            bool os = false;
            try {
                os = sameAsDirect(old, pk, 6, oi);
            } catch (const sim::ProtoError& e) {
                oi = std::string("Protokollfehler: ") + e.what();
            }
            check(os, std::string("Werte vor dem Balancing, ") + schema::kProfileKeys[pk] + ": " + oi);
            note(std::string("vor dem Balancing, ") + schema::kProfileKeys[pk] + ": " + oi);
        }
    }
    // andere Stufe, Startuhrzeit, Wochentag und Betreuung beim aktiven Kind
    SimConfig c;
    sim::setNum(c, "schwierigkeit.stufe", 2);
    sim::setNum(c, "simulation.seed", 77);
    sim::setNum(c, "simulation.start_uhrzeit", 6 * 60 + 45);
    sim::setNum(c, "simulation.start_wochentag", 4);
    sim::setNum(c, "profile.aktiv.verhalten.betreuung", 60);
    sim::setNum(c, "profile.aktiv.verhalten.vergessen", 20);
    std::string info;
    bool same = false;
    try {
        same = sameAsDirect(c, 0, 6, info);
    } catch (const sim::ProtoError& e) {
        info = std::string("Protokollfehler: ") + e.what();
    }
    check(same, "Ultra, 06:45, Freitag, aktiv mit Betreuung: " + info);
    // Leicht (Start beim Namen, eigene Faktoren, keine Betreuung obwohl das Profil sie will)
    {
        SimConfig e;
        sim::setNum(e, "schwierigkeit.stufe", game::kLevelEasy);
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            sim::setNum(e, std::string("profile.") + schema::kProfileKeys[pk] + ".verhalten.betreuung", 90);
            std::string ei, commands;
            std::FILE* log = std::tmpfile();
            bool es = false;
            try {
                es = sameAsDirect(e, pk, 6, ei, nullptr, log);
            } catch (const sim::ProtoError& x) {
                ei = std::string("Protokollfehler: ") + x.what();
            }
            std::rewind(log);
            char buf[512];
            while (std::fgets(buf, sizeof buf, log)) commands += buf;
            std::fclose(log);
            check(es, std::string("Leicht, ") + schema::kProfileKeys[pk] + ": " + ei);
            check(contains(commands, "stufe=leicht"), std::string("Leicht per Name gestartet, ") + schema::kProfileKeys[pk]);
            check(!contains(commands, "abgabe"), std::string("Leicht ohne Betreuung, ") + schema::kProfileKeys[pk]);
            note(std::string("Leicht, ") + schema::kProfileKeys[pk] + ": " + ei);
        }
    }
    // Regler aus Runde G an (mittlere Zone, Heil-Buff, Haeufchen nachts, Spass-Abbau, Licht an am
    // Morgen, Mindestdauer mit Schulende 8:00): Kind fragt E/H in "kann" und die starke Zone ab
    SimConfig g;
    for (const auto& e : std::vector<std::pair<const char*, double>>{{"hp.mittel_unter", 50},
                                                                      {"hp.medizin_modus", 1},
                                                                      {"schlaf.haeufchen_nacht_max", 1},
                                                                      {"schlaf.schonzeit_haeufchen", 1},
                                                                      {"schlaf.schonzeit_spass_modus", 1},
                                                                      {"schlaf.schonzeit_spass", 100},
                                                                      {"betreuung.min_dauer", 120},
                                                                      {"tagesabschnitte.mittag_ab", 480},
                                                                      {"profile.aktiv.verhalten.licht_morgen", 60},
                                                                      {"profile.normal.verhalten.licht_morgen", 80},
                                                                      {"profile.faul.verhalten.licht_morgen", 100},
                                                                      {"profile.aktiv.verhalten.betreuung", 50}}) {
        sim::setNum(g, e.first, e.second);
    }
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        std::string gi;
        bool gs = false;
        try {
            gs = sameAsDirect(g, pk, 6, gi);
        } catch (const sim::ProtoError& e) {
            gi = std::string("Protokollfehler: ") + e.what();
        }
        check(gs, std::string("Regler aus Runde G, ") + schema::kProfileKeys[pk] + ": " + gi);
        note(std::string("Runde G, ") + schema::kProfileKeys[pk] + ": " + gi);
    }
    // Ruhiges Spiel und Erholung bei mittlerer Zone an (mit der Sackgasse aus der Analyse: Spielen
    // ab 60 HP, Heil-Buff nur Stillstand, mittlere Zone): Kind spielt ueber S in "kann" auch ruhig
    SimConfig q;
    for (const auto& e : std::vector<std::pair<const char*, double>>{{"aktionen.spielen_ab_hp", 60},
                                                                      {"aktionen.spielen_krank_spass", 50},
                                                                      {"aktionen.spielen_krank_fitness", 50},
                                                                      {"hp.mittel_unter", 50},
                                                                      {"hp.mittel_erholung", 1},
                                                                      {"hp.medizin_modus", 1}}) {
        sim::setNum(q, e.first, e.second);
    }
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        std::string qi;
        bool qs = false;
        try {
            qs = sameAsDirect(q, pk, 6, qi);
        } catch (const sim::ProtoError& e) {
            qi = std::string("Protokollfehler: ") + e.what();
        }
        check(qs, std::string("ruhiges Spiel + Erholung bei mittlerer Zone, ") + schema::kProfileKeys[pk] + ": " + qi);
        note(std::string("ruhiges Spiel + Erholung, ") + schema::kProfileKeys[pk] + ": " + qi);
    }
    // Betreuung "sinkt langsam" und Kontroll-Blick an (Blicke auch nachts, Zufallskrankheit haeufig
    // fuer Medizin in der Nacht, Betreuung bei allen Profilen): das Licht-aus am Ende des
    // Kontroll-Blicks ist ein eigener Halt der Vorhersage
    for (double wl : {1.0, 0.0}) {
        SimConfig n;
        for (const auto& e : std::vector<std::pair<const char*, double>>{{"betreuung.modus", 1},
                                                                          {"betreuung.abbau", 40},
                                                                          {"schlaf.aufwachen_licht", wl},
                                                                          {"hp.krankheit_chance", 40},
                                                                          {"profile.aktiv.verhalten.nacht_licht", 100},
                                                                          {"profile.normal.verhalten.nacht_licht", 60},
                                                                          {"profile.faul.verhalten.nacht_licht", 30},
                                                                          {"profile.normal.blick.nacht", 90},
                                                                          {"profile.faul.blick.nacht", 120},
                                                                          {"profile.aktiv.verhalten.betreuung", 50},
                                                                          {"profile.faul.verhalten.vergessen", 50}}) {
            sim::setNum(n, e.first, e.second);
        }
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            std::string ni;
            bool ns = false;
            try {
                ns = sameAsDirect(n, pk, 6, ni);
            } catch (const sim::ProtoError& e) {
                ni = std::string("Protokollfehler: ") + e.what();
            }
            const std::string what = "Betreuung sinkt langsam + Kontroll-Blick (aufwachen_licht " + std::to_string(static_cast<int>(wl)) + "), ";
            check(ns, what + schema::kProfileKeys[pk] + ": " + ni);
            note(what + schema::kProfileKeys[pk] + ": " + ni);
        }
    }
    // Regeln aus Runde J (Standard an): Zufallskrankheit haeufig und lange, Blicke nachts, viel
    // Vergessen (Pflege nur nach abgelehnter Medizin, Grund ueber medizin_grund), Medizin weckt nachts,
    // Wiedereinschlafen, unruhige Nacht ab 18:00 (Nickerchen im Fenster)
    {
        SimConfig j;
        for (const auto& e : std::vector<std::pair<const char*, double>>{{"hp.krankheit_chance", 40},
                                                                          {"hp.gesund_ab", 90},
                                                                          {"schlaf.unruhig.ab", 1080},
                                                                          {"schlaf.wieder_einschlafen_an", 30},
                                                                          {"profile.aktiv.verhalten.vergessen", 60},
                                                                          {"profile.normal.verhalten.vergessen", 100},
                                                                          {"profile.normal.blick.nacht", 90},
                                                                          {"profile.faul.verhalten.vergessen", 80},
                                                                          {"profile.faul.blick.nacht", 120}}) {
            sim::setNum(j, e.first, e.second);
        }
        for (int pk = 0; pk < schema::kProfileCount; pk++) {
            std::string ji;
            bool js = false;
            try {
                js = sameAsDirect(j, pk, 6, ji);
            } catch (const sim::ProtoError& e) {
                ji = std::string("Protokollfehler: ") + e.what();
            }
            check(js, std::string("Regeln aus Runde J, ") + schema::kProfileKeys[pk] + ": " + ji);
            note(std::string("Runde J, ") + schema::kProfileKeys[pk] + ": " + ji);
        }
    }
}

void testReplay() {
    std::string transcript;
    std::FILE* log = std::tmpfile();
    std::string info;
    bool same = false;
    try {
        same = sameAsDirect(SimConfig{}, 1, 3, info, &transcript, log);
    } catch (const sim::ProtoError& e) {
        info = std::string("Protokollfehler: ") + e.what();
    }
    check(same, "Lauf fuer das Replay: " + info);
    // Befehlsdatei in eine frische Konsole: dieselben Antworten Zeichen fuer Zeichen
    std::rewind(log);
    std::string replayOut;
    {
        SimConfig cfg;
        sim::ConfigHost host(cfg);
        struct Sink : console::Output {
            std::string* t;
            explicit Sink(std::string* x) : t(x) {}
            virtual ~Sink() = default;
            void write(const char* d, size_t n) override { t->append(d, n); }
        } sink(&replayOut);
        console::Console con(cfg.bal, sink, &host);
        char buf[512];
        long lines = 0;
        while (std::fgets(buf, sizeof buf, log)) {
            std::string l(buf);
            while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
            con.execute(l.c_str());
            lines++;
        }
        note(std::to_string(lines) + " Zeilen Befehlsdatei, " + std::to_string(transcript.size() / 1024) + " KB Antworten");
    }
    std::fclose(log);
    check(!transcript.empty() && replayOut == transcript, "Replay: Antworten gleich");
}

// Console::check() answers what Console::act() is going to answer (done, reason, cause, asleep), without changing anything: the save data
// (the whole pet, the state of the random generator) are the same before and after it, nothing is written and nobody is woken. Every action
// is compared in a row of states; after act() the state is restored.
void testCheckFunction() {
    using console::Action;
    using console::ActResult;
    using console::Refusal;
    struct Probe {
        Action action;
        int index;
    };
    const Probe probes[] = {{Action::Look, -1},        {Action::Feed, -1},       {Action::Cake, -1},       {Action::Play, -1},
                            {Action::Bath, -1},        {Action::Clean, -1},      {Action::Clean, 0},       {Action::Clean, 9},
                            {Action::CleanAll, -1},    {Action::Medicine, -1},   {Action::LightOff, -1},   {Action::LightOn, -1},
                            {Action::LightToggle, -1}, {Action::DaycareIn, -1},  {Action::DaycareOut, -1}, {Action::Wake, -1}};
    int compared = 0;
    auto compare = [&](Session& S, const std::string& label) {
        console::Console& C = S.con();
        for (const Probe& probe : probes) {
            const std::string what = label + ": Aktion " + std::to_string(static_cast<int>(probe.action)) + " Index " + std::to_string(probe.index);
            console::SaveData before;
            console::SaveData after;
            C.save(before);
            S.take();
            const console::Console& constant = C;
            const ActResult checked = constant.check(probe.action, probe.index);
            C.save(after);
            check(std::memcmp(&before, &after, sizeof(before)) == 0 && S.take().empty(), what + ": check aendert und schreibt nichts");
            check(!checked.woke, what + ": check weckt nicht");
            const ActResult done = C.act(probe.action, 0.5, probe.index);
            check(checked.done == done.done && checked.reason == done.reason && checked.cause == done.cause && checked.asleep == done.asleep,
                  what + ": check wie act");
            ++compared;
            if (C.started()) check(C.restore(before) == console::SaveStatus::Ok, what + ": Stand zurueck");
        }
    };
    {
        Session S;
        compare(S, "ohne Leben");
        S.ok("start seed=1 uhr=21:00");
        compare(S, "ohne Spielminute");
        S.ok("time run 1");
        compare(S, "Ei");
    }
    {
        Session S;
        S.ok("start seed=1 uhr=12:00");
        S.reply("time run until rng");
        compare(S, "frisch geschluepft");
        S.ok("set satt 95");
        S.ok("set hp 30");
        S.ok("set hyg 100");
        compare(S, "satt, schwach, sauber");
        S.ok("set satt 5");
        S.ok("set fit 0");
        S.ok("set hyg 5");
        S.ok("set hp 40");
        S.ok("time run 1");
        compare(S, "krank mit starkem Mangel");
        S.ok("set hp.medizin_ablehnen 1");
        compare(S, "krank mit starkem Mangel, Ablehnung an");
        S.ok("set satt 100");
        S.ok("set fit 100");
        S.ok("set spass 100");
        S.ok("set hyg 100");
        compare(S, "krank ohne Mangel");
        check(S.con().act(Action::Medicine).done, "Medizin ok");
        compare(S, "Heil-Buff laeuft");
        S.ok("set hp 100");
        S.ok("act licht_aus");
        compare(S, "Lampe aus");
        S.ok("act licht_an");
        check(S.con().act(Action::DaycareIn).done, "abgegeben");
        compare(S, "Betreuung zu kurz");
        S.ok("time run 60");
        compare(S, "Betreuung lang genug");
    }
    for (const bool night : {false, true}) {
        for (const bool heap : {false, true}) {
            Session S;
            const std::string w = std::string(night ? "Nachtschlaf" : "Nickerchen") + (heap ? " mit Haeufchen" : "");
            check(makeSleeper(S, night, heap), w + ": Tier schlaeft");
            compare(S, w);
            check(S.pet().asleep(), w + ": schlaeft nach den Vergleichen noch");
            check(S.con().check(Action::Play).asleep, w + ": check meldet asleep");
            S.ok("set fit 0");
            S.ok("set satt 0");
            compare(S, w + ", abgelehnt");
        }
    }
    {
        Session S;
        S.ok("start seed=1 uhr=21:00");
        S.reply("time run until rng");
        S.ok("set hp 0");
        S.ok("set satt 0");
        S.reply("time run 5");
        check(S.pet().dead(), "tot");
        compare(S, "tot");
    }
    check(compared > 200, "alle Faelle verglichen: " + std::to_string(compared));
}

// Console::bookPlay(): the booking of a round that was allowed when it began. A sleeping pet just above the fitness limit is woken (which
// takes it below) and the round is booked all the same; only the gate (no life, dead, egg) still refuses; the values stay in 0-100.
void testBookPlay() {
    using console::Action;
    using console::ActResult;
    using console::Refusal;
    {
        Session S;
        console::Console& C = S.con();
        check(C.bookPlay(1.0).reason == Refusal::NoLife, "ohne Leben: NoLife");
        S.ok("start seed=1 uhr=21:00");
        S.ok("time run 1");
        check(C.bookPlay(1.0).reason == Refusal::Egg, "Ei: abgelehnt");
    }
    {
        Session S;
        console::Console& C = S.con();
        check(makeSleeper(S, false, false), "Nickerchen: Tier schlaeft");
        S.ok("set fit 42");
        S.ok("set spass 20");
        check(S.pet().asleep() && C.check(Action::Play).done, "Fitness 42, schlafend: Spielen erlaubt");
        check(C.act(Action::Wake).woke && S.pet().fit == 37 && S.pet().spass == 17, "geweckt: Fitness 37, Spass 17");
        check(C.check(Action::Play).reason == Refusal::PlayFitness, "nach dem Wecken laege es unter der Grenze");
        S.take();
        const ActResult r = C.bookPlay(0.5);
        check(r.done && !r.woke && !r.asleep && r.reason == Refusal::None, "die erlaubte Runde wird gebucht");
        check(S.pet().fit == 17 && S.pet().spass == 57, "Kosten und Spass wie beim Spielen: Fitness 37-20, Spass 17+30+10");
        check(S.take().empty(), "bookPlay schreibt keine Zeile");
        // the values do not leave the range: the fitness may be used up by now
        S.ok("set fit 5");
        S.ok("set spass 90");
        check(C.bookPlay(1.0).done && S.pet().fit == 0 && S.pet().spass == 100, "Fitness nicht unter 0, Spass nicht ueber 100");
    }
    {
        // asleep again by the time of the booking: the round wakes it like any play
        Session S;
        console::Console& C = S.con();
        check(makeSleeper(S, true, false), "Nachtschlaf: Tier schlaeft");
        const ActResult r = C.bookPlay(0.0);
        check(r.done && r.woke && r.asleep && !S.pet().asleep(), "schlafend gebucht: geweckt");
    }
    {
        Session S;
        console::Console& C = S.con();
        S.ok("start seed=1 uhr=21:00");
        S.reply("time run until rng");
        S.ok("set hp 0");
        S.ok("set satt 0");
        S.reply("time run 5");
        check(S.pet().dead(), "tot");
        const double spass = S.pet().spass;
        check(C.bookPlay(1.0).reason == Refusal::Dead && S.pet().spass == spass, "tot: abgelehnt, nichts gebucht");
    }
}

}  // namespace

void consoleCases() {
    runCase("Konsole: Zahlen lesen und schreiben (exakt, dezimal), Dauer, Uhrzeit, Ganzzahlen", testNumbers);
    runCase("Konsole: Befehle, Antwortformat, Fehler, Tasten nicht verfuegbar", testCommands);
    runCase("Konsole: Aktionen, Bedingungen, spaete Begrenzung", testActions);
    runCase("Konsole: Licht im Ei, Taghell im Ei, jede andere Aktion im Ei abgelehnt (Text unveraendert)", testLampInEgg);
    runCase("Konsole: Console::act, Gruende der Ablehnungen und Wirkung ohne Antwortzeile", testActFunction);
    runCase("Konsole: Console::check antwortet wie act und aendert nichts", testCheckFunction);
    runCase("Konsole: Console::bookPlay bucht die erlaubte Runde ohne die Regeln der Aktion", testBookPlay);
    runCase("Konsole: schlafendes Tier und Pflege (Saubermachen weckt nur ausgefuehrt, alles andere auch abgelehnt, Wecken kostet Fitness und Spass)",
            testSleepCare);
    runCase("Konsole: time run (Dauer, until, Bedingungen, draw), Ereignisse, time warp", testTimeRun);
    runCase("Konsole: das Lebensende wartet in der Betreuung (Engel erst nach der Rueckkehr)", testLifeEndInDaycare);
    runCase("Konsole: Gastgeber-Aufrufe begin, advance, lifeCount, setEvents (ohne Antwortzeile)", testHostCalls);
    runCase("Konsole: Gastgeber-Haken command und help (Firmware)", testHostHooks);
    runCase("Test-Kind ueber das Protokoll: gleiche Kennzahlen und Aggregate wie direkt", testKidViaProtocol);
    runCase("Replay: Befehlsdatei ergibt dieselben Antworten", testReplay);
}

}  // namespace test
}  // namespace tama
