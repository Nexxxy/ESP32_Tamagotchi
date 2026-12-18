// Screenshots of the simulated display: the raw 280x240 frame buffer (no scaling, no corner mask), as PPM (P6) or BMP (24 bit), chosen by
// the extension of the file name (".bmp", anything else PPM).
#pragma once

#include <string>

namespace pcsim {

// Writes the current picture of the simulated display. Creates the folder of the file if needed. Returns false (and says why on stderr)
// on failure.
bool saveScreenshot(const std::string& path);

}  // namespace pcsim
