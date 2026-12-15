// Command line input (namespace cmdline): a non-blocking line reader fed character by character, and a word splitter.
// Platform neutral (no Arduino/IDF, no heap, no exceptions); the characters come from the caller (app: Serial,
// polled from a scheduler timer). Meant to grow into the debug console.
//
//   cmdline::LineReader reader;
//   while (serialHasData) {
//       if (reader.feed(serialRead())) { handle(reader.line()); }   // line() is valid until the next feed()
//   }
//
// Rules: CR or LF ends a line. A CR directly followed by an LF (or an LF directly followed by a CR) is ONE line end, also
// when the two characters arrive in different feed() calls or polls; the reader remembers the last terminator for that.
// Backspace (0x08, 0x7F) deletes the last character, other control characters are ignored. A line longer than
// kMaxLine - 1 characters is cut (the rest is dropped) and flagged by truncated().
//   Mode::kCommand: an empty line gives no event; leading and trailing blanks are removed.
//   Mode::kPrompt:  an empty line IS an event (line() is ""); blanks are kept (passwords). Use one reader for a whole dialog
//                   so that the rest of the previous line end is not taken for an empty answer.
#pragma once

#include <cstddef>

namespace cmdline {

constexpr size_t kMaxLine = 96;   // including the terminating zero
constexpr int kMaxWords = 6;

class LineReader {
public:
    enum class Mode { kCommand, kPrompt };

    explicit LineReader(Mode mode = Mode::kCommand) : mode_(mode) {}

    // Returns true if c completed a line (non-empty in kCommand mode).
    bool feed(char c);

    // The completed line (zero terminated, trimmed); only valid after feed() returned true, until the next feed().
    const char* line() const { return buf_; }
    // True if the completed line was cut at kMaxLine - 1 characters.
    bool truncated() const { return truncated_; }
    // Zeroes the line buffer (after secrets such as a password) and drops any partial line.
    void wipe();

private:
    void startNew();

    Mode mode_;
    char lastTerm_ = '\0';     // the line end character just consumed ('\r' or '\n'), cleared by any other character
    char buf_[kMaxLine] = {0};
    size_t len_ = 0;
    bool truncated_ = false;
    bool complete_ = false;    // buf_ holds a finished line; the next feed() starts a new one
};

// Splits a line in place at blanks into words (the blanks become zeros). argv receives pointers into `line`; at most
// maxWords words are taken (the rest of the line is ignored). Returns the number of words.
int splitWords(char* line, const char** argv, int maxWords);

// True if the two strings are equal (ASCII, case sensitive; both must be non-null).
bool equals(const char* a, const char* b);

}  // namespace cmdline
