/*
 * LUXEL - public facade: one procedural creature.
 *
 *   luxel::Creature c;
 *   c.generate(luxel::SpeciesId::Dog, 1234);   // or c.setDNA(dna)
 *   c.setFacing(luxel::Facing::Left);
 *   c.setAnimation(luxel::AnimationId::Idle);   // default; None = static rest pose
 *   luxel::PetCanvas canvas;
 *   for (;;) {
 *     c.update(dtMs);                           // animation clock (fixed 16 ms steps)
 *     c.render(canvas);                         // 25x20 indexed + palette
 *   }
 *
 * Pipeline: PetDNA -> Species -> anatomy (parts on bones, rebuilt only on a DNA change)
 * -> animation (channels -> pose mixer -> skeleton pose, Animation.h) -> skeleton
 * (pose evaluated) -> rasterization (primitives, tones, pattern in the bone's rest
 * coordinates) -> inner contours -> outer outline -> buffer. No heap, no floating-point
 * numbers; the same DNA and the same time sequence yield the same buffer on ESP32 and PC.
 * Without update() (time 0) the pose is the rest pose.
 *
 * Eye contrast: on every DNA change the creature renders the rest pose once (facing
 * right, default anchor, lid open) and measures the brightness of the coat around the eye.
 * If the ground is dark, the eye gets a lightened iris and the stamp variants for dark
 * coats; a closed lid then shows a light instead of a dark lid line. The decision depends
 * only on the DNA (not on position, facing, or animation time).
 *
 * Clothing: equip() changes only the accessory geometry and the palette entries 16..31;
 * anatomy and animation continue unchanged (Outfit.h).
 *
 * Memory: everything lives in the object (sizeof(Creature) ~3 KB, includes a 500-byte
 * work buffer for the contour groups and the animation state). On the ESP32 allocate it
 * statically, not on the stack of the loop task.
 */
#ifndef LUXEL_CREATURE_H
#define LUXEL_CREATURE_H

#include <stdint.h>

#include "LUXEL/Anatomy.h"
#include "LUXEL/Animation.h"
#include "LUXEL/FixedMath.h"
#include "LUXEL/Materials.h"
#include "LUXEL/Outfit.h"
#include "LUXEL/PetCanvas.h"
#include "LUXEL/PetDNA.h"
#include "LUXEL/States.h"
#include "LUXEL/Types.h"

namespace luxel {

// Pixel rectangle in the buffer (w/h = 0: empty).
struct PetRect {
    int16_t x, y, w, h;
};

class Creature {
public:
    static constexpr uint32_t kNeverMs = 0xFFFFFFFFu;  // nextChangeMs: does not change
    static constexpr uint32_t kAnimFrameMs = 66;       // frame interval of the fluid animation

    // Default anchor (ground below the creature) in the 25x20 buffer: x = 12.5 px, y = 18 px.
    static constexpr fx kDefaultAnchorX = 12 * kFxOne + kFxHalf;
    static constexpr fx kDefaultAnchorY = 18 * kFxOne;

    Creature();

    // New genome of the species from seed, plus the matching anatomy.
    void generate(SpeciesId species, uint32_t seed);

    // Takes over (and validates) the DNA and rebuilds the anatomy.
    void setDNA(const PetDNA& dna);
    const PetDNA& getDNA() const { return dna_; }

    // Life stage (proportions and size; rebuilds the anatomy). Default: Adult.
    void setStage(LifeStage stage);
    LifeStage stage() const { return stage_; }

    // State (States.h); starts at phase 0. setAnimation() and setMovementSpeed()
    // return to Normal.
    void setState(PetState state);
    PetState state() const { return state_; }
    int statePhase() const;
    bool stateFinished() const;  // one-shot states: has run through
    void setFood(Food f) { food_ = f < Food::Count ? f : Food::Fish; }

    // Milliseconds until the next visible change (kNeverMs: none). For a fluid
    // animation the frame interval kAnimFrameMs.
    uint32_t nextChangeMs() const;

    // Dresses the creature (replaces the previous outfit, invalid fields are
    // discarded); is kept across a DNA change.
    void equip(const Outfit& outfit);
    const Outfit& outfit() const { return outfit_; }

    // Anchor point in the buffer (Q8.8), clamped to +-1000 px. Facing left is, pixel for pixel, the
    // mirror image of facing right at the mirrored anchor (25 px - x); at the
    // default position it is therefore exactly mirror-symmetric.
    void setPosition(fx x, fx y);
    fx positionX() const { return posX_; }
    fx positionY() const { return posY_; }

    void setFacing(Facing f) { facing_ = f; }
    Facing facing() const { return facing_; }

    // Select an animation, transition of the idle channels over fadeMs: None = rest pose, Idle =
    // standing (from motion: stop, plant the paws, then fade out), Walk/Run/Hop =
    // fixed gait (speed is kept, otherwise the species' cruising speed; if the species lacks the
    // gait, its fast gait).
    void setAnimation(AnimationId id, uint32_t fadeMs = 300);
    // Current state: None, Idle, or the predominant gait.
    AnimationId animation() const { return animator_.animation(); }

    // Speed in Q8.8 px/s of the native buffer (0 = stop). The gait follows automatically
    // (idle/walk/fast with hysteresis, thresholds relative to leg length), acceleration
    // and transitions are smooth; limited to this creature's top speed.
    void setMovementSpeed(fx pxPerSec) {
        if (state_ != PetState::Normal) setState(PetState::Normal);
        animator_.setMovementSpeed(pxPerSec);
    }
    fx movementSpeed() const { return animator_.movementSpeed(); }

    // Treadmill: the animal stays at its position; the ground distance in world x (Q8.8 px,
    // rising when facing right, falling when facing left; wraps around) scrolls the background.
    // World coordinate of a pixel: x + groundOffset (ground pattern at x + groundOffset/256).
    int32_t groundOffset() const { return groundOffset_; }

    // Advances the animation clock by dtMs and sets the skeleton pose (rest pose +
    // mixed channels). Returns the number of 16 ms steps executed.
    int update(uint32_t dtMs);

    // Placeholder for behavior (only slightly affects wagging and breathing rate).
    void setEmotion(Emotion e) { animator_.setEmotion(e); }
    void setEmotionIntensity(uint8_t v) { animator_.setEmotionIntensity(v); }

    // Renders the creature in the current pose into canvas (clears pixels and
    // palette first).
    void render(PetCanvas& canvas);

    // Pixel envelope of the creature including its outline in the buffer over all idle and locomotion poses
    // (constant per DNA, position and facing; clamped).
    PetRect getBounds() const;

    // Anatomy and skeleton (update() writes the pose; the rest pose stays unchanged).
    const Anatomy& anatomy() const { return anatomy_; }
    Anatomy& anatomy() { return anatomy_; }

    // Animation state (channel weights, clock, diagnostics).
    const Animator& animator() const { return animator_; }
    Animator& animator() { return animator_; }

    // Writes the pose from the current animation state (after changes to the animator).
    void applyAnimation();

    // true if the eyes of this DNA lie on a dark ground (lightened iris and
    // stamp variants for dark coats, Stamps.h); measured once per DNA.
    bool darkEyes() const { return eyeDark_; }

private:
    // Pose and drawing switches of the state in the current phase (States.cpp).
    struct StatePose {
        fx headDx = 0, headDy = 0, lift = 0;  // lift: raise everything except the shadow
        int tailAngle = 0, earAngle = 0;
        EyeLid lid = EyeLid::Open;
        bool lidSet = false, lie = false, yawn = false;
    };
    StatePose statePose() const;
    void applyStatePose();
    void refreshPalette();
    PetRect eggBounds() const;
    void renderEgg(PetCanvas& canvas);
    void drawBehind(PetCanvas& canvas, fx ox, fx oy, bool mirror);
    void drawEffects(PetCanvas& canvas, const BoneWorld* world, fx ox, fx oy, bool mirror);
    void outlinePass(PetCanvas& canvas);
    void measureBox();
    void lightingPass(PetCanvas& canvas);

    void rebuild();
    // probe: measurement image for the eye contrast (lid open, without clothing).
    void renderImpl(PetCanvas& canvas, bool probe);
    void setPalette(const uint16_t* src);
    void drawGlasses(PetCanvas& canvas, const BoneWorld* world, fx ox, fx oy, bool mirror, uint8_t paint);
    bool measureDarkEyeGround(PetCanvas& probe);

    PetDNA dna_;
    Anatomy anatomy_;
    Outfit outfit_{};
    OutfitParts outfitParts_;
    PatternContext pattern_;
    Animator animator_;
    fx posX_;
    fx posY_;
    int32_t groundOffset_;  // treadmill (world x, Q8.8)
    Facing facing_;
    bool eyeDark_;  // eyes on a dark ground (measured in rebuild)
    LifeStage stage_ = LifeStage::Adult;
    PetState state_ = PetState::Normal;
    Food food_ = Food::Fish;
    uint32_t stateMs_ = 0;
    uint8_t darkCoat_;                           // bit 0: primary coat dark, bit 1: secondary coat dark
    uint16_t palette_[PetCanvas::kPaletteSize];  // cache: palette only on a DNA change
    uint8_t group_[PetCanvas::kPixels];          // work buffer: contour group per pixel
    int16_t box_[4] = {0, 0, -1, -1};            // work: x0, y0, x1, y1 of the pixels that hold something (plus 1 px), x1 < x0: none
};

// FNV-1a hash over pixels and palette (determinism/regression tests).
uint32_t canvasHash(const PetCanvas& canvas);

}  // namespace luxel

#endif /* LUXEL_CREATURE_H */
