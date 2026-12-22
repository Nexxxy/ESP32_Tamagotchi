// Tests: the save data (Console::save / restore, src/core/console, Pet::snapshot / restore, src/core/game/snapshot.cpp).
//
// The main test: a life that is saved, loaded into a fresh console and played on gives exactly the same replies, events, values and
// random state as the life that was never saved.

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "src/core/console/console.h"
#include "src/core/game/game.h"
#include "tools/sim/test_session.h"
#include "tools/sim/test_util.h"

namespace tama {
namespace test {

namespace {

// What the player does for a number of rounds of 30 minutes: care actions (errors are fine, they are part of the output), the
// lamp, a daycare stay and two off times, a state dump now and then. Returns everything the console wrote.
std::string routine(Session& S, int rounds, int firstRound = 0) {
    std::string out;
    auto cmd = [&](const std::string& c) {
        for (const std::string& l : S.send(c)) out += l + "\n";
    };
    for (int r = firstRound; r < firstRound + rounds; r++) {
        cmd("time run 30");
        cmd("act blick");
        if (r % 2 == 0) {
            cmd("act fuettern");
            cmd("act spielen 0.7");
            cmd("act baden");
        }
        if (r % 3 == 0) {
            cmd("act sauber");
            cmd("act medizin");
        }
        if (r % 5 == 0) cmd("act licht");
        if (r % 5 == 2) cmd("act licht_an");
        if (r % 9 == 4) cmd("act kuchen");
        if (r % 11 == 6) cmd("act wecken");
        if (r == 7 || r == 41) cmd("time off 95");
        if (r == 20 || r == 66) cmd("time off 700");
        if (r == 12 || r == 55) cmd("act abgabe");
        if (r == 16 || r == 60) cmd("act abholen");
        if (r % 10 == 0) cmd("state");
    }
    cmd("get");
    return out;
}

bool sameSave(const console::SaveData& a, const console::SaveData& b) { return std::memcmp(&a, &b, sizeof a) == 0; }

void roundTrip(const char* level, uint32_t seed, const char* uhr) {
    const std::string what = std::string(level) + " seed " + std::to_string(seed);
    Session A;
    A.ok("evt on");
    A.ok(std::string("start seed=") + std::to_string(seed) + " stufe=" + level + " uhr=" + uhr);
    routine(A, 40);
    console::SaveData saved;
    A.con().save(saved, console::kSaveEvolutionPending, 987654321u);
    check(saved.magic == console::kSaveMagic && saved.version == console::kSaveVersion && saved.flags == console::kSaveEvolutionPending &&
              saved.stamp == 987654321u,
          what + ": header of the save data");
    check(saved.checksum == console::saveChecksum(saved), what + ": checksum");

    Session B;
    B.ok("evt on");
    const console::SaveStatus st = B.con().restore(saved);
    check(st == console::SaveStatus::Ok, what + ": restore ok");
    console::SaveData again;
    B.con().save(again, saved.flags, saved.stamp);
    check(sameSave(saved, again), what + ": save, restore, save gives the same data");
    check(B.con().started() && B.con().seed() == seed && B.con().lifeCount() == A.con().lifeCount() &&
              B.con().rngState() == A.con().rngState() && B.con().level() == A.con().level(),
          what + ": seed, random state, life count and level restored");
    check(B.reply("get") == A.reply("get"), what + ": the same status line");

    // both go on with the same routine: everything they write must be the same
    const std::string oa = routine(A, 60, 40), ob = routine(B, 60, 40);
    check(oa == ob, what + ": the loaded life plays on exactly like the one that was never saved");
    note(what + ": " + std::to_string(oa.size() / 1024) + " KB of output compared");
    console::SaveData sa, sb;
    A.con().save(sa);
    B.con().save(sb);
    check(sameSave(sa, sb), what + ": the save data after the run are the same");
}

void testRoundTrip() {
    roundTrip("normal", 1, "10:00");
    roundTrip("normal", 7, "17:45");
    roundTrip("schwer", 3, "06:30");
    roundTrip("ultra", 11, "21:10");
    roundTrip("leicht", 5, "08:00");
}

void testRejects() {
    Session A;
    A.ok("start seed=5 uhr=10:00");
    A.ok("time warp 300");
    console::SaveData good;
    A.con().save(good);
    A.ok("act fuettern");  // A is not what it was when saved
    console::SaveData now;

    auto expectRejected = [&](console::SaveData bad, console::SaveStatus want, const std::string& what) {
        console::SaveData before;
        A.con().save(before);
        const console::SaveStatus got = A.con().restore(bad);
        console::SaveData after;
        A.con().save(after);
        check(got == want, what + ": status " + std::to_string(static_cast<int>(got)));
        check(sameSave(before, after), what + ": nothing changed");
    };
    console::SaveData bad = good;
    bad.magic ^= 1;
    expectRejected(bad, console::SaveStatus::BadMagic, "wrong magic");
    bad = good;
    bad.version = console::kSaveVersion + 1;
    expectRejected(bad, console::SaveStatus::BadVersion, "other version");
    bad = good;
    bad.version = console::kSaveVersion - 1;
    expectRejected(bad, console::SaveStatus::BadVersion, "older version");
    bad = good;
    bad.pet.words[3] ^= 0x10;
    expectRejected(bad, console::SaveStatus::BadChecksum, "a bit flipped in the pet");
    bad = good;
    bad.seed ^= 0x8000;
    expectRejected(bad, console::SaveStatus::BadChecksum, "a bit flipped in the seed");
    bad = good;
    bad.checksum ^= 1;
    expectRejected(bad, console::SaveStatus::BadChecksum, "checksum itself");
    // valid checksum, invalid contents
    bad = good;
    bad.level = 3;
    bad.checksum = console::saveChecksum(bad);
    expectRejected(bad, console::SaveStatus::Invalid, "level 3 (Alle) is no level of a life");
    bad = good;
    bad.clock = 1440;
    bad.checksum = console::saveChecksum(bad);
    expectRejected(bad, console::SaveStatus::Invalid, "start clock out of range");
    bad = good;
    bad.pet.count = 5;
    bad.checksum = console::saveChecksum(bad);
    expectRejected(bad, console::SaveStatus::Invalid, "pet snapshot too short");
    bad = good;
    bad.pet.count = game::kPetSnapshotWords + 1;
    bad.checksum = console::saveChecksum(bad);
    expectRejected(bad, console::SaveStatus::Invalid, "pet snapshot too long");
    check(A.con().restore(good) == console::SaveStatus::Ok, "the untouched data load");
    A.con().save(now);
    check(sameSave(now, good), "after loading the console is where it was saved");
}

void testNoLifeAndSize() {
    Session A;
    console::SaveData d;
    A.con().save(d);
    Session B;
    B.ok("start seed=3");
    check(B.con().restore(d) == console::SaveStatus::Ok, "save data without a life load");
    check(!B.con().started() && B.reply("info").find("leben=0") != std::string::npos, "loading no life leaves no life");

    Session C;
    C.ok("start seed=1");
    console::SaveData s;
    C.con().save(s);
    note("save data: " + std::to_string(sizeof(console::SaveData)) + " bytes, " + std::to_string(s.pet.count) + " pet words of " +
         std::to_string(game::kPetSnapshotWords));
    check(s.pet.count > 40 && s.pet.count + 8 <= static_cast<uint32_t>(game::kPetSnapshotWords), "the pet snapshot fits with room to spare");
    check(sizeof(console::SaveData) <= 800, "the save data are a few hundred bytes");
}

// Everything that is part of the state survives: sleep, lamp, daycare, heaps, illness, medicine buff, clock offset, grace period
void testStateSurvives() {
    Session A;
    A.ok("start seed=21 uhr=17:30");
    A.ok("time warp 300");
    A.ok("act licht");
    A.ok("time warp 25");  // asleep
    A.ok("time off 111");
    A.ok("set hp 40");
    A.ok("time warp 3");
    console::SaveData d;
    A.con().save(d);
    Session B;
    check(B.con().restore(d) == console::SaveStatus::Ok, "restore");
    const game::Pet &a = A.pet(), &b = B.pet();
    check(a.mode() == b.mode() && a.stage() == b.stage() && a.minute() == b.minute() && a.lampOn() == b.lampOn() && a.sick() == b.sick(),
          "mode, stage, minute, lamp, illness");
    check(a.hp == b.hp && a.satt == b.satt && a.fit == b.fit && a.spass == b.spass && a.hyg == b.hyg, "values bit exact");
    check(a.clockOffset() == b.clockOffset() && a.clockOffset() == 111 && a.graceUntil() == b.graceUntil() && a.lastCare() == b.lastCare(),
          "clock offset, grace period and last care");
    check(a.info().mod == b.info().mod && a.info().day == b.info().day, "clock of the last minute step");
    check(a.poopCount() == b.poopCount() && a.total() == b.total() && a.buffUntil() == b.buffUntil(), "heaps, end of life, medicine buff");
    check(B.reply("time") == A.reply("time"), "time reply");
}

}  // namespace

void saveCases() {
    runCase("Save data: save, load, play on gives the same life (all levels)", testRoundTrip);
    runCase("Save data: wrong magic, version, checksum or contents are rejected and change nothing", testRejects);
    runCase("Save data: no life, size", testNoLifeAndSize);
    runCase("Save data: state survives (sleep, lamp, offset, grace period)", testStateSurvives);
}

}  // namespace test
}  // namespace tama
