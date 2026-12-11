// Transport zu einem Prozess ueber anonyme Pipes (Windows): stdin/stdout des Kindprozesses,
// stderr geht durch. Spaeter daneben: serielle Schnittstelle (F15) mit derselben Schnittstelle.

#include <string>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "tools/sim/proto.h"

namespace tama {
namespace sim {

namespace {

std::string lastError(const char* what) { return std::string(what) + " (Windows-Fehler " + std::to_string(GetLastError()) + ")"; }

// Argument fuer die Kommandozeile quoten (Regeln von CommandLineToArgvW).
std::string quoteArg(const std::string& a) {
    if (!a.empty() && a.find_first_of(" \t\"") == std::string::npos) return a;
    std::string q = "\"";
    size_t bs = 0;
    for (char c : a) {
        if (c == '\\') {
            bs++;
            continue;
        }
        if (c == '"') q.append(bs * 2 + 1, '\\');
        else q.append(bs, '\\');
        bs = 0;
        q += c;
    }
    q.append(bs * 2, '\\');
    return q + "\"";
}

class ProcessTransport : public Transport {
public:
    ProcessTransport(const std::string& exe, const std::vector<std::string>& args) {
        SECURITY_ATTRIBUTES sa{};
        sa.nLength = sizeof sa;
        sa.bInheritHandle = TRUE;
        HANDLE inRd = nullptr, outWr = nullptr;
        if (!CreatePipe(&inRd, &in_, &sa, 1 << 16) || !CreatePipe(&out_, &outWr, &sa, 1 << 16)) {
            throw ProtoError(lastError("CreatePipe"));
        }
        SetHandleInformation(in_, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(out_, HANDLE_FLAG_INHERIT, 0);
        std::string cmd = quoteArg(exe);
        for (const std::string& a : args) cmd += " " + quoteArg(a);
        STARTUPINFOA si{};
        si.cb = sizeof si;
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = inRd;
        si.hStdOutput = outWr;
        si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
        std::vector<char> line(cmd.begin(), cmd.end());
        line.push_back(0);
        const BOOL ok = CreateProcessA(exe.c_str(), line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi_);
        CloseHandle(inRd);
        CloseHandle(outWr);
        if (!ok) {
            CloseHandle(in_);
            CloseHandle(out_);
            throw ProtoError(lastError(("Start von " + exe).c_str()));
        }
        CloseHandle(pi_.hThread);
    }

    ~ProcessTransport() override {
        try {
            flush();
        } catch (const ProtoError&) {
            // Ziel schon beendet: nichts mehr zu senden
        }
        CloseHandle(in_);  // Dateiende fuer das Ziel: es beendet sich
        WaitForSingleObject(pi_.hProcess, 5000);
        CloseHandle(out_);
        CloseHandle(pi_.hProcess);
    }

    void write(const std::string& data) override { wbuf_ += data; }

    void flush() override {
        size_t off = 0;
        while (off < wbuf_.size()) {
            DWORD n = 0;
            if (!WriteFile(in_, wbuf_.data() + off, static_cast<DWORD>(wbuf_.size() - off), &n, nullptr)) {
                wbuf_.clear();
                throw ProtoError(lastError("Schreiben zum Ziel"));
            }
            off += n;
        }
        wbuf_.clear();
    }

    bool readLine(std::string& line) override {
        flush();
        for (;;) {
            const size_t nl = rbuf_.find('\n', rpos_);
            if (nl != std::string::npos) {
                size_t end = nl;
                if (end > rpos_ && rbuf_[end - 1] == '\r') end--;
                line.assign(rbuf_, rpos_, end - rpos_);
                rpos_ = nl + 1;
                return true;
            }
            rbuf_.erase(0, rpos_);
            rpos_ = 0;
            char buf[1 << 16];
            DWORD n = 0;
            if (!ReadFile(out_, buf, sizeof buf, &n, nullptr) || n == 0) return false;
            rbuf_.append(buf, n);
        }
    }

private:
    HANDLE in_ = nullptr, out_ = nullptr;
    PROCESS_INFORMATION pi_{};
    std::string wbuf_, rbuf_;
    size_t rpos_ = 0;
};

}  // namespace

std::unique_ptr<Transport> startProcess(const std::string& exe, const std::vector<std::string>& args) {
    return std::unique_ptr<Transport>(new ProcessTransport(exe, args));
}

}  // namespace sim
}  // namespace tama
