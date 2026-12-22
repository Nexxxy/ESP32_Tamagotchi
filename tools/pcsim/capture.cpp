#include "tools/pcsim/capture.h"

#include <windows.h>

#include <cstdio>
#include <string>

#include <fcntl.h>
#include <io.h>

#include "src/platform/pchost.h"

namespace pcsim {

namespace {

constexpr unsigned kPipeBytes = 1u << 16;  // far more than one log line: a write never blocks

int g_realStdout = -1;  // duplicate of the original stdout while capturing
int g_readEnd = -1;
bool g_keepColors = false;

// Reads all that is in the pipe.
std::string drain() {
    std::string data;
    const HANDLE pipe = reinterpret_cast<HANDLE>(_get_osfhandle(g_readEnd));
    DWORD available = 0;
    while (PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr) != 0 && available > 0) {
        char buf[1024];
        const int n = _read(g_readEnd, buf, available < sizeof(buf) ? available : static_cast<DWORD>(sizeof(buf)));
        if (n <= 0) break;
        data.append(buf, static_cast<size_t>(n));
    }
    return data;
}

// Writes the data to the real stdout, without the color codes if that stream does not show them.
void forward(const std::string& data) {
    std::string out;
    if (g_keepColors) {
        out = data;
    } else {
        bool escape = false;
        for (char c : data) {
            if (escape) {
                escape = c != 'm';
            } else if (c == '\033') {
                escape = true;
            } else {
                out.push_back(c);
            }
        }
    }
    if (!out.empty()) _write(g_realStdout, out.data(), static_cast<unsigned>(out.size()));
}

}  // namespace

bool startCapture() {
    std::fflush(stdout);
    int fds[2];
    if (_pipe(fds, kPipeBytes, _O_BINARY | _O_NOINHERIT) != 0) return false;
    g_realStdout = _dup(1);
    if (g_realStdout < 0 || _dup2(fds[1], 1) != 0) return false;
    _close(fds[1]);
    _setmode(1, _O_BINARY);
    g_readEnd = fds[0];
    g_keepColors = pchost::colorOutput();
    pchost::forceColorOutput();
    return true;
}

LogLevel takeCapturedLine() {
    if (g_readEnd < 0) return LogLevel::Info;
    const std::string data = drain();
    forward(data);
    // "\033[0;3<color>m": red = error, blue = warning (Logger::setColorPerType()).
    const size_t at = data.find("\033[0;3");
    if (at == std::string::npos || at + 5 >= data.size()) return LogLevel::Info;
    return data[at + 5] == '1' ? LogLevel::Error : data[at + 5] == '4' ? LogLevel::Warn : LogLevel::Info;
}

void stopCapture() {
    if (g_readEnd < 0) return;
    std::fflush(stdout);
    forward(drain());
    _dup2(g_realStdout, 1);
    _close(g_realStdout);
    _close(g_readEnd);
    g_readEnd = -1;
    g_realStdout = -1;
    SetStdHandle(STD_OUTPUT_HANDLE, reinterpret_cast<HANDLE>(_get_osfhandle(1)));
}

}  // namespace pcsim
