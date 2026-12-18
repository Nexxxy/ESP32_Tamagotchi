/*
 * LUXEL - tiny indexed bitmap components (eyes, nose, tongue, inner ear).
 *
 * At 25x20 pixels (detail 1) eyes are 1..3 pixels in size; an ellipse would never hit them cleanly.
 * The engine therefore stamps such details as small patterns (at most 3x3, one code
 * per pixel) at an anchor point of a bone. These are facial details, not
 * animal sprites: silhouette and body arise from primitives and DNA.
 *
 * Eyes on a dark ground: every eye stamp names a variant for dark coats
 * (StampDef::dark). It replaces pixels that would vanish in the coat there with the
 * (then lightened) iris or the glint, but keeps the pupil where the iris
 * frames it (slit eye: iris - pupil - iris). Whether a creature uses the variants is
 * measured by Creature once per DNA from the coat around the eye.
 */
#ifndef LUXEL_STAMPS_H
#define LUXEL_STAMPS_H

#include <stdint.h>

#include "LUXEL/PetCanvas.h"

namespace luxel {

enum class StampId : uint8_t {
    EyeRound = 0,  // 2x2 with glint
    EyeDot,        // 1x1 button eye
    EyeTall,       // 1x2 oval eye
    EyeHappy,      // 3x2 closed, smiling eye (^)
    Nose,          // 1x1 (also inner ear)
    NoseWide,      // 2x1 (long snout)
    Tongue,        // 1x2
    EyeSlit,       // 2x2 iris with vertical pupil (cat, fox)
    // Variants for dark coats (reached only via StampDef::dark).
    EyeRoundDark,  // 2x2: iris left, glint top, pupil bottom front
    EyeDotDark,    // 1x1: glint (a single iris pixel would read as a spot, not as an eye)
    EyeTallDark,   // 1x2: glint above light iris
    EyeHappyDark,  // 3x2: smile arc in light iris
    EyeSlitDark,   // 3x2: iris - pupil - iris (the pupil stays framed)
    Count
};

// Pixel codes of a stamp.
enum StampCode : uint8_t {
    kStampNone = 0,
    kStampDark = 1,   // pupil / eye line
    kStampIris = 2,   // eye color
    kStampGlint = 3,  // glint
    kStampNose = 4,
    kStampTongue = 5,
};

// Stamps are tables per detail (PetCanvas::kDetail): detail 1 is the classic 25x20 art, detail 2 is
// redrawn for the finer canvas, detail 3 is the detail-1 art enlarged. Sizes are in canvas pixels and
// are a multiple of the detail in height (the blink logic works on rows of `detail` pixels).
constexpr int kMaxStampPixels = 9 * PetCanvas::kDetail * PetCanvas::kDetail;

struct StampDef {
    uint8_t w, h;
    uint8_t ox, oy;                // pixel of the stamp that falls on the anchor point
    uint8_t code[kMaxStampPixels]; // row by row, w*h <= kMaxStampPixels
    StampId dark;                  // variant on a dark coat (eyes), otherwise the stamp itself
};

const StampDef& stampDef(StampId id);

}  // namespace luxel

#endif /* LUXEL_STAMPS_H */
