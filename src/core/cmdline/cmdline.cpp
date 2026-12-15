#include "src/core/cmdline/cmdline.h"

namespace cmdline {

void LineReader::startNew() {
    len_ = 0;
    buf_[0] = '\0';
    truncated_ = false;
    complete_ = false;
}

void LineReader::wipe() {
    for (size_t i = 0; i < kMaxLine; ++i) buf_[i] = '\0';
    startNew();
}

bool LineReader::feed(char c) {
    if (complete_) startNew();

    if (c == '\r' || c == '\n') {
        if (lastTerm_ != '\0' && lastTerm_ != c) {
            lastTerm_ = '\0';   // second half of CR LF / LF CR: the same line end
            return false;
        }
        lastTerm_ = c;
        if (mode_ == Mode::kCommand) {
            while (len_ > 0 && buf_[len_ - 1] == ' ') --len_;   // trim trailing blanks
            buf_[len_] = '\0';
            if (len_ == 0) {
                truncated_ = false;
                return false;   // empty line
            }
        }
        complete_ = true;
        return true;
    }
    lastTerm_ = '\0';
    if (c == '\b' || c == 0x7F) {
        if (len_ > 0) --len_;
        buf_[len_] = '\0';
        return false;
    }
    if (static_cast<unsigned char>(c) < 0x20) return false;   // other control characters
    if (c == ' ' && len_ == 0 && mode_ == Mode::kCommand) return false;   // leading blanks
    if (len_ + 1 >= kMaxLine) {
        truncated_ = true;
        return false;
    }
    buf_[len_++] = c;
    buf_[len_] = '\0';
    return false;
}

int splitWords(char* line, const char** argv, int maxWords) {
    int n = 0;
    char* p = line;
    while (*p != '\0' && n < maxWords) {
        while (*p == ' ') *p++ = '\0';
        if (*p == '\0') break;
        argv[n++] = p;
        while (*p != '\0' && *p != ' ') ++p;
    }
    // terminate the last word if more words follow (they are dropped)
    if (n == maxWords) {
        while (*p != '\0' && *p != ' ') ++p;
        if (*p != '\0') *p = '\0';
    }
    return n;
}

bool equals(const char* a, const char* b) {
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

}  // namespace cmdline
