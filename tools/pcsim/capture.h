// Stdout capture of the simulator (usecase mode): the logger tells the level of a line only by its color code, which the line tap of
// pchost does not see. So stdout runs through a pipe: after every finished line the piece written is read back, the level is taken from
// the color code and the text is passed on to the real stdout (without color codes if that is no color console).
#pragma once

#include <cstdint>

namespace pcsim {

enum class LogLevel : uint8_t { Info = 0, Warn = 1, Error = 2 };

// Redirects stdout into the pipe; call after pchost::initOutput() and before the application boots. False if that fails.
bool startCapture();
// To be called from the line tap (one call per finished line): passes the captured bytes on and returns the level of the line.
LogLevel takeCapturedLine();
// Passes what is left on and puts the real stdout back (before the program starts a child process or ends).
void stopCapture();

}  // namespace pcsim
