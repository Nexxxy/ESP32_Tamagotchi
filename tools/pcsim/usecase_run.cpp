// Runner of the usecase format in the simulator (see tools/pcsim/script.h).
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>

#include <io.h>

#include "src/platform/pchost.h"
#include "tools/pcsim/script.h"
#include "tools/pcsim/shot.h"
#include "tools/pcsim/usecase.h"

namespace pcsim {

namespace {

constexpr uint32_t kReplyTimeoutMs = 3000;  // a console command must answer within this simulated time
constexpr uint32_t kPressDownMs = 150;
constexpr uint32_t kPressPauseMs = 300;
constexpr uint32_t kHoldPauseMs = 500;
constexpr const char* kSimulatorWarning = "sim: PC simulator - ";  // written at every boot of the simulator, not on the device

bool startsWith(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }

// One field of a report or hand-over file: no tabs, no line ends.
std::string field(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c == '\t' || c == '\r' || c == '\n') c = ' ';
    }
    return out;
}

std::vector<std::string> splitTabs(const std::string& line, size_t parts) {
    std::vector<std::string> out;
    size_t at = 0;
    while (out.size() + 1 < parts) {
        const size_t tab = line.find('\t', at);
        if (tab == std::string::npos) break;
        out.push_back(line.substr(at, tab - at));
        at = tab + 1;
    }
    out.push_back(line.substr(at));
    return out;
}

// "<field>=<number>" in the line, the number compared with the one of the condition.
bool whereHolds(const std::string& line, const UcOp& op) {
    const std::string key = op.field + "=";
    const double wanted = std::strtod(op.number.c_str(), nullptr);
    auto wordChar = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; };
    for (size_t at = line.find(key); at != std::string::npos; at = line.find(key, at + 1)) {
        if (at > 0 && wordChar(line[at - 1])) continue;
        size_t i = at + key.size();
        const size_t begin = i;
        if (i < line.size() && line[i] == '-') ++i;
        const size_t digits = i;
        while (i < line.size() && line[i] >= '0' && line[i] <= '9') ++i;
        if (i == digits) continue;
        if (i + 1 < line.size() && line[i] == '.' && line[i + 1] >= '0' && line[i + 1] <= '9') {
            for (++i; i < line.size() && line[i] >= '0' && line[i] <= '9';) ++i;
        }
        if (i < line.size() && (wordChar(line[i]) || line[i] == ':')) continue;  // "09:12", a hex float: no plain number
        const double value = std::strtod(line.substr(begin, i - begin).c_str(), nullptr);
        if (op.whereOp == "<=" ? value <= wanted : op.whereOp == ">=" ? value >= wanted : value == wanted) return true;
    }
    return false;
}

std::string expectedText(const UcOp& op) {
    switch (op.kind) {
        case UcKind::ExpectLog:
            return op.field.empty() ? op.text : op.text + " where " + op.field + " " + op.whereOp + " " + op.number;
        case UcKind::ExpectCount: return std::to_string(op.count) + " x " + op.text;
        default: return op.text;
    }
}

// Starts the program of the next part (in a job: it ends with this one if this one is stopped) and waits for it.
int runChild(const std::string& commandLine) {
    for (DWORD id : {STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE}) {
        SetHandleInformation(GetStdHandle(id), HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    }
    const HANDLE job = CreateJobObjectA(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job != nullptr) SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
    STARTUPINFOA si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION pi = {};
    std::string cmd = commandLine;
    if (CreateProcessA(nullptr, &cmd[0], nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi) == 0) {
        std::fprintf(stderr, "tamasim: cannot start the next part (CreateProcess error %lu)\n", static_cast<unsigned long>(GetLastError()));
        return -1;
    }
    if (job != nullptr) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (job != nullptr) CloseHandle(job);
    return static_cast<int>(code);
}

}  // namespace

UsecaseRunner::UsecaseRunner(const Usecase& uc, const UcRunOptions& opt) : uc_(uc), opt_(opt) {}

bool UsecaseRunner::init(std::string& err) {
    if (opt_.carryFile.empty()) return true;
    std::ifstream in(opt_.carryFile);
    if (!in) {
        err = "cannot read " + opt_.carryFile;
        return false;
    }
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (startsWith(line, "pc\t")) {
            pc_ = static_cast<size_t>(std::strtoull(line.c_str() + 3, nullptr, 10));
        } else if (startsWith(line, "elapsed\t")) {
            carriedMs_ = std::strtoull(line.c_str() + 8, nullptr, 10);
        } else if (startsWith(line, "comparable\t")) {
            comparable_ = line.back() == '1';
        } else if (startsWith(line, "state\t")) {
            const std::vector<std::string> p = splitTabs(line, 4);
            if (p.size() == 4) states_.push_back({p[1], p[2] == "1", p[3]});
        } else if (startsWith(line, "log\t")) {
            const std::vector<std::string> p = splitTabs(line, 4);
            if (p.size() == 4) log_.push_back({p[3], static_cast<LogLevel>(std::atoi(p[1].c_str())), p[2] == "1"});
        }
    }
    in.close();
    DeleteFileA(opt_.carryFile.c_str());
    // The restart is an input: the lines of the new boot are the ones "since the last input". The lines before are checked already.
    mark_ = scanned_ = log_.size();
    return true;
}

bool UsecaseRunner::writeCarry(const std::string& path) const {
    std::ofstream out(path, std::ios::trunc);
    out << "pc\t" << pc_ << "\nelapsed\t" << elapsedMs() << "\ncomparable\t" << (comparable_ ? 1 : 0) << '\n';
    for (const State& s : states_) out << "state\t" << s.name << '\t' << (s.comparable ? 1 : 0) << '\t' << field(s.line) << '\n';
    for (const Line& l : log_) out << "log\t" << static_cast<int>(l.level) << '\t' << (l.hidden ? 1 : 0) << '\t' << l.text << '\n';
    return static_cast<bool>(out);
}

uint64_t UsecaseRunner::elapsedMs() const { return carriedMs_ + pchost::nowUs() / 1000; }

void UsecaseRunner::record(const char* line, LogLevel level) {
    // Patterns see the text of the message only: the time stamp "<millis> ] " goes.
    const char* p = line;
    while (*p >= '0' && *p <= '9') ++p;
    if (p != line && p[0] == ' ' && p[1] == ']' && p[2] == ' ') {
        p += 3;
    } else {
        p = line;
    }
    if (*p == '\0') return;
    log_.push_back({p, level, false});
}

void UsecaseRunner::send(const std::string& line) {
    sent_ = log_.size();
    pchost::pushConsoleLine(line);
    startWait(kReplyTimeoutMs);
}

int UsecaseRunner::reply() {
    for (size_t i = sent_; i < log_.size(); ++i) {
        if (startsWith(log_[i].text, "> ok") || startsWith(log_[i].text, "> err")) return static_cast<int>(i);
    }
    return -1;
}

void UsecaseRunner::startWait(uint32_t ms) {
    until_ = pchost::nowUs() + static_cast<uint64_t>(ms) * 1000;
    if (pchost::isVirtual()) pchost::setDeadlineUs(until_);
}

bool UsecaseRunner::waitOver() const { return pchost::nowUs() >= until_; }

void UsecaseRunner::fail(const UcOp* op, const std::string& expected, const std::string& reason) {
    failed_ = ended_ = true;
    failFile_ = op != nullptr ? op->file : std::string();
    failLine_ = op != nullptr ? op->line : 0;
    failStep_ = op != nullptr ? op->step : -1;
    failExpected_ = expected;
    failReason_ = reason;
    std::fprintf(stderr, "script: FAIL %s:%d: %s (%s)\n", failFile_.c_str(), failLine_, reason.c_str(), expected.c_str());
}

bool UsecaseRunner::checkWarnings() {
    for (; scanned_ < log_.size(); ++scanned_) {
        const Line& l = log_[scanned_];
        if (l.level == LogLevel::Info || startsWith(l.text, kSimulatorWarning)) continue;
        bool allowed = false;
        for (const UcOp& op : uc_.ops) {
            if (op.kind == UcKind::AllowLog && std::regex_search(l.text, *op.re)) allowed = true;
        }
        if (!allowed) {
            const UcOp* at = uc_.ops.empty() ? nullptr : &uc_.ops[pc_ < uc_.ops.size() ? pc_ : uc_.ops.size() - 1];
            fail(at, "no warning and no error in the log", std::string(l.level == LogLevel::Error ? "error" : "warning") + ": " + l.text);
            return false;
        }
    }
    return true;
}

bool UsecaseRunner::findLine(const UcOp& op) {
    for (; searched_ < log_.size(); ++searched_) {
        const Line& l = log_[searched_];
        if (!l.hidden && std::regex_search(l.text, *op.re) && (op.field.empty() || whereHolds(l.text, op))) return true;
    }
    return false;
}

bool UsecaseRunner::checkCounts() {
    for (const UcOp& op : uc_.ops) {
        if (op.kind != UcKind::ExpectCount) continue;
        uint32_t n = 0;
        for (const Line& l : log_) {
            if (!l.hidden && std::regex_search(l.text, *op.re)) ++n;
        }
        if (n != op.count) {
            fail(&op, expectedText(op), "counted " + std::to_string(n) + " matching lines");
            return false;
        }
    }
    return true;
}

bool UsecaseRunner::runOp(const UcOp& op) {
    switch (op.kind) {
        case UcKind::Press:
        case UcKind::Hold: {
            if (sub_ == 0) {
                mark_ = log_.size();
                for (int i = 0; i < 3; ++i) {
                    if ((op.keys & (1u << i)) != 0) pchost::setKey(i, true);
                }
                startWait(op.kind == UcKind::Press ? kPressDownMs : op.ms);
                sub_ = 1;
                return false;
            }
            if (!waitOver()) return false;
            if (sub_ == 1) {
                for (int i = 0; i < 3; ++i) {
                    if ((op.keys & (1u << i)) != 0) pchost::setKey(i, false);
                }
                startWait(op.kind == UcKind::Press ? kPressPauseMs : kHoldPauseMs);
                sub_ = 2;
                return false;
            }
            return true;
        }
        case UcKind::Cmd:
        case UcKind::CmdErr: {
            if (sub_ == 0) {
                mark_ = log_.size();
                send(op.text);
                sub_ = 1;
                return false;
            }
            const int at = reply();
            if (at < 0) {
                if (waitOver()) fail(&op, op.text, "no answer from the console");
                return false;
            }
            const bool isError = startsWith(log_[at].text, "> err");
            if (isError != (op.kind == UcKind::CmdErr)) {
                fail(&op, op.text, std::string(isError ? "the console refused: " : "the console accepted, > err expected: ") + log_[at].text);
                return false;
            }
            return true;
        }
        case UcKind::Wait:
            if (sub_ == 0) {
                startWait(op.ms);
                sub_ = 1;
                if (op.ms != 0) return false;
            }
            return waitOver();
        case UcKind::ExpectLog:
        case UcKind::ExpectNoLog: {
            const bool wantLine = op.kind == UcKind::ExpectLog;
            if (sub_ == 0) {
                searched_ = mark_;
                startWait(op.ms);
                sub_ = 1;
            }
            if (findLine(op)) {
                if (wantLine) return true;
                fail(&op, expectedText(op), "a log line matches that must not: " + log_[searched_].text);
                return false;
            }
            if (!waitOver()) return false;
            if (!wantLine) return true;
            fail(&op, expectedText(op), "expected log line did not appear");
            return false;
        }
        case UcKind::State: {
            static const char* const kCommands[] = {"fmt exakt", "get", "fmt dez"};
            if (sub_ == 0) {
                send(kCommands[0]);
                sub_ = 1;
                return false;
            }
            const int at = reply();
            if (at < 0) {
                if (waitOver()) fail(&op, op.text, "state: no answer from the console");
                return false;
            }
            log_[at].hidden = true;
            if (startsWith(log_[at].text, "> err")) {
                fail(&op, op.text, "state: " + log_[at].text);
                return false;
            }
            if (sub_ == 2) states_.push_back({op.text, comparable_, log_[at].text});
            if (sub_ == 3) return true;
            send(kCommands[sub_]);
            ++sub_;
            return false;
        }
        case UcKind::Shot: {
            const bool absolute = (op.text.size() >= 2 && op.text[1] == ':') || op.text[0] == '/' || op.text[0] == '\\';
            const std::string path = absolute || opt_.shotDir.empty() ? op.text : opt_.shotDir + "/" + op.text;
            if (!saveScreenshot(path)) {
                fail(&op, op.text, "screenshot not written");
                return false;
            }
            std::fprintf(stderr, "script: screenshot %s\n", path.c_str());
            return true;
        }
        case UcKind::Restart:  // handled by step()
        case UcKind::Usecase:
        case UcKind::Covers:
        case UcKind::Only:
        case UcKind::Step:
        case UcKind::ExpectCount:
        case UcKind::AllowLog: return true;
    }
    return true;
}

bool UsecaseRunner::step() {
    if (ended_) return true;
    if (!checkWarnings()) return true;
    if (phase_ == Phase::BootCheck) {
        // Every part starts with a boot; the first one also with an empty storage.
        const std::vector<const char*> wanted =
            opt_.part == 1 ? std::vector<const char*>{"boot: ready", "game: load none"} : std::vector<const char*>{"boot: ready"};
        for (const char* text : wanted) {
            bool found = false;
            for (size_t i = mark_; i < log_.size(); ++i) {
                if (startsWith(log_[i].text, text)) found = true;
            }
            if (!found) {
                fail(uc_.ops.empty() ? nullptr : &uc_.ops[pc_ < uc_.ops.size() ? pc_ : 0], text, "start check: line missing after the boot");
                return true;
            }
        }
        phase_ = Phase::AliveOn;
    }
    if (phase_ == Phase::AliveOn) {
        // The "alive" line of every second. A firmware without the command answers "> err": no harm.
        if (!subStarted_) {
            subStarted_ = true;
            send("alive on");
            return false;
        }
        const int at = reply();
        if (at < 0) {
            if (!waitOver()) return false;
        } else {
            log_[at].hidden = true;
        }
        phase_ = Phase::Run;
    }
    for (;;) {
        if (ended_) return true;
        if (pc_ >= uc_.ops.size()) {
            ended_ = true;
            checkCounts();
            return true;
        }
        const UcOp& op = uc_.ops[pc_];
        if (op.kind == UcKind::Restart) {
            // A power cut: nothing is saved, this part ends here.
            if (op.after) comparable_ = false;
            restartAfterMs_ = op.ms;
            restartDue_ = ended_ = true;
            ++pc_;
            return true;
        }
        if (!runOp(op)) return ended_;
        if (!checkWarnings()) return true;  // blamed on the instruction that just ran
        ++pc_;
        sub_ = 0;
    }
}

int UsecaseRunner::finish() {
    if (restartDue_ && !failed_) {
        const int64_t utc = opt_.startUtc + static_cast<int64_t>(pchost::nowUs() / 1000000ULL) + (restartAfterMs_ + 999) / 1000;
        if (!writeCarry(opt_.nextCarryFile)) {
            fail(nullptr, "restart", "cannot write " + opt_.nextCarryFile);
        } else {
            std::fprintf(stderr, "script: restart (part %d)\n", opt_.part + 1);
            stopCapture();
            const std::string command =
                opt_.nextCommandLine + " --part " + std::to_string(opt_.part + 1) + " --utc-s " + std::to_string(utc);
            const int code = runChild(command);
            if (code == 0 || code == 1) return code;
            fail(nullptr, "restart", "the part after the restart ended with exit code " + std::to_string(code));
        }
    }
    stopCapture();
    writeReport(failed_ ? "failed" : "ok");
    std::fprintf(stderr, "script: %s\n", failed_ ? "FAILED" : "ok");
    return failed_ ? 1 : 0;
}

void UsecaseRunner::writeSkipped() const { writeReport("skipped"); }

void UsecaseRunner::writeReport(const char* result) const {
    if (opt_.reportFile.empty()) return;
    std::ofstream out(opt_.reportFile, std::ios::trunc);
    out << "title\t" << field(uc_.title) << '\n';
    for (const std::string& c : uc_.covers) out << "covers\t" << field(c) << '\n';
    out << "result\t" << result << '\n';
    const bool skipped = std::string(result) == "skipped";
    for (size_t i = 0; i < uc_.steps.size(); ++i) {
        const int step = static_cast<int>(i);
        const char* status = skipped || (failed_ && step > failStep_) ? "notrun" : failed_ && step == failStep_ ? "failed" : "ok";
        out << "step\t" << i + 1 << '\t' << status << '\t' << field(uc_.steps[i]) << '\n';
    }
    if (failed_) {
        const std::string step = failStep_ >= 0 ? uc_.steps[failStep_] : std::string("(before the first step)");
        out << "fail\t" << field(failFile_) << '\t' << failLine_ << '\t' << field(step) << '\t' << field(failExpected_) << '\t'
            << field(failReason_) << '\n';
    }
    for (const State& s : states_) out << "state\t" << s.name << '\t' << (s.comparable ? 1 : 0) << '\t' << field(s.line) << '\n';
    out << "comparable\t" << (comparable_ ? 1 : 0) << '\n';
    out << "duration_sim_ms\t" << (skipped ? 0 : elapsedMs()) << '\n';
}

}  // namespace pcsim
