// The window of the simulator (Win32 GDI): shows the simulated display scaled by an integer factor with the rounded corners of the panel
// cut out (dark when the display sleeps), turns the keys into button presses and serves the application's waiting
// (pchost::setPump).
//
//   keys   Left / Down / Right or A / S / D = buttons L / M / R
//          P = pause the simulated time, . (period) = step 50 ms while paused, F12 = screenshot
#pragma once

#include <string>

namespace pcsim {

struct WindowOptions {
    int scale = 3;
    std::string shotDir;  // where F12 writes its screenshots
};

// Creates the window and installs it as the pump of pchost. False (message on stderr) if that fails.
bool openWindow(const WindowOptions& options);

}  // namespace pcsim
