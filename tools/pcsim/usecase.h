// Parser and runner of the script files (usecases). Format and canonical form: tools/pcsim/script.h.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <regex>
#include <string>
#include <vector>

#include "tools/pcsim/capture.h"

namespace pcsim {

enum class UcKind : uint8_t {
    Usecase, Covers, Only, Step, Press, Hold, Cmd, CmdErr, Wait, ExpectLog, ExpectNoLog, ExpectCount, AllowLog, State, Restart, Shot
};

struct UcOp {
    UcKind kind;
    std::string file;       // as named in messages
    int line = 0;
    int step = -1;          // index of the step the instruction belongs to (-1: before the first one)
    std::string text;       // title, reference, only, step, command, regex, state name, shot file
    uint8_t keys = 0;       // Press, Hold
    uint32_t ms = 0;        // Hold, Wait, ExpectLog (within), ExpectNoLog (for), Restart (after)
    bool after = false;     // Restart: "after" was given
    uint32_t count = 0;     // ExpectCount
    std::string field;      // ExpectLog: where <field> <op> <number>; field empty = no where
    std::string whereOp;
    std::string number;
    std::shared_ptr<std::regex> re;  // ExpectLog, ExpectNoLog, ExpectCount, AllowLog
};

struct Usecase {
    std::string title;
    std::vector<std::string> covers;
    std::string only;                // "", "sil" or "hil"
    std::vector<std::string> steps;
    std::vector<UcOp> ops;
};

// Reads and parses the file with its start files; false with "file:line: reason: text" in err.
bool parseUsecase(const std::string& path, Usecase& out, std::string& err);
// The resolved instruction list in the canonical text form (tamasim --check).
std::string canonicalForm(const Usecase& uc);

struct UcRunOptions {
    std::string shotDir;
    std::string reportFile;          // empty = no report
    std::string carryFile;           // part 2 and later: the state handed over by the part before
    int part = 1;
    // Command line of the next part without --part, --carry and --utc-s, and the file for the hand-over state.
    std::string nextCommandLine;
    std::string nextCarryFile;
    int64_t startUtc = 0;            // world time of this part at simulated time 0
};

class UsecaseRunner {
public:
    UsecaseRunner(const Usecase& uc, const UcRunOptions& opt);
    // Loads the state of the parts before (part 2 and later).
    bool init(std::string& err);
    // Every finished log line of the application (from the line tap).
    void record(const char* line, LogLevel level);
    // Call after every pass of the application; true when the usecase (or this part of it) has ended.
    bool step();
    // After step() returned true: starts the next part if a restart is due (waits for it) and returns the exit code of the program.
    int finish();
    // Report of a usecase that runs nowhere here ("only hil").
    void writeSkipped() const;

private:
    struct Line {
        std::string text;
        LogLevel level = LogLevel::Info;
        bool hidden = false;         // reply to an internal command: no expect sees it
    };
    struct State {
        std::string name;
        bool comparable = true;
        std::string line;
    };
    enum class Phase : uint8_t { BootCheck, AliveOn, Run };

    bool runOp(const UcOp& op);      // true = done, go on with the next one
    void send(const std::string& line);
    int reply();                     // index of the reply line since send(), -1 = none yet
    void startWait(uint32_t ms);
    bool waitOver() const;
    bool checkWarnings();
    bool findLine(const UcOp& op);   // a visible line since the last input matches (ExpectLog, ExpectNoLog)
    bool checkCounts();
    void fail(const UcOp* op, const std::string& expected, const std::string& reason);
    void writeReport(const char* result) const;
    bool writeCarry(const std::string& path) const;
    uint64_t elapsedMs() const;

    Usecase uc_;
    UcRunOptions opt_;
    std::vector<Line> log_;
    std::vector<State> states_;
    Phase phase_ = Phase::BootCheck;
    size_t pc_ = 0;
    int sub_ = 0;                    // progress inside the current instruction
    bool subStarted_ = false;        // AliveOn: command sent
    size_t mark_ = 0;                // first line after the last input
    size_t scanned_ = 0;             // lines checked for warnings
    size_t searched_ = 0;            // lines of the current expect already tried
    size_t sent_ = 0;                // lines before the last command
    uint64_t until_ = 0;
    uint64_t carriedMs_ = 0;         // simulated time of the parts before
    bool comparable_ = true;
    bool ended_ = false;
    bool failed_ = false;
    bool restartDue_ = false;
    uint32_t restartAfterMs_ = 0;
    // Failure of the report
    std::string failFile_, failExpected_, failReason_;
    int failLine_ = 0;
    int failStep_ = -1;
};

}  // namespace pcsim
