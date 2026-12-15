// Tests of the command line input (src/core/cmdline): line reader (line ends, CR LF, backspace, blanks, overflow) and the
// word splitter.

#include <string>
#include <vector>

#include "src/core/cmdline/cmdline.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

// Feeds a text; returns the completed lines.
std::vector<std::string> feedAll(cmdline::LineReader& r, const std::string& text) {
    std::vector<std::string> lines;
    for (char c : text) {
        if (r.feed(c)) lines.push_back(r.line());
    }
    return lines;
}

}  // namespace

void cmdlineCases() {
    runCase("cmdline: lines end at CR, LF or CR LF; empty lines give nothing", [] {
        cmdline::LineReader r;
        std::vector<std::string> l = feedAll(r, "time\n");
        check(l.size() == 1 && l[0] == "time", "LF");
        l = feedAll(r, "time ntp\r");
        check(l.size() == 1 && l[0] == "time ntp", "CR");
        l = feedAll(r, "reboot\r\n");
        check(l.size() == 1 && l[0] == "reboot", "CR LF is one line");
        l = feedAll(r, "\n\r\n\r\r");
        check(l.empty(), "empty lines");
        l = feedAll(r, "a\nb\nc\n");
        check(l.size() == 3 && l[0] == "a" && l[1] == "b" && l[2] == "c", "several lines");
    });

    runCase("cmdline: a line is only complete at its end (non blocking, char by char)", [] {
        cmdline::LineReader r;
        check(!r.feed('t') && !r.feed('i') && !r.feed('m') && !r.feed('e'), "no line yet");
        check(r.feed('\n') && std::string(r.line()) == "time", "line");
        check(!r.feed('x'), "next line starts fresh");
        check(r.feed('\n') && std::string(r.line()) == "x", "only the new text");
    });

    runCase("cmdline: backspace, control characters and blanks", [] {
        cmdline::LineReader r;
        std::vector<std::string> l = feedAll(r, "tix\bme\n");
        check(l.size() == 1 && l[0] == "time", "backspace");
        l = feedAll(r, "ab\x7f\x7f\x7f\x7f" "cd\n");
        check(l.size() == 1 && l[0] == "cd", "DEL, more deletes than characters");
        l = feedAll(r, "  time   ntp  \n");
        check(l.size() == 1 && l[0] == "time   ntp", "leading and trailing blanks removed, inner kept");
        l = feedAll(r, "ti\x01\x1b" "me\t\n");
        check(l.size() == 1 && l[0] == "time", "control characters ignored");
        l = feedAll(r, "abc\b\b\b\n");
        check(l.empty(), "line deleted completely: no event");
    });

    runCase("cmdline: overlong lines are cut and flagged", [] {
        cmdline::LineReader r;
        std::string longLine(cmdline::kMaxLine + 50, 'x');
        std::vector<std::string> l = feedAll(r, longLine + "\n");
        check(l.size() == 1 && l[0].size() == cmdline::kMaxLine - 1 && r.truncated(), "cut at kMaxLine - 1");
        l = feedAll(r, "ok\n");
        check(l.size() == 1 && l[0] == "ok" && !r.truncated(), "next line is fine");
        std::string exact(cmdline::kMaxLine - 1, 'y');
        l = feedAll(r, exact + "\n");
        check(l.size() == 1 && l[0].size() == cmdline::kMaxLine - 1 && !r.truncated(), "exactly kMaxLine - 1 is not truncated");
    });

    runCase("cmdline: prompt mode: empty lines are events, CR LF / LF CR / CR / LF are one line end", [] {
        using Mode = cmdline::LineReader::Mode;
        auto run = [](const std::string& text) {
            cmdline::LineReader r(Mode::kPrompt);
            return feedAll(r, text);
        };
        std::vector<std::string> l = run("abc\r\n");
        check(l.size() == 1 && l[0] == "abc", "CR LF");
        l = run("abc\n");
        check(l.size() == 1 && l[0] == "abc", "LF");
        l = run("abc\r");
        check(l.size() == 1 && l[0] == "abc", "CR");
        l = run("abc\n\r");
        check(l.size() == 1 && l[0] == "abc", "LF CR");
        l = run("abc\r\n\r\ndef\r\n");
        check(l.size() == 3 && l[0] == "abc" && l[1].empty() && l[2] == "def", "CR LF, an intended empty line, CR LF");
        l = run("\r\n");
        check(l.size() == 1 && l[0].empty(), "empty line is an event");
        l = run("\r\r");
        check(l.size() == 2 && l[0].empty() && l[1].empty(), "two CR are two empty lines");
        l = run("a\n\nb\n");
        check(l.size() == 3 && l[1].empty(), "two LF are two lines");
        l = run("  pw with blanks  \r\n");
        check(l.size() == 1 && l[0] == "  pw with blanks  ", "blanks are kept");
        l = run("ab\bc\r\n");
        check(l.size() == 1 && l[0] == "ac", "backspace");

        // the answers of a dialog on ONE reader: the LF of the first CR LF is not an empty second answer
        cmdline::LineReader r(Mode::kPrompt);
        l = feedAll(r, "NexNet\r\n");
        check(l.size() == 1 && l[0] == "NexNet", "first answer");
        l = feedAll(r, "secret\r\n");
        check(l.size() == 1 && l[0] == "secret", "second answer follows directly");
        l = feedAll(r, "\r\n");
        check(l.size() == 1 && l[0].empty(), "intended empty answer");
    });

    runCase("cmdline: CR LF split across polls is still one line end", [] {
        for (auto mode : {cmdline::LineReader::Mode::kCommand, cmdline::LineReader::Mode::kPrompt}) {
            cmdline::LineReader r(mode);
            std::vector<std::string> l = feedAll(r, "NexNet\r");   // first poll ends after the CR
            check(l.size() == 1 && l[0] == "NexNet", "line after the CR");
            l = feedAll(r, "\n");                                  // second poll: the LF
            check(l.empty(), "the LF is not a line");
            l = feedAll(r, "pass\r");
            check(l.size() == 1 && l[0] == "pass", "next line");
            l = feedAll(r, "\nnext\r\n");
            check(l.size() == 1 && l[0] == "next", "LF of the previous line end, then a new line");
        }
    });

    runCase("cmdline: splitWords", [] {
        char a[] = "time ntp";
        const char* w[cmdline::kMaxWords];
        int n = cmdline::splitWords(a, w, cmdline::kMaxWords);
        check(n == 2 && std::string(w[0]) == "time" && std::string(w[1]) == "ntp", "two words");
        char b[] = "reboot";
        n = cmdline::splitWords(b, w, cmdline::kMaxWords);
        check(n == 1 && std::string(w[0]) == "reboot", "one word");
        char c[] = "a   b    c";
        n = cmdline::splitWords(c, w, cmdline::kMaxWords);
        check(n == 3 && std::string(w[0]) == "a" && std::string(w[1]) == "b" && std::string(w[2]) == "c", "several blanks");
        char d[] = "a b c d e";
        n = cmdline::splitWords(d, w, 3);
        check(n == 3 && std::string(w[2]) == "c", "limited to maxWords; the last word is terminated");
        char e[] = "";
        check(cmdline::splitWords(e, w, cmdline::kMaxWords) == 0, "empty");
        char f[] = "   ";
        check(cmdline::splitWords(f, w, cmdline::kMaxWords) == 0, "blanks only");
    });

    runCase("cmdline: equals", [] {
        check(cmdline::equals("time", "time") && cmdline::equals("", ""), "equal");
        check(!cmdline::equals("time", "tim") && !cmdline::equals("tim", "time") && !cmdline::equals("time", "Time"), "different");
    });
}

}  // namespace fwtest
