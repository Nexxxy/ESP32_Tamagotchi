// Ring menu cursor (namespace ui): N entries in a ring, L/R step through them, at the end the
// cursor continues on the other side. Reusable for every menu (egg selection, later the action
// menu). Holds only the position; what the entries mean is up to the user of the class.
// Platform neutral, header only, no heap.
#pragma once

#include <cstdint>

namespace ui {

class RingMenu {
public:
    // count: number of entries (at least 1; 0 is treated as 1). The cursor starts at entry 0.
    constexpr explicit RingMenu(uint8_t count = 1) : count_(count == 0 ? 1 : count) {}

    uint8_t count() const { return count_; }
    uint8_t cursor() const { return cursor_; }

    // Next entry (R); after the last one comes the first.
    void next() { cursor_ = (cursor_ + 1 >= count_) ? 0 : cursor_ + 1; }
    // Previous entry (L); before the first one comes the last.
    void prev() { cursor_ = (cursor_ == 0) ? count_ - 1 : cursor_ - 1; }

    // Sets the cursor; an index outside 0..count-1 is ignored.
    void setCursor(uint8_t index) {
        if (index < count_) cursor_ = index;
    }

private:
    uint8_t count_;
    uint8_t cursor_ = 0;
};

}  // namespace ui
