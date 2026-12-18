// Script runner of the simulator (--script FILE): drives the keys, the console and the screenshots in simulated time and checks the
// log. One command per line, "#" starts a comment:
//
//   wait <time>                 let the simulated time pass (the application runs meanwhile)
//   press <keys>                tap the buttons: down for 150 ms, then up; <keys> = L, M, R or a combination "L+R"
//   hold <keys> <time>          keys down for <time>, then up (the reset of the pet needs 5 s of debounced hold: use "5.2s")
//   cmd <line>                  a line on the console, as if typed on the serial port (">R", ">L+R 5s", "time", "help" ...)
//   shot <file>                 screenshot of the display (.bmp or .ppm; a relative name goes to the --out folder)
//   expect log <regex> [within <time>]   the log must contain a matching line (searched in everything logged so far; with "within" it
//                               may still come in that time); otherwise the script fails
//   expect nolog <regex>        no logged line may match
//
// <time> is a number with "s" or "ms" ("2s", "0.5s", "300ms"; a bare number means seconds). The script ends after its last command:
// exit code 0 if every expect held, 1 otherwise.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace pcsim {

// The log lines seen so far (for "expect"); called for every line.
void recordLogLine(const char* line);

class Script {
public:
    // Reads and parses the file; false with the reason in err.
    bool load(const std::string& path, std::string& err);
    void setShotDir(const std::string& dir) { shotDir_ = dir; }

    // Call after every pass of the application: runs the commands that are due. True when the script has ended.
    bool step();
    bool failed() const { return failed_; }

private:
    enum class Kind : uint8_t { KeyDown, KeyUp, Wait, Shot, ExpectLog, ExpectNoLog, Cmd };
    struct Op {
        Kind kind;
        int line = 0;           // line number in the file, for messages
        uint8_t keys = 0;       // KeyDown / KeyUp
        uint32_t ms = 0;        // Wait, ExpectLog (within)
        std::string text;       // Shot: file, Cmd: line, Expect*: regex
    };

    void fail(const Op& op, const char* what);
    std::string shotPath(const std::string& name) const;

    std::vector<Op> ops_;
    size_t pc_ = 0;
    bool waiting_ = false;      // inside a Wait or an "expect ... within"
    uint64_t until_ = 0;
    bool failed_ = false;
    std::string shotDir_;
};

}  // namespace pcsim
