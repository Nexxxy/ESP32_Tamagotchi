// Parser of the usecase format (see tools/pcsim/script.h). The PowerShell runner of the device reads the same files: a change here is a
// change of the contract (tests/format).
#include <cstdlib>
#include <fstream>

#include "tools/pcsim/script.h"
#include "tools/pcsim/usecase.h"

namespace pcsim {

namespace {

// One line of a file without its comment, trimmed: "#" as the first non-blank character makes the whole line a comment, " # " inside the
// line ends it ("#evt" in a pattern is no comment).
std::string stripLine(std::string raw, bool first) {
    if (first && raw.rfind("\xEF\xBB\xBF", 0) == 0) raw.erase(0, 3);
    if (!raw.empty() && raw.back() == '\r') raw.pop_back();
    for (char& c : raw) {
        if (c == '\t') c = ' ';  // a tab counts as a blank (and the canonical form separates its fields with tabs)
    }
    const size_t start = raw.find_first_not_of(" \t");
    if (start == std::string::npos || raw[start] == '#') return std::string();
    const size_t comment = raw.find(" # ");
    if (comment != std::string::npos) raw.erase(comment);
    return trim(raw);
}

bool isWord(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    }
    return true;
}

// Takes " <keyword> <time>" off the end of spec: 0 = not there (the keyword is part of the regex), 1 = taken, -1 = a bad time.
int takeTime(std::string& spec, const char* keyword, uint32_t& ms) {
    const std::string key = std::string(" ") + keyword + " ";
    const size_t at = spec.rfind(key);
    if (at == std::string::npos) return 0;
    const std::string rest = trim(spec.substr(at + key.size()));
    if (rest.empty() || rest.find_first_of(" \t") != std::string::npos || rest[0] < '0' || rest[0] > '9') return 0;
    if (!parseTime(rest, ms)) return -1;
    spec = trim(spec.substr(0, at));
    return 1;
}

// Takes " where <field> <op> <number>" off the end of spec: 0 = not there, 1 = taken, -1 = a bad condition.
int takeWhere(std::string& spec, UcOp& op) {
    const size_t at = spec.rfind(" where ");
    if (at == std::string::npos) return 0;
    std::string field, rest, relation, number;
    splitWord(trim(spec.substr(at + 7)), field, rest);
    splitWord(rest, relation, number);
    if (relation.empty() || relation.find_first_not_of("<>=!") != std::string::npos) return 0;
    char* end = nullptr;
    std::strtod(number.c_str(), &end);
    if (!isWord(field) || (relation != "<=" && relation != ">=" && relation != "==") || number.empty() || *end != '\0') return -1;
    op.field = field;
    op.whereOp = relation;
    op.number = number;
    spec = trim(spec.substr(0, at));
    return 1;
}

bool compileRegex(const std::string& pattern, UcOp& op) {
    if (pattern.empty()) return false;
    try {
        op.re = std::make_shared<std::regex>(pattern, std::regex::ECMAScript);
    } catch (const std::regex_error&) {
        return false;
    }
    op.text = pattern;
    return true;
}

std::string directoryOf(const std::string& path) {
    const size_t cut = path.find_last_of("/\\");
    return cut == std::string::npos ? std::string(".") : path.substr(0, cut);
}

struct Parser {
    Usecase& uc;
    std::string& err;
    std::string dir;      // folder of the usecase file: the start files lie in <dir>/start
    int step = -1;

    bool fileError(const std::string& file, int line, const std::string& why, const std::string& text) {
        err = file + ":" + std::to_string(line) + ": " + why + (text.empty() ? "" : ": " + text);
        return false;
    }

    bool parseFile(const std::string& path, const std::string& shown, bool isStart) {
        std::ifstream in(resolvePath(path));
        if (!in) {
            err = shown + ": cannot read the file";
            return false;
        }
        std::string raw;
        int lineNo = 0;
        while (std::getline(in, raw)) {
            const std::string line = stripLine(raw, lineNo == 0);
            ++lineNo;
            if (!line.empty() && !parseLine(line, shown, lineNo, isStart)) return false;
        }
        return true;
    }

    bool parseLine(const std::string& line, const std::string& file, int lineNo, bool isStart) {
        std::string cmd, rest;
        splitWord(line, cmd, rest);
        auto bad = [&](const std::string& why) { return fileError(file, lineNo, why, line); };
        UcOp op;
        op.file = file;
        op.line = lineNo;
        op.step = step;
        op.text = rest;
        if (isStart && (cmd == "usecase" || cmd == "covers" || cmd == "only")) return bad(cmd + " is not allowed in a start file");
        if (!isStart && uc.ops.empty() && cmd != "usecase") return bad("a usecase file starts with \"usecase <title>\"");
        if (cmd == "usecase") {
            if (!uc.ops.empty()) return bad("usecase must be the first instruction and stand once");
            if (rest.empty()) return bad("usecase needs a title");
            op.kind = UcKind::Usecase;
            uc.title = rest;
        } else if (cmd == "covers") {
            if (rest.empty()) return bad("covers needs a reference");
            op.kind = UcKind::Covers;
            uc.covers.push_back(rest);
        } else if (cmd == "only") {
            if (rest != "sil" && rest != "hil") return bad("only sil|hil");
            if (!uc.only.empty()) return bad("only may stand once");
            op.kind = UcKind::Only;
            uc.only = rest;
        } else if (cmd == "use") {
            if (isStart) return bad("use is not allowed in a start file");
            if (!isWord(rest)) return bad("use needs the name of a start file");
            const std::string startFile = dir + "/start/" + rest + ".txt";
            std::ifstream probe(resolvePath(startFile));
            if (!probe) return bad("start file not found");
            const bool ok = parseFile(startFile, startFile, true);
            return ok;
        } else if (cmd == "step") {
            if (rest.empty()) return bad("step needs a text");
            op.kind = UcKind::Step;
            op.step = ++step;
            uc.steps.push_back(rest);
        } else if (cmd == "press" || cmd == "hold") {
            std::string keysText, timeText;
            splitWord(rest, keysText, timeText);
            if (!parseKeys(keysText, op.keys)) return bad("keys must be L, M, R or a combination like L+R");
            op.kind = cmd == "press" ? UcKind::Press : UcKind::Hold;
            if (cmd == "press" && !timeText.empty()) return bad("press takes only the keys");
            if (cmd == "hold" && !parseTime(timeText, op.ms)) return bad("hold needs keys and a time");
        } else if (cmd == "cmd" || cmd == "cmd_err") {
            if (rest.empty()) return bad(cmd + " needs a console line");
            std::string word, args;
            splitWord(rest, word, args);
            if (word == "reboot" || word == "panic") return bad("use restart instead of " + word);
            op.kind = cmd == "cmd" ? UcKind::Cmd : UcKind::CmdErr;
        } else if (cmd == "wait") {
            op.kind = UcKind::Wait;
            if (!parseTime(rest, op.ms)) return bad("wait needs a time (2s, 300ms)");
        } else if (cmd == "expect") {
            std::string what, spec;
            splitWord(rest, what, spec);
            if (what == "log") {
                op.kind = UcKind::ExpectLog;
                op.ms = kExpectWithinMs;
                const int within = takeTime(spec, "within", op.ms);
                if (within < 0) return bad("bad time after within");
                if (takeWhere(spec, op) < 0) return bad("where <field> <=|>=|== <number>");
                uint32_t ignored = 0;
                if (takeTime(spec, "for", ignored) != 0) return bad("expect log takes where and within, not for");
                if (!compileRegex(spec, op)) return bad("expect needs a valid regular expression");
            } else if (what == "nolog") {
                op.kind = UcKind::ExpectNoLog;
                if (takeTime(spec, "for", op.ms) < 0) return bad("bad time after for");
                uint32_t ignored = 0;
                if (takeTime(spec, "within", ignored) != 0) return bad("expect nolog takes for, not within");
                if (takeWhere(spec, op) != 0) return bad("expect nolog takes no where");
                if (!compileRegex(spec, op)) return bad("expect needs a valid regular expression");
            } else if (what == "count") {
                op.kind = UcKind::ExpectCount;
                std::string number, pattern;
                splitWord(spec, number, pattern);
                char* end = nullptr;
                const unsigned long n = std::strtoul(number.c_str(), &end, 10);
                if (number.empty() || number[0] < '0' || number[0] > '9' || *end != '\0') return bad("expect count <n> <regex>");
                op.count = static_cast<uint32_t>(n);
                if (!compileRegex(pattern, op)) return bad("expect needs a valid regular expression");
            } else {
                return bad("expect log|nolog|count");
            }
        } else if (cmd == "allow") {
            std::string what, pattern;
            splitWord(rest, what, pattern);
            op.kind = UcKind::AllowLog;
            if (what != "log" || !compileRegex(pattern, op)) return bad("allow log <regex>");
        } else if (cmd == "state") {
            if (!isWord(rest)) return bad("state needs a name (letters, digits, _ and -)");
            for (const UcOp& other : uc.ops) {
                if (other.kind == UcKind::State && other.text == rest) return bad("state name used twice");
            }
            op.kind = UcKind::State;
        } else if (cmd == "restart") {
            op.kind = UcKind::Restart;
            if (!rest.empty()) {
                std::string word, timeText;
                splitWord(rest, word, timeText);
                if (word != "after" || !parseTime(timeText, op.ms)) return bad("restart [after <time>]");
                op.after = true;
            }
        } else if (cmd == "shot") {
            if (rest.empty()) return bad("shot needs a file name");
            op.kind = UcKind::Shot;
        } else {
            return bad("unknown command");
        }
        uc.ops.push_back(op);
        return true;
    }
};

}  // namespace

bool parseUsecase(const std::string& path, Usecase& out, std::string& err) {
    Parser p{out, err, directoryOf(path)};
    if (!p.parseFile(path, path, false)) return false;
    if (out.ops.empty()) {
        err = path + ":1: a usecase file starts with \"usecase <title>\"";
        return false;
    }
    if (out.covers.empty()) {
        err = path + ":1: at least one covers is needed";
        return false;
    }
    return true;
}

std::string canonicalForm(const Usecase& uc) {
    std::string out;
    for (const UcOp& op : uc.ops) {
        const std::string ms = std::to_string(op.ms);
        switch (op.kind) {
            case UcKind::Usecase: out += "usecase\t" + op.text; break;
            case UcKind::Covers: out += "covers\t" + op.text; break;
            case UcKind::Only: out += "only\t" + op.text; break;
            case UcKind::Step: out += "step\t" + op.text; break;
            case UcKind::Press: out += "press\t" + keysText(op.keys); break;
            case UcKind::Hold: out += "hold\t" + keysText(op.keys) + "\t" + ms; break;
            case UcKind::Cmd: out += "cmd\t" + op.text; break;
            case UcKind::CmdErr: out += "cmd_err\t" + op.text; break;
            case UcKind::Wait: out += "wait\t" + ms; break;
            case UcKind::ExpectLog:
                out += "expect_log\t" + op.text + "\t" + ms;
                if (!op.field.empty()) out += "\t" + op.field + "\t" + op.whereOp + "\t" + op.number;
                break;
            case UcKind::ExpectNoLog: out += "expect_nolog\t" + op.text + "\t" + ms; break;
            case UcKind::ExpectCount: out += "expect_count\t" + std::to_string(op.count) + "\t" + op.text; break;
            case UcKind::AllowLog: out += "allow_log\t" + op.text; break;
            case UcKind::State: out += "state\t" + op.text; break;
            case UcKind::Restart: out += op.after ? "restart\t" + ms : std::string("restart"); break;
            case UcKind::Shot: out += "shot\t" + op.text; break;
        }
        out += '\n';
    }
    return out;
}

}  // namespace pcsim
