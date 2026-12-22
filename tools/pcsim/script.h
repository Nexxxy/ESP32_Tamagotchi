// Script format of the simulator (--script FILE): a usecase drives the keys, the console and the screenshots in simulated time and checks
// the log. Parser: usecase_parse.cpp, runner: usecase_run.cpp (tools/pcsim/usecase.h); this header describes the format and holds the text
// helpers of both. The runner of the board (tools/ps/usecase-format.ps1) reads the same files.
//
// ---- format ----
// One instruction per line, a tab counts as a blank (also inside a pattern). A comment is a line whose first non-blank character is "#",
// or the rest of a line from " # " on (so "#evt" in a pattern is no comment). Start files: <folder of the usecase file>/start/<name>.txt (no usecase, covers, only or use in them).
//
//   usecase <text>              first instruction (a file without it does not parse); title of the report
//   covers <reference>          concept section; at least one
//   only sil|hil                runs only there ("only hil": tamasim reports "skipped", exit code 5)
//   use <name>                  inserts start/<name>.txt
//   step <text>                 named step of the report
//   press <keys>, hold <keys> <time>   input, then a pause of 300 ms (press) or 500 ms (hold); <keys> = L, M, R or a combination "L+R".
//                               "press" holds the keys down for 150 ms, "hold" for <time> (the reset needs 5 s of debounced hold: "5.2s")
//   cmd <line>, cmd_err <line>  console input; waits for the answer (3 s): "> ok" wanted, resp. "> err"; "reboot" and "panic" are refused
//   wait <time>
//   expect log <regex> [where <field> <=|>=|== <number>] [within <time>]   a line since the last input (default: within 2 s)
//   expect nolog <regex> [for <time>]   no line since the last input, also not in that time
//   expect count <n> <regex>    exactly n lines in the whole usecase, restarts included; checked at its end
//   allow log <regex>           this warning or error is expected (anywhere in the usecase)
//   state <name>                keeps the exact answer of "get" ("fmt exakt", "get", "fmt dez"); not an input
//   restart [after <time>]      power cut and a new start of the program with the same save data, <time> later
//   shot <file>                 screenshot of the display (.bmp or .ppm; a relative name goes to the --out folder)
//
// <time> is a number with "s" or "ms" ("2s", "0.5s", "300ms"; a bare number means seconds).
// The last input is press, hold, cmd, cmd_err or restart; before the first one everything since the start counts. A suffix "within",
// "for" or "where" is taken only if it has the right form, else it is part of the regex ("within"/"for" followed by one word that
// starts with a digit must be a time; " where x <op> y" must be a valid condition). Patterns see the text of the message only (no time
// stamp, no level). Checked without an instruction: "boot: ready" and "game: load none" at the start, "boot: ready" after a restart, no
// warning and no error (except the simulator's own "sim: PC simulator - ..."). At the start and after a restart "alive on" is sent
// (its answer may be "> err"). The answers to "alive on" and to the commands of "state" are invisible to every expect.
// The usecase ends after its last instruction: exit code 0 if every expect held, 1 otherwise.
//
// ---- canonical form (tamasim --check --script FILE) ----
// One line per instruction, fields separated by one tab, "\n" line ends, start files inserted ("use" does not show), all times in ms,
// keys in the order L, M, R joined with "+". Comments and blank lines do not show. A file that does not parse ends with exit code 2 and
// "file:line: reason: text" on stderr.
//
//   usecase <title>           covers <reference>        only <sil|hil>            step <text>
//   press <keys>              hold <keys> <ms>          cmd <line>                cmd_err <line>
//   wait <ms>                 expect_log <regex> <within ms> [<field> <op> <number>]
//   expect_nolog <regex> <for ms, 0 = none>             expect_count <n> <regex>  allow_log <regex>
//   state <name>              restart [<after ms>]      shot <file>
#pragma once

#include <cstdint>
#include <string>

namespace pcsim {

constexpr uint32_t kExpectWithinMs = 2000;  // "expect log" without "within"

std::string trim(const std::string& s);
// "2s", "0.5s", "300ms", "2" -> milliseconds.
bool parseTime(const std::string& text, uint32_t& ms);
// "L", "m+r", "L+M+R" -> bit mask (bit 0 = L, 1 = M, 2 = R).
bool parseKeys(const std::string& text, uint8_t& mask);
// Bit mask -> "L+M+R".
std::string keysText(uint8_t mask);
// First word of s (up to a blank) and the trimmed rest.
void splitWord(const std::string& s, std::string& word, std::string& rest);
// Where an input file is (see pchost::resolveInputPath()).
std::string resolvePath(const std::string& path);

}  // namespace pcsim
