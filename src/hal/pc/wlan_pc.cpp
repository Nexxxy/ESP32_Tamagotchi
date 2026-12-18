// PC simulator version of the WLAN module: there is no network; available() is false, so src/timekeeping never asks for a connection.
#include "src/hal/wlan.h"

namespace wlan {

bool Link::available() { return false; }
bool Link::acquire(bool) { return false; }
void Link::release() {}
bool Link::connected() { return false; }

Link& link() {
    static Link instance;
    return instance;
}

}  // namespace wlan
