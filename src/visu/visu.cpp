#include "src/visu/visu.h"

#include <LUXEL/Actors.h>
#include <LUXEL/Particles.h>
#include <LUXEL/Scene.h>

#include "src/hal/panel.h"

// Layout of the room on the 280 x 240 screen (drawing order = covering order):
//
//   room background    (0, 0): the home room or, while the pet is on an errand, the kitchen, bathroom, sickroom, playroom or utility room
//                      (setRoom); door, lamp, window, sunlight and stars belong to the home room only, the heaps to the home room and the
//                      sickroom
//   door  80 x 136     right half of the wall, (188, 24), behind the pet; open while the pet walks through it, with a note while the pet is
//                      in day care (setDoorNote). The walk goes right and "back" to the door: the pet rises to the door's baseline, shrinks
//                      one step if it would not fit and disappears behind the right jamb; the way back is the same in reverse.
//   lamp  32 x 64      top center, (124, 0)
//   sickroom lamp      80 x 32, top center, (100, 0): the lit tube with its glow, only while the lamp is on (setLamp); the unlit tube is part
//                      of the room picture. Drawn after the night shade, so that it stays bright.
//   window 64 x 64     left, upper half, (24, 56); stars inside at night
//   (night: a dimming shade and the lamp glow lie over the room, the window is redrawn on top of the shade)
//   heaps of poo 40x40 bottom left, (8, 192) and (56, 192)
//   stink and flies    40 x 24 each, over the heaps that harm (setPoo): the clouds right above the heap, (x, 168), the flies over the clouds,
//                      (x, 148); below the window, left of the pet box
//   pet box            (96, 40) 176 x 160 = right of the window and the heaps, 2/3 of the screen height
//   green plus signs   16 and 19 px particles, rising in the pet box over the pet while the medicine works (setHealing), in every room
//
// The box does not overlap the window (x 24..87) or the heaps (x 8..95); only the lamp
// (y 0..63) reaches into its upper edge, but the pet fills the box from the bottom and only
// covers the part it really needs.
//
//   lock code dots     3 x 24 x 24 on a plate, centre of the room (showMenu(Menu::Lock))
//   info box           text on a box in the middle of the room (showInfoBox)
//
// Symbol of a refusal or of the cause of death (showSymbol), room only, drawn after the pet:
//   symbol 32 x 32     top right of the pet box, (236, 44); the pet fills the box from the bottom and does not reach it, lamp (x 124..155),
//                      window, heaps and debug text are outside. The placeholder label (unused so far) may lie under it. Beside a ghost,
//                      which floats higher, at (236, 28) on a dark plate (40 x 40): it lies over the door, brown on brown.
//
// Night: the room is shaded (see below), the menu screens, the status view and the egg selection are darkened and get a few stars.
//
// On top of both screens (drawn last):
//   placeholder label  scale 2, top of the pet box, right of the lamp (x 160..271, y 44); only in the room
//   debug text         scale 1 on black, bottom, right of the heaps, below the pet box (x 100, y 206)
//
// Egg selection screen (solid background, no room):
//   "<" and ">"        scale 4, left (22, 100) and right (234, 100)
//   egg                in a box (70, 36) 140 x 120, the largest integer scale that fits
//   name               scale 2, centered below the egg (y 168)
//
// Menus (action, food, day care question; same background as the egg selection; the question has a headline at y 10):
//   icon 144 x 144     LUXEL menu icon on a blue plate, centered, (68, 32), with the corner brackets of MenuSelect on top
//   "<" and ">"        as in the egg selection, vertically centered on the box (y 88)
//   name               scale 2, centered below the box (y 184)
//
// Status view (same background):
//   4 rows of 48 px    from y 8: stat icon 48 x 48 at x 28, bar 160 x 27 at x 84 (percent label inside)
//   thermometer 32x32  bottom right (212, 200), only while the pet is sick
//   green plus 24x24   left of the thermometer (184, 204), only while the medicine works
//   debug text         as everywhere (y 206); "STATUS" is short enough not to reach the plus
//
// Difficulty (LUXEL art, a motif per grade):
//   ring (showMenu)    the 144 px medallion (Diff*) as a menu entry, with 1 to 4 dots for the order
//   small symbol       24 x 24 at the bottom right (248, 206), in the egg selection and the status view (right of the thermometer)
//
// Reset screen (showScreen(Screen::Reset), setResetProgress), dark red (darker at night):
//   "Reset?"           scale 4, centered (y 12)
//   keys L, M, R       48 x 48 at y 56; the ones to hold are lit (L and R, then M)
//   hint of the phase  scale 2 (y 114)
//   progress bar       200 x 28 at (40, 140); the percent label only while a hold runs (waiting for M counts down without it)
//   foot               how to give up (y 180, scale 2)
//
// Minigame screens (showStage(), showSplash(), showStars()): the whole screen as LUXEL lays it out (Actors.h: actor catalog, HUD, title
// picture, result). Drawn here: the plain ground of a stage without backdrop, the shots (small rectangles over the actors), the energy bar
// over a boss and the stock of bombs right of the hearts. No debug text.
//
// Element budget of a stage (the scene takes luxel::Scene::kMaxItems = 64), worst case of each kind of game with hit boxes (setStageBoxes):
//   space shooter  8 backdrop "Space", 12 actors (one element each, no shadow), 12 hit boxes, 20 shots, 3 for the HUD (2 hearts, time bar),
//                  2 bombs, 1 energy bar of a boss = 58 (46 without the boxes)
//   ground game    19 backdrop "Meadow", 12 actors with shadow (2 each), 12 hit boxes, 3 for the HUD = 58 (46 without the boxes)
// Not covered: a stage with everything at once (Meadow, shadows and 20 shots) would need 81 elements. No game fills such a stage; the scene
// would leave out what comes last (shots, HUD).

namespace visu {

namespace {

static_assert(luxel::kStripPixels == panel::kWidth * luxel::kStripRows, "strip size of the library and the panel width differ");
static_assert(panel::kHeight % luxel::kStripRows == 0, "panel height must be a multiple of the strip rows of the library");

constexpr int kLampW = 32;
constexpr int kLampH = 64;
constexpr int kLampX = (panel::kWidth - kLampW) / 2;
constexpr int kLampY = 0;

// The lit tube of the sickroom (luxel SickLampOn), over the unlit one of the room picture, and its light: wide like the tube.
constexpr int kSickLampW = 80;
constexpr int kSickLampH = 32;
constexpr int kSickLampX = (panel::kWidth - kSickLampW) / 2;
constexpr int kSickLampY = 0;
constexpr int kSickGlowY = 22;  // centre of the light, just below the tube
constexpr int kSickGlowRx = 120;
constexpr int kSickGlowRy = 72;
constexpr int kSickGlowAlphaDay = 96;
constexpr int kSickGlowAlphaNight = 112;

constexpr int kWindowX = 24;
constexpr int kWindowY = 56;
constexpr int kWindowSize = 64;

// Light and mood (all alpha values 0..255): at night the room is dimmed, the lamp throws a light pool, by day a
// patch of sunlight lies below the window.
constexpr int kNightDimLampOn = 90;
constexpr int kNightDimLampOff = 140;
constexpr int kLampGlowRx = 96;
constexpr int kLampGlowRy = 80;
constexpr int kLampGlowAlpha = 96;
constexpr int kSunPatchY = 176;  // on the floor, below the window
constexpr int kSunPatchRx = 44;
constexpr int kSunPatchRy = 14;
constexpr int kSunPatchAlpha = 56;

// Display profile of the panel (gamma and saturation, see luxel::DisplayProfile). Neutral until somebody tunes it
// on the real panel: a negative midtone value darkens the mids, saturation 128 is unchanged. The ST7789 gamma
// registers (panel HAL) are a second, independent knob.
constexpr int kProfileMidtone = 0;       // -64..64
constexpr int kProfileSaturation = 128;  // 0..255

// Door of the home room. The inner opening is the leaf area of the art (grid 3..37 of 40 x 68, scaled by 2); what of the pet lies right of
// it is behind the jamb. The pet stands with its feet on the box bottom (y 200) and walks up to the door's bottom edge.
constexpr int kDoorW = 80;
constexpr int kDoorH = 136;
constexpr int kDoorX = 188;
constexpr int kDoorY = 24;
constexpr int kDoorInnerRight = kDoorX + 74;
constexpr int kDoorOpeningH = 128;
constexpr int kDoorCenterX = kDoorX + kDoorW / 2;

// Lock code: three dots on a translucent plate.
constexpr int kDotSize = 24;
constexpr int kDotCount = 3;
constexpr int kDotPitch = kDotSize + 8;
constexpr int kDotPad = 6;
constexpr int kDotPlateW = (kDotCount - 1) * kDotPitch + kDotSize + 2 * kDotPad;
constexpr int kDotPlateH = kDotSize + 2 * kDotPad;
constexpr int kDotPlateX = kWindowX + kWindowSize + (kDoorX - kWindowX - kWindowSize - kDotPlateW) / 2;  // between window and door
constexpr int kDotPlateY = 100;

// Info box: a line of text (scale 2) on a framed box.
constexpr int kBoxTextScale = 2;
constexpr int kBoxTextChars = 22;
constexpr int kBoxTextBytes = kBoxTextChars * 4 + 1;
constexpr int kInfoH = 36;
constexpr int kInfoY = 100;
constexpr int kInfoMaxW = kBoxTextChars * 6 * kBoxTextScale + 8;

// Night on the screens that are no room: darker background and three stars.
constexpr int kNightMenuDim = 120;
constexpr int16_t kNightMenuStars[3][2] = {{20, 40}, {250, 34}, {24, 196}};

constexpr int kStarSize = 8;
constexpr int kMaxStars = 4;
// Star positions relative to the window, one per pane; the moon sits in the top right pane.
constexpr int16_t kStarOffsets[kMaxStars][2] = {{6, 8}, {10, 44}, {46, 46}, {22, 16}};

constexpr int kPooSize = 40;
constexpr int kPooY = 192;
constexpr int kMaxPooShown = 2;
constexpr int kPooX[kMaxPooShown] = {8, 56};

// Stink clouds and flies over a heap that harms, both at the x of the heap. The clouds rise from the top of the heap, the flies circle above
// them: neither covers the other or the face of the heap.
constexpr int kStinkW = 40;
constexpr int kStinkH = 24;
constexpr int kStinkY = kPooY - kStinkH;
constexpr int kFliesY = kStinkY - 20;

constexpr int kBoxX = 96;
constexpr int kBoxY = 40;
constexpr int kBoxW = 176;
constexpr int kBoxH = 160;
constexpr int kPetCenterX = kBoxX + kBoxW / 2;
constexpr int kPetCenterY = kBoxY + kBoxH / 2;

// The green plus of the working medicine (setHealing): particles of the library from its second emitter. A particle position is the centre
// of its sprite; new ones start at the bottom edge of the area and rise by its height.
constexpr int kHealAreaX = 108;
constexpr int kHealAreaY = 76;
constexpr int kHealAreaW = 152;
constexpr int kHealAreaH = 106;
constexpr int kHealEveryMs = 1500;
constexpr int kHealSpritePx = 19;  // the larger of the two sprites of the library
constexpr int kHealSwayPx = 2;     // to either side
// When the emitter starts, one sign left of, one over and one right of the pet centre at once: the library spreads each
// over 24 x 24 px, they rise for 4 s at up to 16 px/s.
constexpr int kHealBurstX[3] = {kPetCenterX - 52, kPetCenterX, kPetCenterX + 52};
constexpr int kHealBurstY = kPetCenterY + 8;  // a bit low, so that they stay in the pet box until they are gone
constexpr int kHealBurstSpread = 12;
constexpr int kHealBurstRisePx = 64;

// Placeholder label (scale 2) inside the top of the pet box, right of the lamp (x 160..271).
constexpr int kLabelScale = 2;
constexpr int kLabelAreaX = 160;
constexpr int kLabelAreaW = 112;
constexpr int kLabelY = kBoxY + 4;

// Symbol of a refusal or of the cause of death: 32 x 32 (the LUXEL symbols), in the top right corner of the pet box.
constexpr int kSymbolSize = 32;
constexpr int kSymbolX = kBoxX + kBoxW - kSymbolSize - 4;
constexpr int kSymbolY = kBoxY + 4;
// Beside a ghost the symbol sits higher: the ghost floats, and the head of the dog would reach into it at kSymbolY.
constexpr int kGhostSymbolY = kDoorY + 4;
constexpr int kGhostPlatePad = 4;  // plate around it, like the info box: the brown symbols (hunger, dirt) would get lost on the door
constexpr int kGhostPlateSize = kSymbolSize + 2 * kGhostPlatePad;

// Debug text (scale 1), padded by 2 pixels on a black rectangle.
constexpr int kDebugMaxChars = 24;
constexpr int kDebugBytes = kDebugMaxChars * 4 + 1;  // UTF-8: up to 4 bytes per character
constexpr int kDebugX = 100;
constexpr int kDebugY = 206;
constexpr int kDebugPad = 2;
constexpr int kDebugH = 8 + 2 * kDebugPad;
constexpr int kDebugMaxW = kDebugMaxChars * 6 + 2 * kDebugPad;

// Egg selection screen.
constexpr int kEggBoxX = 70;
constexpr int kEggBoxY = 36;
constexpr int kEggBoxW = 140;
constexpr int kEggBoxH = 120;
constexpr int kArrowScale = 4;
constexpr int kArrowW = 6 * kArrowScale;
constexpr int kArrowH = 8 * kArrowScale;
constexpr int kArrowY = 100;
constexpr int kArrowLeftX = 22;
constexpr int kArrowRightX = panel::kWidth - 22 - kArrowW;
constexpr int kEggNameY = 168;
constexpr int kEggNameScale = 2;

// Action menu: the icon of the entry (144 px, LUXEL draws it at that size) on a plate of the same size.
// Vertical layout: box 32..175, name 184..199 (scale 2, 8 px gap), arrows centered on the box (y 88).
constexpr int kMenuIconSize = 144;
constexpr int kMenuBoxSize = kMenuIconSize;
constexpr int kMenuBoxX = (panel::kWidth - kMenuBoxSize) / 2;
constexpr int kMenuBoxY = 32;
constexpr int kMenuIconX = kMenuBoxX + (kMenuBoxSize - kMenuIconSize) / 2;
constexpr int kMenuIconY = kMenuBoxY + (kMenuBoxSize - kMenuIconSize) / 2;
constexpr int kMenuArrowY = kMenuBoxY + (kMenuBoxSize - 8 * kArrowScale) / 2;
constexpr int kMenuNameY = kMenuBoxY + kMenuBoxSize + 8;
constexpr int kMenuTitleY = 10;
constexpr const char* kConfirmTitle = "Wirklich abgeben?";

// Status view: four rows (icon, bar), the thermometer below them.
constexpr int kStatRows = 4;
constexpr int kStatIconSize = 48;
constexpr int kStatIconX = 28;
constexpr int kStatRowY = 8;
constexpr int kStatRowPitch = 48;
constexpr int kStatBarX = kStatIconX + kStatIconSize + 8;
constexpr int kStatBarW = 160;
constexpr int kStatBarH = 27;  // the tallest with a number of scale 2: the library cuts a mark at the number, 4 px stay above and below it
constexpr int kStatBarDy = (kStatIconSize - kStatBarH) / 2;
constexpr int kThermoSize = 32;
constexpr int kThermoX = panel::kWidth - 36 - kThermoSize;
constexpr int kThermoY = kStatRowY + kStatRows * kStatRowPitch;
constexpr int kStatusDebugChars = 6;  // "STATUS"
// The green plus of the working medicine, left of the thermometer.
constexpr int kHealIconSize = 24;
constexpr int kHealIconX = kThermoX - kHealIconSize - 4;
constexpr int kHealIconY = kThermoY + (kThermoSize - kHealIconSize) / 2;

// Small difficulty symbol of the egg selection and the status view.
constexpr int kDiffSmallSize = 24;
constexpr int kDiffSmallX = 248;
constexpr int kDiffSmallY = 206;

// Reset screen: question, the three keys, hint of the phase, progress bar, how to give up.
constexpr int kResetTitleScale = 4;
constexpr const char* kResetTitle = "Reset?";
constexpr int kResetTitleY = 12;
constexpr int kKeySize = 48;
constexpr int kKeyY = 56;
constexpr int kKeyPitch = 64;
constexpr int kKeyLeftX = (panel::kWidth - 2 * kKeyPitch - kKeySize) / 2;
constexpr int kKeyTextScale = 3;
constexpr int kResetHintY = 114;
constexpr int kResetBarX = 40;
constexpr int kResetBarY = 140;
constexpr int kResetBarW = 200;
constexpr int kResetBarH = 28;
constexpr int kResetFootY = 180;
constexpr int kResetLineChars = 19;  // the longest hint or foot line

// Everything stays on the visible part of the display (rounded corners, panel::isVisible).
constexpr bool rectVisible(int x, int y, int w, int h) {
    return panel::isVisible(x, y) && panel::isVisible(x + w - 1, y) && panel::isVisible(x, y + h - 1) &&
           panel::isVisible(x + w - 1, y + h - 1);
}
static_assert(rectVisible(kLampX, kLampY, kLampW, kLampH), "lamp in a display corner");
static_assert(rectVisible(kSickLampX, kSickLampY, kSickLampW, kSickLampH), "sickroom lamp in a display corner");
static_assert(rectVisible(kWindowX, kWindowY, kWindowSize, kWindowSize), "window in a display corner");
static_assert(rectVisible(kPooX[0], kPooY, kPooSize, kPooSize), "first heap in a display corner");
static_assert(rectVisible(kPooX[1], kPooY, kPooSize, kPooSize), "second heap in a display corner");
static_assert(rectVisible(kPooX[0], kFliesY, kStinkW, kStinkH) && rectVisible(kPooX[1], kFliesY, kStinkW, kStinkH) &&
                  rectVisible(kPooX[0], kStinkY, kStinkW, kStinkH) && rectVisible(kPooX[1], kStinkY, kStinkW, kStinkH),
              "stink and flies in a display corner");
static_assert(kFliesY >= kWindowY + kWindowSize && kStinkY >= kFliesY, "stink and flies below the window");
static_assert(kStinkW == kPooSize && kPooX[1] + kStinkW <= kBoxX, "stink and flies as wide as the heap, left of the pet box");
static_assert(rectVisible(kBoxX, kBoxY, kBoxW, kBoxH), "pet box in a display corner");
static_assert(kPooX[1] + kPooSize <= kBoxX && kWindowX + kWindowSize <= kBoxX, "the pet box must not overlap window and heaps");
static_assert(rectVisible(kLabelAreaX, kLabelY, kLabelAreaW, 8 * kLabelScale), "placeholder label in a display corner");
static_assert(kLabelAreaX >= kLampX + kLampW, "placeholder label must not cover the lamp");
static_assert(rectVisible(kSymbolX, kSymbolY, kSymbolSize, kSymbolSize), "symbol in a display corner");
static_assert(kSymbolX >= kLampX + kLampW && kSymbolX >= kBoxX && kSymbolX + kSymbolSize <= kBoxX + kBoxW &&
                  kSymbolY + kSymbolSize <= kBoxY + kBoxH,
              "symbol must lie inside the pet box and not cover the lamp");
static_assert(kSymbolY + kSymbolSize <= kDebugY - kDebugPad, "symbol must not cover the debug text");
static_assert(rectVisible(kSymbolX - kGhostPlatePad, kGhostSymbolY - kGhostPlatePad, kGhostPlateSize, kGhostPlateSize) && kGhostSymbolY <= kSymbolY,
              "symbol beside the ghost in a display corner");
static_assert(rectVisible(kDebugX - kDebugPad, kDebugY - kDebugPad, kDebugMaxW, kDebugH), "debug text in a display corner");
static_assert(kDebugX - kDebugPad >= kPooX[1] + kPooSize && kDebugY - kDebugPad >= kBoxY + kBoxH, "debug text must not cover heaps or pet box");
static_assert(rectVisible(kArrowLeftX, kArrowY, kArrowW, kArrowH) && rectVisible(kArrowRightX, kArrowY, kArrowW, kArrowH), "arrow in a display corner");
static_assert(rectVisible(kEggBoxX, kEggBoxY, kEggBoxW, kEggBoxH), "egg box in a display corner");
static_assert(rectVisible(kDoorX, kDoorY, kDoorW, kDoorH), "door in a display corner");
static_assert(kDoorX >= kLampX + kLampW && kDoorY + kDoorH <= kBoxY + kBoxH, "door right of the lamp and above the floor line of the pet");
static_assert(rectVisible(kDotPlateX, kDotPlateY, kDotPlateW, kDotPlateH), "lock dots in a display corner");
static_assert(kDotPlateX >= kWindowX + kWindowSize && kDotPlateX + kDotPlateW <= kDoorX, "lock dots between window and door");
static_assert(rectVisible((panel::kWidth - kInfoMaxW) / 2, kInfoY, kInfoMaxW, kInfoH), "info box in a display corner");
static_assert(17 * 6 * kEggNameScale <= panel::kWidth && kMenuTitleY + 8 * kEggNameScale <= kMenuBoxY, "menu headline above the box");
static_assert(rectVisible((panel::kWidth - 17 * 6 * kEggNameScale) / 2, kMenuTitleY, 17 * 6 * kEggNameScale, 8 * kEggNameScale),
              "menu headline in a display corner");
static_assert(rectVisible(kMenuBoxX, kMenuBoxY, kMenuBoxSize, kMenuBoxSize), "menu box in a display corner");
static_assert(kMenuBoxX >= kArrowLeftX + kArrowW && kMenuBoxX + kMenuBoxSize <= kArrowRightX, "menu box must not cover the arrows");
static_assert(kMenuBoxY + kMenuBoxSize <= kMenuNameY, "menu box must not cover the name");
static_assert(rectVisible(kArrowLeftX, kMenuArrowY, kArrowW, kArrowH) && rectVisible(kArrowRightX, kMenuArrowY, kArrowW, kArrowH),
              "menu arrow in a display corner");
// Longest menu name "Sauber machen" (13 characters) at scale 2 is 156 px wide; the name must end above the debug text (y 204).
static_assert(13 * 6 * kEggNameScale <= panel::kWidth && kMenuNameY + 8 * kEggNameScale <= kDebugY - kDebugPad, "menu name must fit");
static_assert(rectVisible((panel::kWidth - 13 * 6 * kEggNameScale) / 2, kMenuNameY, 13 * 6 * kEggNameScale, 8 * kEggNameScale),
              "menu name in a display corner");
static_assert(rectVisible(kStatIconX, kStatRowY, kStatIconSize, (kStatRows - 1) * kStatRowPitch + kStatIconSize),
              "status icons in a display corner");
static_assert(rectVisible(kStatBarX, kStatRowY + kStatBarDy, kStatBarW, kStatBarH) &&
                  rectVisible(kStatBarX, kStatRowY + (kStatRows - 1) * kStatRowPitch + kStatBarDy, kStatBarW, kStatBarH),
              "status bars in a display corner");
static_assert(kStatBarX >= kStatIconX + kStatIconSize, "status bar must not cover its icon");
static_assert(rectVisible(kThermoX, kThermoY, kThermoSize, kThermoSize), "thermometer in a display corner");
static_assert(kThermoY >= kStatRowY + (kStatRows - 1) * kStatRowPitch + kStatIconSize, "thermometer must not cover the last row");
static_assert(kThermoX >= kDebugX + kStatusDebugChars * 6 + 2 * kDebugPad && kThermoY + kThermoSize <= panel::kHeight,
              "thermometer must not be covered by the debug text of the status view");
static_assert(rectVisible(kHealIconX, kHealIconY, kHealIconSize, kHealIconSize), "plus of the status view in a display corner");
static_assert(kHealIconX >= kDebugX + kStatusDebugChars * 6 + 2 * kDebugPad && kHealIconX + kHealIconSize <= kThermoX &&
                  kHealIconY >= kStatRowY + (kStatRows - 1) * kStatRowPitch + kStatIconSize && kHealIconY + kHealIconSize <= panel::kHeight,
              "plus of the status view between debug text and thermometer, below the last row");
// Edges of the plus signs around their centres (left / top: half the sprite, right / bottom: the rest).
static_assert(kHealAreaX - kHealSpritePx / 2 - kHealSwayPx >= kBoxX &&
                  kHealAreaX + kHealAreaW - 1 + kHealSwayPx + (kHealSpritePx - kHealSpritePx / 2) <= kBoxX + kBoxW,
              "plus signs stay in the width of the pet box");
static_assert(kHealAreaY - kHealSpritePx / 2 >= kLampY + kLampH &&
                  kHealAreaY + kHealAreaH + (kHealSpritePx - kHealSpritePx / 2) <= kBoxY + kBoxH &&
                  kHealAreaY + kHealAreaH + (kHealSpritePx - kHealSpritePx / 2) <= kDebugY - kDebugPad,
              "plus signs below the lamp, in the pet box and above the debug text");
static_assert(kHealBurstY - kHealBurstSpread - kHealBurstRisePx - kHealSpritePx / 2 >= kBoxY &&
                  kHealBurstX[0] - kHealBurstSpread - kHealSpritePx / 2 - kHealSwayPx >= kBoxX &&
                  kHealBurstX[2] + kHealBurstSpread + (kHealSpritePx - kHealSpritePx / 2) + kHealSwayPx <= kBoxX + kBoxW,
              "first plus signs stay in the pet box");
static_assert(rectVisible(kDiffSmallX, kDiffSmallY, kDiffSmallSize, kDiffSmallSize), "small difficulty symbol in a display corner");
static_assert(kDiffSmallX >= kThermoX + kThermoSize, "small difficulty symbol must not cover the thermometer");
static_assert(kDiffSmallX >= kDebugX + kDebugMaxW, "small difficulty symbol must not be covered by the debug text");
static_assert(kDiffSmallX >= kEggBoxX + kEggBoxW || kDiffSmallY >= kEggNameY + 8 * kEggNameScale, "small difficulty symbol must not cover the egg");
static_assert(kKeyY >= kResetTitleY + 8 * kResetTitleScale && kResetHintY >= kKeyY + kKeySize && kResetBarY >= kResetHintY + 16 &&
                  kResetFootY >= kResetBarY + kResetBarH && kResetFootY + 16 <= kDebugY - kDebugPad,
              "reset screen layout");
static_assert(rectVisible(kKeyLeftX, kKeyY, 2 * kKeyPitch + kKeySize, kKeySize), "reset keys in a display corner");
static_assert(rectVisible(kResetBarX, kResetBarY, kResetBarW, kResetBarH), "reset bar in a display corner");
static_assert(rectVisible((panel::kWidth - kResetLineChars * 6 * 2) / 2, kResetFootY, kResetLineChars * 6 * 2, 16), "reset hint in a display corner");
static_assert(rectVisible((panel::kWidth - 6 * 6 * kResetTitleScale) / 2, kResetTitleY, 6 * 6 * kResetTitleScale, 8 * kResetTitleScale),
              "reset title in a display corner");

// Longest wait between two ticks: the creature animation wants steps of at most 256 ms (luxel::Creature::update).
constexpr uint32_t kMaxTickGapMs = 250;

// Minigame screens. The drawings of the actors do not report their next change, so a stage is built every kStageTickMs (the step of a
// game). The stars of a result pop in during the first kResultPopMs, after that they only twinkle every kResultTwinkleMs.
constexpr uint32_t kStageTickMs = 20;
constexpr uint32_t kResultPopMs = 1500;
constexpr uint32_t kResultStepMs = 40;
constexpr uint32_t kResultTwinkleMs = 250;

static_assert(static_cast<int>(minigame::Stage::kMaxActors) <= luxel::ActorSet::kMax, "the library must take every actor of a stage");
static_assert(minigame::kInvulnerable == luxel::kActorInvulnerable, "the flags of a stage are those of the library");

// Shots: border and fill, so that they show on a dark and on a light backdrop; own ones yellow, those of the enemies red.
constexpr luxel::Color kOwnShotBorder = luxel::Color::Black;
constexpr luxel::Color kOwnShotFill = luxel::Color::Yellow;
constexpr luxel::Color kEnemyShotBorder = luxel::Color::White;
constexpr luxel::Color kEnemyShotFill = luxel::Color::Red;

// Stock of bombs: one small figure each, right of the hearts of the library HUD (at x = 32 every 20 px).
constexpr int kHudHeartsX = 32;
constexpr int kHudHeartStep = 20;
constexpr int kHudY = 10;
constexpr int kBombSize = 12;
constexpr int kBombStep = 16;
constexpr int kBombGap = 6;       // between the hearts and the first bomb
constexpr int kMaxBombsShown = 2;  // as many as the space shooter can hold

// Energy of a boss: a small bar right over it (the game leaves the room for it under the HUD).
constexpr int kBossBarH = 6;
constexpr int kBossBarGap = 1;  // between bar and boss

// Room for a stage in the scene, for both kinds of game (see "Element budget of a stage" at the top).
constexpr int kSpaceItems = 8;     // elements of the backdrop "Space"
constexpr int kMeadowItems = 19;   // ... and of "Meadow"
constexpr int kHudItems = 2 + 1;   // both games: 2 hearts and the time bar
static_assert(kSpaceItems + (1 + 1) * minigame::Stage::kMaxActors + minigame::Stage::kMaxShots + kHudItems + kMaxBombsShown + 1 <=
                  luxel::Scene::kMaxItems,
              "a full stage of the space shooter (figure and hit box per actor, boss bar) must fit into the scene");
static_assert(kMeadowItems + (2 + 1) * minigame::Stage::kMaxActors + kHudItems <= luxel::Scene::kMaxItems,
              "a full stage of a ground game (figure, shadow and hit box per actor, no shots) must fit into the scene");

// Walks between the rooms: the pet leaves the screen at one edge and enters the next room at the other; through the door it goes to the
// door and out of sight. The speed is what is asked of the pet; a slow species or a baby stays below it. While it walks the picture is built
// every kTripTickMs.
constexpr int kTripSpeedPx = 150;                // screen pixels per second
constexpr uint32_t kTripTickMs = 50;
constexpr int kDefaultAccelPx = 40;              // distance to speed up or to stop until the real one has been measured
constexpr uint32_t kTripTimeoutMs = kRoomWalkMaxMs;  // a walk that would take longer is cut short
constexpr int kBrakeMarginPercent = 115;         // brake a little earlier than the measured way, the pet stops slightly later

// Ring: action menu, food menu, day care question, difficulty ring
enum class View : uint8_t { Room, EggSelect, Ring, Status, Reset, GameStage, Splash, Result };
// Walk of the pet: out of the old room and into the new one (Leave, Enter), or out of the home through the door and back in again.
enum class Trip : uint8_t { None, Leave, Enter, DoorOut, DoorIn };

struct State {
    luxel::Scene scene;        // ~4 KB, therefore static and never on the stack
    luxel::Creature pet;       // ~3 KB
    luxel::PetCanvas canvas;
    luxel::ParticleSystem fx;  // hearts, sparkles, bubbles, dust: see refreshEffects()
    luxel::SceneOutput* output = nullptr;  // set by init(), the strips go there
    uint32_t nowMs = 0;        // own clock: sum of all dtMs, drives the image animations
    bool changed = true;       // something was set since the last tick(): the next picture must be built now
    Species species = Species::Cat;
    uint32_t seed = 0;
    bool hasPet = false;       // setPet() was called
    bool walking = false;
    Facing facing = Facing::Right;             // wanted facing (not applied while the pet walks between rooms)
    ImageId lastImage = ImageId::Count;        // last picture of the pet asked for (applied when the pet has arrived)
    bool hasImage = false;
    Room room = Room::Home;                    // the room that is drawn
    Room destRoom = Room::Home;                // the room the pet is to be in (setRoom)
    Trip trip = Trip::None;
    int8_t tripDir = 1;                        // +1: the pet walks to the right (leaves at the right edge, enters at the left), -1: to the left
    bool tripBraking = false;
    int tripAccelPx = -1;                      // way to speed up from standstill, measured on the way out (-1: not yet)
    int tripOffset = 0;                        // horizontal offset of the pet from its place in the room, in pixels
    int tripOffset0 = 0;                       // ... at the start of the phase
    uint32_t tripGround0 = 0;                  // ground distance of the pet at the start of the phase (Creature::groundOffset)
    uint32_t tripMs = 0;                       // time since the start of the walk
    bool doorAway = false;                     // setDoorNote(): the pet is to be out of the door
    bool petOut = false;                       // ... and it is (a walk brings the two together)
    Food food = Food::Meal;
    int8_t lockDots = -1;                      // filled dots of the lock code, -1: not shown
    bool hasInfo = false;
    char info[kBoxTextBytes] = {};             // text of the info box
    const char* menuTitle = nullptr;           // headline of the menu shown (string literal), nullptr: none
    bool lampOn = true;
    bool healing = false;      // setHealing(): the medicine works
    bool healRunning = false;  // ... and the emitter of the plus signs runs (see refreshHealing())
    uint8_t poo = 0;           // heaps shown, 0..kMaxPooShown
    uint8_t pooHarmful = 0;    // ... the first of them with stink and flies, 0..poo
    Sky sky = Sky::Day;
    uint16_t stars = 0;        // stars shown at night, 0..kMaxStars
    View view = View::Room;
    Symbol symbol = Symbol::None;               // symbol of a refusal in the room (showSymbol)
    const char* label = nullptr;                // placeholder label in the room (string literal), nullptr: none
    luxel::Color labelBg = luxel::Color::Black;
    const char* eggName = "";                   // egg selection: name below the egg (string literal)
    ImageId menuEntry = ImageId::MENU_PLAY;     // menus: the entry shown
    StatusView status = {};                     // status view: what is shown
    luxel::ActorSet actors;                     // minigame stage: the actors with their animation state ...
    int16_t stageGroundY = 0;                   // ... the ground line ...
    bool stagePlain = false;                    // ... whether there is no backdrop (plain ground drawn here) ...
    uint8_t stageHearts = 0;                    // ... and the HUD
    uint8_t stageMaxHearts = 0;
    int8_t stageTimePercent = -1;
    uint8_t stageBombs = 0;
    uint8_t stageMaxBombs = 0;
    int8_t stageBossPercent = -1;               // energy bar over the box of the boss, < 0: none
    minigame::Box stageBossBox = {};
    minigame::Shot stageShots[minigame::Stage::kMaxShots] = {};  // ... and the shots of the picture
    uint8_t stageShotCount = 0;
    bool stageBoxes = false;                    // setStageBoxes()
    uint8_t resultStars = 0;                    // result screen: the stars ...
    uint32_t resultStartMs = 0;                 // ... and since when it is shown (nowMs)
    const char* splashName = nullptr;           // title picture of a game (static text)
    Difficulty difficulty = Difficulty::Normal; // the small symbol of the egg selection and the status view
    ResetPhase resetPhase = ResetPhase::HoldLR;  // reset screen: the hint ...
    uint8_t resetPercent = 0;                   // ... and the bar
    bool hasDebug = false;
    char debug[kDebugBytes] = {};               // debug text (UTF-8, at most kDebugMaxChars characters)
};

State g_state;

luxel::SpeciesId toLibrary(Species species) {
    switch (species) {
        case Species::Cat: return luxel::SpeciesId::Cat;
        case Species::Dog: return luxel::SpeciesId::Dog;
        case Species::Owl: return luxel::SpeciesId::Owl;
    }
    return luxel::SpeciesId::Cat;
}

// The LUXEL picture of a symbol; false for None.
bool symbolImage(Symbol symbol, luxel::ImageId& out) {
    switch (symbol) {
        case Symbol::Hunger: out = luxel::ImageId::SymHunger; return true;
        case Symbol::Boredom: out = luxel::ImageId::SymBored; return true;
        case Symbol::Dirt: out = luxel::ImageId::SymDirty; return true;
        case Symbol::Full: out = luxel::ImageId::SymFull; return true;
        case Symbol::Tired: out = luxel::ImageId::SymTired; return true;
        case Symbol::Weak: out = luxel::ImageId::SymWeak; return true;
        case Symbol::Clean: out = luxel::ImageId::SymAlreadyClean; return true;
        case Symbol::NoPoo: out = luxel::ImageId::SymNoPoop; return true;
        case Symbol::StillDay: out = luxel::ImageId::SymStillDay; return true;
        case Symbol::Clock: out = luxel::ImageId::SymClock; return true;
        case Symbol::Disease: out = luxel::ImageId::SymIllnessDeath; return true;
        case Symbol::Sick: out = luxel::ImageId::SymSick; return true;
        case Symbol::Zzz: out = luxel::ImageId::SymZzz; return true;
        case Symbol::Cross: out = luxel::ImageId::SymCross; return true;
        case Symbol::None: break;
    }
    return false;
}

// The symbol of a refusal or of the cause of death on top of the room.
void buildSymbol(State& s) {
    using luxel::Color;
    luxel::ImageId lib;
    if (!symbolImage(s.symbol, lib)) return;
    const bool ghost = s.hasPet && s.pet.state() == luxel::PetState::Ghost;
    if (ghost) {
        s.scene.rect(kSymbolX - kGhostPlatePad, kGhostSymbolY - kGhostPlatePad, kGhostPlateSize, kGhostPlateSize, Color::White, Color::DarkBlue);
    }
    s.scene.image(lib, kSymbolX, ghost ? kGhostSymbolY : kSymbolY);
}

// The picture of a room.
luxel::ImageId roomImage(Room room) {
    switch (room) {
        case Room::Playroom: return luxel::ImageId::RoomPlayroom;
        case Room::Kitchen: return luxel::ImageId::RoomKitchen;
        case Room::Home: return luxel::ImageId::RoomBackground;
        case Room::Utility: return luxel::ImageId::RoomUtility;
        case Room::Bathroom: return luxel::ImageId::RoomBathroom;
        case Room::Sickroom: return luxel::ImageId::RoomSickroom;
    }
    return luxel::ImageId::RoomBackground;
}

// Where the pet stands in its room: the largest integer scale that fits the pet box, centred, flush with the bottom (the same as
// Scene::petInBox). x and y are the corner of the canvas on the screen, b the envelope of the pet in the canvas. scale 0: no pet shape.
struct Placement {
    int scale = 0;
    int x = 0;
    int y = 0;
    luxel::PetRect b = {0, 0, 0, 0};
};

Placement placementOf(const luxel::Creature& pet) {
    Placement p;
    p.b = pet.getBounds();
    if (p.b.w <= 0 || p.b.h <= 0) return p;
    const int fitW = kBoxW / p.b.w;
    const int fitH = kBoxH / p.b.h;
    const int fit = fitW < fitH ? fitW : fitH;
    p.scale = fit > 1 ? fit : 1;
    p.x = kBoxX + (kBoxW - p.b.w * p.scale) / 2 - p.b.x * p.scale;
    p.y = kBoxY + kBoxH - (p.b.y + p.b.h) * p.scale;
    return p;
}

// The place of the pet on its way through the door, tripOffset pixels right of its place in the room: the further it has gone towards the
// door, the higher it stands, and beyond half way it is drawn one step smaller if it would not fit the opening.
struct DoorPlacement {
    int x = 0, y = 0, scale = 0;
    int left = 0;  // left edge of the pet on the screen
};

int doorScale(const Placement& p) {
    const int fit = kDoorOpeningH / p.b.h;
    const int scale = fit < p.scale ? fit : p.scale;
    return scale > 1 ? scale : 1;
}

DoorPlacement doorPlacement(const Placement& p, int offset) {
    constexpr int kPlaceX = kBoxX + kBoxW / 2;  // centre of the pet in the room
    constexpr int kFloorY = kBoxY + kBoxH;
    int depth = offset * 256 / (kDoorCenterX - kPlaceX);
    depth = depth < 0 ? 0 : (depth > 256 ? 256 : depth);
    DoorPlacement d;
    d.scale = depth > 128 ? doorScale(p) : p.scale;
    const int cx = kPlaceX + offset;
    d.x = cx - (2 * p.b.x + p.b.w) * d.scale / 2;
    d.y = kFloorY - (kFloorY - (kDoorY + kDoorH)) * depth / 256 - (p.b.y + p.b.h) * d.scale;
    d.left = d.x + p.b.x * d.scale;
    return d;
}

bool doorWalk(const State& s) { return s.trip == Trip::DoorOut || s.trip == Trip::DoorIn; }

// The lock code dots over the room (hidden while the pet is still on its way out).
void buildLock(State& s) {
    using luxel::Color;
    if (s.lockDots < 0 || doorWalk(s) || (s.doorAway && !s.petOut)) return;
    s.scene.shade(kDotPlateX, kDotPlateY, kDotPlateW, kDotPlateH, Color::Black, 150);
    for (int i = 0; i < kDotCount; ++i) {
        s.scene.image(i < s.lockDots ? luxel::ImageId::CodeDot : luxel::ImageId::CodeDotEmpty, kDotPlateX + kDotPad + i * kDotPitch, kDotPlateY + kDotPad);
    }
}

// The info box in the middle of the room.
void buildInfo(State& s) {
    using luxel::Color;
    if (!s.hasInfo) return;
    const int w = luxel::Scene::textWidth(s.info, kBoxTextScale);
    const int boxW = w + 24 < kInfoMaxW ? w + 24 : kInfoMaxW;
    s.scene.rect((panel::kWidth - boxW) / 2, kInfoY, boxW, kInfoH, Color::White, Color::DarkBlue);
    s.scene.text((panel::kWidth - w) / 2, kInfoY + (kInfoH - 8 * kBoxTextScale) / 2, s.info, kBoxTextScale, Color::White);
}

// Describes the whole room anew (the scene compares it with the last picture itself).
void buildRoom(State& s) {
    using luxel::Color;
    using luxel::ImageId;
    s.scene.begin(Color::Black, s.nowMs);
    const bool home = s.room == Room::Home;
    s.scene.image(roomImage(s.room), 0, 0);
    if (home) {
        const ImageId door = doorWalk(s) ? ImageId::DoorOpen : (s.petOut && s.doorAway ? ImageId::DoorNote : ImageId::Door);
        s.scene.image(door, kDoorX, kDoorY);
        s.scene.image(s.lampOn ? ImageId::LampOn : ImageId::LampOff, kLampX, kLampY);
    }
    const bool night = s.sky == Sky::Night;
    if (night) {
        // Night: the room is dimmed, the window (moon, stars) stays bright; the lamp, if on, throws a light pool. The other rooms
        // have their own lamp, which is on; in the sickroom, where the pet rests, it is as dark as at home while the lamp is off.
        const bool dark = (home || s.room == Room::Sickroom) && !s.lampOn;
        s.scene.shade(0, 0, panel::kWidth, panel::kHeight, Color::DarkBlue, dark ? kNightDimLampOff : kNightDimLampOn);
        if (home) {
            s.scene.image(ImageId::WindowMoon, kWindowX, kWindowY);
            for (int i = 0; i < s.stars; ++i) {
                s.scene.image(ImageId::Star, kWindowX + kStarOffsets[i][0], kWindowY + kStarOffsets[i][1]);
            }
            if (s.lampOn) s.scene.glow(kLampX + kLampW / 2, kLampY + kLampH, kLampGlowRx, kLampGlowRy, Color::Yellow, kLampGlowAlpha);
        }
    } else if (home) {
        s.scene.image(ImageId::WindowSun, kWindowX, kWindowY);
        // A soft patch of sunlight on the floor below the window.
        s.scene.glow(kWindowX + kWindowSize / 2 + 8, kSunPatchY, kSunPatchRx, kSunPatchRy, Color::Yellow, kSunPatchAlpha);
    }
    if (s.room == Room::Sickroom && s.lampOn) {  // after the night shade: the lit tube stays bright
        s.scene.image(ImageId::SickLampOn, kSickLampX, kSickLampY);
        s.scene.glow(kSickLampX + kSickLampW / 2, kSickGlowY, kSickGlowRx, kSickGlowRy, Color::Yellow,
                     night ? kSickGlowAlphaNight : kSickGlowAlphaDay);
    }
    if (showsPoo(s.room)) {
        for (int i = 0; i < s.poo; ++i) s.scene.image(ImageId::Poop, kPooX[i], kPooY);
        for (int i = 0; i < s.pooHarmful; ++i) {
            s.scene.image(ImageId::Stink, kPooX[i], kStinkY);
            s.scene.image(ImageId::Flies, kPooX[i], kFliesY);
        }
    }
    if (s.hasPet && (s.trip != Trip::None || !s.petOut)) {
        if (s.trip == Trip::None) {
            s.scene.petInBox(s.pet, s.canvas, kBoxX, kBoxY, kBoxW, kBoxH);
        } else if (doorWalk(s)) {
            const Placement p = placementOf(s.pet);
            if (p.scale > 0) {
                const DoorPlacement d = doorPlacement(p, s.tripOffset);
                if (d.left < kDoorInnerRight) s.scene.pet(s.pet, s.canvas, d.x, d.y, d.scale, Color::Black, kDoorInnerRight);
            }
        } else {
            // On the way between two rooms: the same place and size, shifted sideways; nothing while the pet is off the screen.
            const Placement p = placementOf(s.pet);
            const int left = p.x + p.b.x * p.scale + s.tripOffset;
            if (p.scale > 0 && left < panel::kWidth && left + p.b.w * p.scale > 0) {
                s.scene.pet(s.pet, s.canvas, p.x + s.tripOffset, p.y, p.scale);
            }
        }
    }
    s.scene.particles(s.fx);  // over the pet, under label and symbol
    if (s.label != nullptr) {  // on top of the pet: the label must stay readable
        const int w = luxel::Scene::textWidth(s.label, kLabelScale);
        s.scene.text(kLabelAreaX + (kLabelAreaW - w) / 2, kLabelY, s.label, kLabelScale, Color::White, s.labelBg);
    }
    buildLock(s);
    buildInfo(s);
    buildSymbol(s);
}

// ---- Particle effects ------------------------------------------------------------------------

// Removes every particle and stops both emitters, the one of the plus signs included.
void clearEffects(State& s) {
    s.fx.clear();
    s.healRunning = false;
}

// Another room is drawn from now on: what floats in the old one must not show in the new one. The caller sets the emitters anew.
void setDrawnRoom(State& s, Room room) {
    if (s.room == room) return;
    s.room = room;
    clearEffects(s);
}

// The rising plus signs are shown: the medicine works and the pet stands in the room on the screen.
bool healShown(const State& s) { return s.healing && s.view == View::Room && s.hasPet && s.trip == Trip::None && !s.petOut && !s.doorAway; }

// The plus signs of the working medicine: the second emitter of the particles, on exactly while healShown(). When it starts, a few signs at
// once around the pet, else there would be only one for the first kHealEveryMs. Signs already under way rise to their end.
void refreshHealing(State& s) {
    using luxel::ParticleKind;
    const bool shown = healShown(s);
    s.fx.emitSlow(ParticleKind::Plus, kHealAreaX, kHealAreaY, kHealAreaW, kHealAreaH, shown ? kHealEveryMs : 0);
    if (shown && !s.healRunning) {
        for (const int x : kHealBurstX) s.fx.burst(ParticleKind::Plus, x, kHealBurstY, 1);
    }
    s.healRunning = shown;
}

// Ambient effects for the pet state shown (the first continuous emitter): soap bubbles in the bath, sparkles for
// angel, ghost and evolution, dust motes in the day light of the room. Called whenever state or sky change.
void refreshEmitter(State& s) {
    using luxel::ParticleKind;
    if (s.view != View::Room) {  // nothing floats around the menus
        clearEffects(s);
        return;
    }
    const bool petShown = s.hasPet && !s.petOut && !doorWalk(s);
    const luxel::PetState state = s.pet.state();
    if (petShown && state == luxel::PetState::Bathing) {
        s.fx.emit(ParticleKind::Bubble, kBoxX + 32, kBoxY + 60, kBoxW - 64, 90, 6);
    } else if (petShown && (state == luxel::PetState::Angel || state == luxel::PetState::Ghost)) {
        s.fx.emit(ParticleKind::Sparkle, kBoxX + 24, kBoxY + 16, kBoxW - 48, kBoxH - 40, 3);
    } else if (petShown && state == luxel::PetState::Evolving) {
        s.fx.emit(ParticleKind::Sparkle, kBoxX + 16, kBoxY + 8, kBoxW - 32, kBoxH - 24, 10);
    } else if (s.sky == Sky::Day && s.room == Room::Home) {
        s.fx.emit(ParticleKind::Dust, kWindowX + 8, kWindowY + 40, 150, 90, 1);
    } else {
        s.fx.emit(ParticleKind::Dust, 0, 0, 0, 0, 0);  // no emitter; particles still alive fade out by themselves
    }
}

// One-shot effects on a change of the pet state: a happy burst of hearts after eating, bathing or the medicine,
// sparkles when the pill is taken.
void burstOnChange(State& s, luxel::PetState from, luxel::PetState to) {
    using luxel::ParticleKind;
    using luxel::PetState;
    if (from == to) return;
    if (to == PetState::TakingPill) s.fx.burst(ParticleKind::Sparkle, kPetCenterX, kPetCenterY, 6);
    if (to == PetState::Normal && (from == PetState::Eating || from == PetState::Bathing || from == PetState::TakingPill)) {
        s.fx.burst(ParticleKind::Heart, kPetCenterX, kPetCenterY - 8, 4);
    }
}

// THE ASSIGNMENT of the code names of the pictures that are no pet pictures (image_id.h, the list of names is
// leading) to the LUXEL pictures, with the German name shown under a menu entry (nullptr: none). LUXEL keeps
// its own names; what LUXEL has no motive for yet is a placeholder here (see the table). One row per ID in
// the order of the enum (checked below).
struct OtherImage {
    ImageId id;
    luxel::ImageId lib;
    const char* name;
};

constexpr OtherImage kOtherImages[] = {
    // Stat icons of the status view: LUXEL's StatHp (heart), StatSatiety (meat bone), StatFitness (lightning), StatFun (note).
    {ImageId::ICON_STAT_HP, luxel::ImageId::StatHp, nullptr},
    {ImageId::ICON_STAT_SATIETY, luxel::ImageId::StatSatiety, nullptr},
    {ImageId::ICON_STAT_FITNESS, luxel::ImageId::StatFitness, nullptr},
    {ImageId::ICON_STAT_FUN, luxel::ImageId::StatFun, nullptr},
    // Thermometer (only while sick): LUXEL's symbol for "sick".
    {ImageId::ICON_SICK, luxel::ImageId::SymSick, nullptr},
    // Entries of the action menu.
    {ImageId::MENU_PLAY, luxel::ImageId::MenuPlay, "Spielen"},
    {ImageId::MENU_FEED, luxel::ImageId::MenuFeed, "Füttern"},
    {ImageId::MENU_CLEAN, luxel::ImageId::MenuClean, "Sauber machen"},
    {ImageId::MENU_BATH, luxel::ImageId::MenuBathe, "Baden"},
    {ImageId::MENU_MEDICINE, luxel::ImageId::MenuMedicine, "Medizin"},
    {ImageId::MENU_DAYCARE, luxel::ImageId::MenuCare, "Betreuung"},
    {ImageId::MENU_BACK, luxel::ImageId::MenuBack, "Zurück"},
    // Food menu, day care question, lock code.
    {ImageId::MENU_FOOD_FISH, luxel::ImageId::FoodFish, "Fisch"},
    {ImageId::MENU_FOOD_FISH_OWL, luxel::ImageId::FoodOwlFish, "Fisch"},
    {ImageId::MENU_FOOD_BONE, luxel::ImageId::FoodBone, "Knochen"},
    {ImageId::MENU_FOOD_CAKE, luxel::ImageId::FoodCake, "Kuchen"},
    {ImageId::MENU_CONFIRM_NO, luxel::ImageId::AnswerNo, "Nein"},
    {ImageId::MENU_CONFIRM_YES, luxel::ImageId::AnswerYes, "Ja"},
    {ImageId::MENU_LOCK_DOT, luxel::ImageId::CodeDot, nullptr},
    // Difficulty ring (its "back" is MENU_BACK).
    {ImageId::DIFF_EASY, luxel::ImageId::DiffEasy, "Leicht"},
    {ImageId::DIFF_NORMAL, luxel::ImageId::DiffNormal, "Normal"},
    {ImageId::DIFF_HARD, luxel::ImageId::DiffHard, "Schwer"},
    {ImageId::DIFF_ULTRA, luxel::ImageId::DiffUltra, "Ultra"},
};
constexpr int kOtherImageCount = static_cast<int>(sizeof(kOtherImages) / sizeof(kOtherImages[0]));
static_assert(kOtherImageCount == kImageCount - kPetImageCount, "one row per picture that is no pet picture");

constexpr bool otherImagesInOrder() {
    for (int i = 0; i < kOtherImageCount; ++i) {
        if (kOtherImages[i].id != static_cast<ImageId>(kPetImageCount + i)) return false;
    }
    return true;
}
static_assert(otherImagesInOrder(), "the rows of kOtherImages must follow the order of the IDs in image_id.h");

// The row of an ID (an icon or menu entry), nullptr for anything else.
const OtherImage* otherImageOf(ImageId id) {
    for (const OtherImage& row : kOtherImages) {
        if (row.id == id) return &row;
    }
    return nullptr;
}

const char* eggNameOf(Species species) {
    switch (species) {
        case Species::Cat: return "Kätzchen-Ei";
        case Species::Dog: return "Hunde-Ei";
        case Species::Owl: return "Eulen-Ei";
    }
    return "";
}

// ---- Difficulty ----

// The picture of a grade in the ring.
ImageId imageOf(Difficulty difficulty) {
    switch (difficulty) {
        case Difficulty::Easy: return ImageId::DIFF_EASY;
        case Difficulty::Normal: return ImageId::DIFF_NORMAL;
        case Difficulty::Hard: return ImageId::DIFF_HARD;
        case Difficulty::Ultra: return ImageId::DIFF_ULTRA;
    }
    return ImageId::DIFF_NORMAL;
}

// The small symbol at the bottom right (egg selection and status view).
void buildSmallDifficulty(State& s) {
    luxel::ImageId id = luxel::ImageId::DiffNormalSmall;
    switch (s.difficulty) {
        case Difficulty::Easy: id = luxel::ImageId::DiffEasySmall; break;
        case Difficulty::Normal: break;
        case Difficulty::Hard: id = luxel::ImageId::DiffHardSmall; break;
        case Difficulty::Ultra: id = luxel::ImageId::DiffUltraSmall; break;
    }
    s.scene.image(id, kDiffSmallX, kDiffSmallY);
}

// Background of the screens that are no room: dark blue, at night darker with a few stars.
void beginScreen(State& s) {
    using luxel::Color;
    s.scene.begin(Color::DarkBlue, s.nowMs);
    if (s.sky != Sky::Night) return;
    s.scene.shade(0, 0, panel::kWidth, panel::kHeight, Color::Black, kNightMenuDim);
    for (const auto& star : kNightMenuStars) s.scene.image(luxel::ImageId::Star, star[0], star[1]);
}

// Egg selection: solid background, the egg of the species in the middle, its name below, "<" and ">"
// as a hint for the buttons L and R.
void buildEggSelect(State& s) {
    using luxel::Color;
    beginScreen(s);
    s.scene.text(kArrowLeftX, kArrowY, "<", kArrowScale, Color::White);
    s.scene.text(kArrowRightX, kArrowY, ">", kArrowScale, Color::White);
    s.scene.petInBox(s.pet, s.canvas, kEggBoxX, kEggBoxY, kEggBoxW, kEggBoxH);
    const int w = luxel::Scene::textWidth(s.eggName, kEggNameScale);
    s.scene.text((panel::kWidth - w) / 2, kEggNameY, s.eggName, kEggNameScale, Color::White);
    buildSmallDifficulty(s);
}

// Menus: same background as the egg selection, the entry (big icon on a plate, selection brackets) in the middle, its name below.
void buildRing(State& s) {
    using luxel::Color;
    beginScreen(s);
    if (s.menuTitle != nullptr) {
        const int w = luxel::Scene::textWidth(s.menuTitle, kEggNameScale);
        s.scene.text((panel::kWidth - w) / 2, kMenuTitleY, s.menuTitle, kEggNameScale, Color::White);
    }
    s.scene.text(kArrowLeftX, kMenuArrowY, "<", kArrowScale, Color::White);
    s.scene.text(kArrowRightX, kMenuArrowY, ">", kArrowScale, Color::White);

    const OtherImage* entry = otherImageOf(s.menuEntry);
    if (entry == nullptr) return;
    s.scene.rect(kMenuBoxX, kMenuBoxY, kMenuBoxSize, kMenuBoxSize, Color::None, Color::Blue);
    s.scene.image(entry->lib, kMenuIconX, kMenuIconY);
    s.scene.image(luxel::ImageId::MenuSelect, kMenuBoxX, kMenuBoxY);
    if (entry->name != nullptr) {
        const int w = luxel::Scene::textWidth(entry->name, kEggNameScale);
        s.scene.text((panel::kWidth - w) / 2, kMenuNameY, entry->name, kEggNameScale, Color::White);
    }
}

// Color of a status bar by its zone: below the first mark red, below the second orange, else green.
luxel::Color zoneColor(const StatusBar& bar) {
    if (bar.mark1 >= 0 && bar.percent < bar.mark1) return luxel::Color::Red;
    if (bar.mark2 >= 0 && bar.percent < bar.mark2) return luxel::Color::Orange;
    return luxel::Color::Green;
}

// Status view: one row per value (icon left, bar with marks and percent label), the thermometer when sick.
void buildStatus(State& s) {
    using luxel::Color;
    beginScreen(s);
    const struct {
        ImageId icon;
        const StatusBar* bar;
    } rows[kStatRows] = {
        {ImageId::ICON_STAT_HP, &s.status.hp},
        {ImageId::ICON_STAT_SATIETY, &s.status.satiety},
        {ImageId::ICON_STAT_FITNESS, &s.status.fitness},
        {ImageId::ICON_STAT_FUN, &s.status.fun},
    };
    for (int i = 0; i < kStatRows; ++i) {
        const int y = kStatRowY + i * kStatRowPitch;
        if (const OtherImage* icon = otherImageOf(rows[i].icon)) s.scene.image(icon->lib, kStatIconX, y);
        const StatusBar& bar = *rows[i].bar;
        s.scene.bar(kStatBarX, y + kStatBarDy, kStatBarW, kStatBarH, bar.percent, zoneColor(bar), Color::DarkGray, Color::White, bar.mark1,
                    bar.mark2, true);
    }
    if (s.status.sick) {
        if (const OtherImage* sick = otherImageOf(ImageId::ICON_SICK)) s.scene.image(sick->lib, kThermoX, kThermoY);
    }
    if (s.status.healing) s.scene.image(luxel::ImageId::HealPlus, kHealIconX, kHealIconY);
    buildSmallDifficulty(s);
}

// Hint of a phase of the reset (at most kResetLineChars characters).
const char* resetHint(ResetPhase phase) {
    switch (phase) {
        case ResetPhase::HoldLR: return "L+R halten";
        case ResetPhase::WaitM: return "Jetzt M halten";
        case ResetPhase::HoldM: return "M weiter halten";
    }
    return "";
}

// A line of text centered on the screen.
void centeredText(State& s, int y, const char* text, int scale, luxel::Color color) {
    s.scene.text((panel::kWidth - luxel::Scene::textWidth(text, scale)) / 2, y, text, scale, color);
}

// Reset screen: the question, the three buttons with the ones to hold lit, the hint of the phase, the progress bar and how to give up.
void buildReset(State& s) {
    using luxel::Color;
    s.scene.begin(Color::DarkRed, s.nowMs);
    if (s.sky == Sky::Night) s.scene.shade(0, 0, panel::kWidth, panel::kHeight, Color::Black, kNightMenuDim);
    centeredText(s, kResetTitleY, kResetTitle, kResetTitleScale, Color::White);
    const bool waiting = s.resetPhase == ResetPhase::WaitM;
    static constexpr const char* kKeyNames[3] = {"L", "M", "R"};
    for (int i = 0; i < 3; ++i) {
        const bool lit = (s.resetPhase == ResetPhase::HoldLR) == (i != 1);
        const int x = kKeyLeftX + i * kKeyPitch;
        s.scene.image(lit ? luxel::ImageId::KeyHold : luxel::ImageId::KeyIdle, x, kKeyY);
        s.scene.text(x + (kKeySize - luxel::Scene::textWidth(kKeyNames[i], kKeyTextScale)) / 2 + 1, kKeyY + (kKeySize - 8 * kKeyTextScale) / 2,
                     kKeyNames[i], kKeyTextScale, lit ? Color::DarkBlue : Color::White);
    }
    centeredText(s, kResetHintY, resetHint(s.resetPhase), kEggNameScale, Color::White);
    s.scene.bar(kResetBarX, kResetBarY, kResetBarW, kResetBarH, s.resetPercent, waiting ? Color::Blue : Color::Orange, Color::DarkGray,
                Color::White, -1, -1, !waiting);
    centeredText(s, kResetFootY, waiting ? "L oder R = Abbruch" : "Loslassen = Abbruch", kEggNameScale, Color::LightGray);
}

// Debug text on top of everything: black rectangle with a small white line.
void addDebugText(State& s) {
    if (!s.hasDebug) return;
    using luxel::Color;
    const int w = luxel::Scene::textWidth(s.debug, 1);
    s.scene.rect(kDebugX - kDebugPad, kDebugY - kDebugPad, w + 2 * kDebugPad, kDebugH, Color::None, Color::Black);
    s.scene.text(kDebugX, kDebugY, s.debug, 1, Color::White);
}

// ---- Minigame screens --------------------------------------------------------------------------

bool isGameView(View view) { return view == View::GameStage || view == View::Splash || view == View::Result; }

// Leaves whatever is shown for one of the minigame screens: nothing of the room goes on there.
void enterGameView(State& s, View view) {
    s.view = view;
    s.lockDots = -1;
    refreshEmitter(s);
}

// A bomb of the stock, 12 x 12; p0 = 1: in stock, 0: used up (dark, like an empty heart).
int bombShapes(uint32_t p0, uint32_t, luxel::ArtShape* out, int max) {
    using luxel::ArtShape;
    using luxel::Color;
    using luxel::ShapeKind;
    int n = 0;
    const auto put = [&](ShapeKind kind, Color color, int x, int y, int w, int h) {
        if (n >= max) return;
        out[n++] = ArtShape{static_cast<uint8_t>(kind), static_cast<uint8_t>(color), static_cast<uint8_t>(x), static_cast<uint8_t>(y),
                            static_cast<uint8_t>(w), static_cast<uint8_t>(h)};
    };
    const bool full = p0 != 0;
    put(ShapeKind::Ellipse, Color::Black, 0, 2, 10, 10);
    put(ShapeKind::Ellipse, full ? Color::Orange : Color::DarkGray, 1, 3, 8, 8);
    if (full) {
        put(ShapeKind::Line, Color::Black, 7, 3, 10, 1);  // the fuse: from (7, 3) to (10, 1)
        put(ShapeKind::Rect, Color::Yellow, 9, 0, 3, 3);  // and its spark
    }
    return n;
}

void buildShots(State& s) {
    for (uint8_t i = 0; i < s.stageShotCount; ++i) {
        const minigame::Shot& shot = s.stageShots[i];
        const bool own = shot.kind == minigame::ShotKind::Own;
        s.scene.rect(shot.box.x, shot.box.y, shot.box.w, shot.box.h, own ? kOwnShotBorder : kEnemyShotBorder,
                     own ? kOwnShotFill : kEnemyShotFill);
    }
}

void buildBombs(State& s) {
    const int shown = s.stageMaxBombs < kMaxBombsShown ? s.stageMaxBombs : kMaxBombsShown;
    const int left = kHudHeartsX + s.stageMaxHearts * kHudHeartStep + kBombGap;
    for (int i = 0; i < shown; ++i) {
        s.scene.figure(left + i * kBombStep, kHudY, kBombSize, kBombSize, bombShapes, i < s.stageBombs ? 1u : 0u);
    }
}

void buildBossBar(State& s) {
    using luxel::Color;
    if (s.stageBossPercent < 0) return;
    const minigame::Box& boss = s.stageBossBox;
    s.scene.bar(boss.x, boss.y - kBossBarGap - kBossBarH, boss.w, kBossBarH, s.stageBossPercent, Color::Red, Color::DarkGray, Color::Black);
}

// The actors of the stage as handed over by showStage(), with sky and ground here if there is no backdrop, the shots over them and the
// HUD on top.
void buildStage(State& s) {
    using luxel::Color;
    s.scene.begin(Color::LightBlue, s.nowMs);
    if (s.stagePlain) {
        const int ground = s.stageGroundY < 0 ? 0 : (s.stageGroundY > panel::kHeight ? panel::kHeight : s.stageGroundY);
        s.scene.rect(0, ground, panel::kWidth, panel::kHeight - ground, Color::None, Color::Brown);
    }
    s.actors.build(s.scene);
    buildBossBar(s);
    buildShots(s);
    if (s.stageMaxHearts > 0 || s.stageTimePercent >= 0) luxel::buildHud(s.scene, s.stageHearts, s.stageMaxHearts, s.stageTimePercent);
    buildBombs(s);
}

// Time until the next picture of the result screen.
uint32_t resultWaitMs(const State& s) {
    const uint32_t shown = s.nowMs - s.resultStartMs;
    return shown < kResultPopMs ? kResultStepMs : kResultTwinkleMs - shown % kResultTwinkleMs;
}

void buildScene(State& s) {
    using luxel::Color;
    switch (s.view) {
        case View::EggSelect: buildEggSelect(s); break;
        case View::Ring: buildRing(s); break;
        case View::Status: buildStatus(s); break;
        case View::Reset: buildReset(s); break;
        case View::Room: buildRoom(s); break;
        case View::GameStage: buildStage(s); return;  // no debug text on the minigame screens
        case View::Splash:
            s.scene.begin(Color::Black, s.nowMs);
            luxel::buildSplash(s.scene, s.splashName);
            return;
        case View::Result:
            s.scene.begin(Color::Black, s.nowMs);
            luxel::buildResult(s.scene, s.resultStars, s.nowMs - s.resultStartMs);
            return;
    }
    addDebugText(s);
}

// What a flat picture ID looks like in the library: life stage, state, and, for pictures the library has
// no counterpart for, a placeholder label (text near the pet, shown until the graphics developer
// delivers the real picture).
struct Look {
    luxel::LifeStage stage;
    luxel::PetState state;
    const char* label;
    luxel::Color labelBg;
};

luxel::LifeStage toLibrary(ImageStage stage) {
    switch (stage) {
        case ImageStage::Baby: return luxel::LifeStage::Baby;
        case ImageStage::Child: return luxel::LifeStage::Child;
        case ImageStage::Teen: return luxel::LifeStage::Teen;
        case ImageStage::Adult: return luxel::LifeStage::Adult;
        case ImageStage::Grand: return luxel::LifeStage::Senior;
    }
    return luxel::LifeStage::Adult;
}

Species toSpecies(ImageSpecies species) {
    switch (species) {
        case ImageSpecies::Cat: return Species::Cat;
        case ImageSpecies::Dog: return Species::Dog;
        case ImageSpecies::Owl: return Species::Owl;
    }
    return Species::Cat;
}

Look lookOf(ImageId id) {
    using luxel::Color;
    using luxel::LifeStage;
    using luxel::PetState;
    switch (imageKind(id)) {
        case ImageKind::Egg: return {LifeStage::Egg, PetState::Lying, nullptr, Color::Black};  // lies and wobbles
        // The hatching animation (3 phases, once): it starts from the beginning when the state changes to it.
        case ImageKind::EggHatch: return {LifeStage::Egg, PetState::Hatching, nullptr, Color::Black};
        case ImageKind::Icon:  // not pet pictures: showPetImage() rejects them before this point
        case ImageKind::Menu: break;
        case ImageKind::Angel: return {LifeStage::Senior, PetState::Angel, nullptr, Color::Black};
        case ImageKind::Ghost: return {LifeStage::Senior, PetState::Ghost, nullptr, Color::Black};
        case ImageKind::Living: break;
    }
    Look look{toLibrary(imageStage(id)), PetState::Normal, nullptr, Color::Black};
    switch (imageState(id)) {
        case ImageState::Normal: break;
        case ImageState::Tired: look.state = PetState::Tired; break;
        case ImageState::Hungry: look.state = PetState::Hungry; break;
        case ImageState::Sick: look.state = PetState::Sick; break;
        case ImageState::Bored: look.state = PetState::Bored; break;
        case ImageState::Dirty: look.state = PetState::Dirty; break;
        case ImageState::Sleeping: look.state = PetState::Sleeping; break;
        case ImageState::Eating: look.state = PetState::Eating; break;
        case ImageState::Bath: look.state = PetState::Bathing; break;
        case ImageState::Medicine: look.state = PetState::TakingPill; break;
        case ImageState::Refuse: look.state = PetState::HeadShake; break;
        case ImageState::Evolution: look.state = PetState::Evolving; break;
        case ImageState::Happy: look.state = PetState::Happy; break;
    }
    return look;
}

// ---- Rooms and the walks between them ----------------------------------------------------------

luxel::Facing toLibrary(Facing facing) { return facing == Facing::Left ? luxel::Facing::Left : luxel::Facing::Right; }

// Whether a picture of the pet is one in which it can walk (not an egg, no hatching, evolution, angel, ghost).
bool lookWalks(const Look& look) {
    if (look.stage == luxel::LifeStage::Egg) return false;
    switch (look.state) {
        case luxel::PetState::Hatching:
        case luxel::PetState::Evolving:
        case luxel::PetState::Dead:
        case luxel::PetState::Ascending:
        case luxel::PetState::Angel:
        case luxel::PetState::Ghost: return false;
        default: return true;
    }
}

bool canWalk(const State& s) {
    if (!s.hasPet) return false;
    return lookWalks(Look{s.pet.stage(), s.pet.state(), nullptr, luxel::Color::Black});
}

// Takes on a picture of the pet: stage and state (an unchanged value is not restarted), label, effects.
void applyLook(State& s, ImageId id) {
    const Look look = lookOf(id);
    s.label = look.label;
    s.labelBg = look.labelBg;
    // Stage first (it rebuilds the pet), then the state.
    const luxel::PetState before = s.pet.state();
    s.pet.setStage(look.stage);
    if (s.pet.state() != look.state) s.pet.setState(look.state);
    refreshEmitter(s);
    if (!s.petOut) burstOnChange(s, before, look.state);
}

// The food of the eating and hungry pictures: cake, or the meal of the species.
luxel::Food foodOf(const State& s) {
    if (s.food == Food::Cake) return luxel::Food::Cake;
    if (s.species == Species::Dog) return luxel::Food::Bone;
    return s.species == Species::Owl ? luxel::Food::OwlFish : luxel::Food::Fish;
}

// The pet stands in its room: facing and animation as asked for, and the picture it was asked to show.
void endWalk(State& s) {
    s.trip = Trip::None;
    s.tripBraking = false;
    s.tripOffset = 0;
    s.pet.setFacing(toLibrary(s.facing));
    s.pet.setAnimation(s.walking ? luxel::AnimationId::Walk : luxel::AnimationId::Idle);
    if (s.hasImage) {
        applyLook(s, s.lastImage);
    } else {
        refreshEmitter(s);
    }
}

// The pet is in the wanted room at once, without a walk.
void snapRoom(State& s) {
    const bool walking = s.trip != Trip::None;
    setDrawnRoom(s, s.destRoom);
    if (walking) {
        endWalk(s);
    } else {
        refreshEmitter(s);
    }
}

// Brings the pet and the room back to the home room (a new pet, the egg screen).
void resetRoom(State& s) {
    s.destRoom = Room::Home;
    setDrawnRoom(s, Room::Home);
    s.trip = Trip::None;
    s.tripBraking = false;
    s.tripOffset = 0;
    s.petOut = s.doorAway;
}

// Turns the pet in the walking direction (tripDir) and lets it walk. The speed is in grid pixels of the pet (a pixel of the 25 x 20 grid is
// kDetail * scale screen pixels).
void walk(State& s, const Placement& p) {
    s.pet.setFacing(s.tripDir > 0 ? luxel::Facing::Right : luxel::Facing::Left);
    s.pet.setMovementSpeed(static_cast<luxel::fx>(kTripSpeedPx * 256 / (luxel::PetCanvas::kDetail * p.scale)));
    s.tripGround0 = static_cast<uint32_t>(s.pet.groundOffset());
}

void startLeave(State& s) {
    const Placement p = placementOf(s.pet);
    if (p.scale <= 0) {
        snapRoom(s);
        return;
    }
    s.tripDir = static_cast<int>(s.destRoom) > static_cast<int>(s.room) ? 1 : -1;
    s.trip = Trip::Leave;
    s.tripBraking = false;
    s.tripAccelPx = -1;
    s.tripMs = 0;
    s.tripOffset = 0;
    s.tripOffset0 = 0;
    walk(s, p);
}

// Out of the door (to the right) or in again (to the left, starting hidden behind the jamb).
void startDoor(State& s) {
    const Placement p = placementOf(s.pet);
    if (p.scale <= 0) {
        s.petOut = s.doorAway;
        return;
    }
    s.tripDir = s.doorAway ? 1 : -1;
    s.trip = s.doorAway ? Trip::DoorOut : Trip::DoorIn;
    s.tripBraking = false;
    s.tripAccelPx = -1;
    s.tripMs = 0;
    s.tripOffset = s.doorAway ? 0 : kDoorInnerRight + p.b.w * doorScale(p) / 2 - (kBoxX + kBoxW / 2);
    s.tripOffset0 = s.tripOffset;
    walk(s, p);
    refreshEmitter(s);
}

void startEnter(State& s, const Placement& p) {
    setDrawnRoom(s, s.destRoom);
    s.trip = Trip::Enter;
    s.tripBraking = false;
    // The pet starts just outside the edge it comes in at.
    s.tripOffset0 = s.tripDir > 0 ? -(p.x + (p.b.x + p.b.w) * p.scale) : panel::kWidth - (p.x + p.b.x * p.scale);
    s.tripOffset = s.tripOffset0;
    s.tripGround0 = static_cast<uint32_t>(s.pet.groundOffset());
    refreshEmitter(s);
}

// On the way out of or into the home: the pet moves by the distance of this step (the size changes on the way).
void advanceDoor(State& s, const Placement& p) {
    const uint32_t ground = static_cast<uint32_t>(s.pet.groundOffset());
    const int scale = doorPlacement(p, s.tripOffset).scale;
    const int32_t step = static_cast<int32_t>(ground - s.tripGround0) * (luxel::PetCanvas::kDetail * scale) / 256;
    if (step != 0) {
        s.tripOffset += step;
        s.tripGround0 = ground;
    }
    if (s.trip == Trip::DoorOut) {
        if (doorPlacement(p, s.tripOffset).left >= kDoorInnerRight) {
            s.petOut = true;
            endWalk(s);
        }
        return;
    }
    // Way back: brake so that the pet comes to rest at its place.
    if (s.tripAccelPx < 0 && static_cast<int64_t>(s.pet.movementSpeed()) * 100 >= static_cast<int64_t>(s.pet.animator().targetSpeed()) * 95) {
        s.tripAccelPx = (s.tripOffset0 - s.tripOffset) * p.scale / doorScale(p);
    }
    const int accel = s.tripAccelPx >= 0 ? s.tripAccelPx : kDefaultAccelPx;
    if (!s.tripBraking && s.tripOffset <= accel * kBrakeMarginPercent / 100) {
        s.pet.setMovementSpeed(0);
        s.tripBraking = true;
    }
    if (s.tripOffset < 0) s.tripOffset = 0;
    if (s.tripBraking && s.pet.movementSpeed() == 0) {
        s.petOut = false;
        endWalk(s);
    }
}

// Moves the pet along: its place follows the distance the legs have covered, so the paws do not slide.
void advanceTrip(State& s, uint32_t dtMs) {
    const Placement p = placementOf(s.pet);
    s.tripMs += dtMs;
    if (p.scale <= 0 || s.tripMs > kTripTimeoutMs) {
        if (doorWalk(s)) s.petOut = s.doorAway;
        snapRoom(s);
        return;
    }
    if (doorWalk(s)) {
        advanceDoor(s, p);
        return;
    }
    const int32_t covered = static_cast<int32_t>(static_cast<uint32_t>(s.pet.groundOffset()) - s.tripGround0);  // Q8.8 grid pixels, signed
    s.tripOffset = s.tripOffset0 + covered * (luxel::PetCanvas::kDetail * p.scale) / 256;
    const int left = p.x + p.b.x * p.scale + s.tripOffset;
    const int right = left + p.b.w * p.scale;
    if (s.trip == Trip::Leave) {
        if (s.tripAccelPx < 0 && static_cast<int64_t>(s.pet.movementSpeed()) * 100 >= static_cast<int64_t>(s.pet.animator().targetSpeed()) * 95) {
            s.tripAccelPx = s.tripOffset < 0 ? -s.tripOffset : s.tripOffset;
        }
        if (s.tripDir > 0 ? left >= panel::kWidth : right <= 0) startEnter(s, p);
        return;
    }
    // Enter: brake so that the pet comes to rest at its place.
    const int remaining = s.tripDir > 0 ? -s.tripOffset : s.tripOffset;  // pixels still to go (negative: past its place)
    const int accel = s.tripAccelPx >= 0 ? s.tripAccelPx : kDefaultAccelPx;
    if (!s.tripBraking && remaining <= accel * kBrakeMarginPercent / 100) {
        s.pet.setMovementSpeed(0);
        s.tripBraking = true;
    }
    if (remaining < 0) s.tripOffset = 0;
    if (s.tripBraking && s.pet.movementSpeed() == 0) endWalk(s);
}

// Shows an entry of a menu (title: headline or nullptr).
void openRing(State& s, ImageId entry, const char* title) {
    s.view = View::Ring;
    s.menuEntry = entry;
    s.menuTitle = title;
    s.lockDots = -1;
    refreshEmitter(s);
}

// Copies at most maxChars characters (UTF-8 aware: a character starts at every byte that is not a continuation byte) into dst of size
// bytes. Returns true if anything was copied.
bool copyText(char* dst, int size, int maxChars, const char* utf8) {
    int bytes = 0;
    if (utf8 != nullptr) {
        int chars = 0;
        for (; utf8[bytes] != '\0'; ++bytes) {
            if ((static_cast<uint8_t>(utf8[bytes]) & 0xC0) != 0x80 && ++chars > maxChars) break;
        }
        if (bytes > size - 1) bytes = size - 1;
        for (int i = 0; i < bytes; ++i) dst[i] = utf8[i];
    }
    dst[bytes] = '\0';
    return bytes > 0;
}

}  // namespace

void init(luxel::SceneOutput& output) {
    g_state.output = &output;
    luxel::DisplayProfile profile;
    profile.midtone = static_cast<int8_t>(kProfileMidtone);
    profile.saturation = static_cast<uint8_t>(kProfileSaturation);
    g_state.scene.setDisplayProfile(profile);
    invalidate();
}

void invalidate() {
    g_state.scene.invalidate();
    g_state.changed = true;
}

bool tick(uint32_t dtMs) {
    State& s = g_state;
    if (s.output == nullptr) return false;
    s.nowMs += dtMs;
    if (isGameView(s.view)) {  // the whole time goes to the game: pet, walks and effects stand still
        if (s.view == View::GameStage) s.actors.update(dtMs);
        buildScene(s);
        s.changed = false;
        return s.scene.draw(*s.output);
    }
    // A pet that comes back through the door comes in first and goes on to another room after that.
    const bool comingIn = s.petOut && !s.doorAway && s.room == Room::Home && canWalk(s);
    if (s.trip == Trip::None && s.room != s.destRoom && !comingIn) {  // setRoom(): the pet walks to the new room, if it can
        if (canWalk(s) && !s.petOut) {
            startLeave(s);
        } else {
            snapRoom(s);
        }
    }
    if (s.trip == Trip::None && s.petOut != s.doorAway) {  // setDoorNote(): through the door, in the home room
        if (canWalk(s) && s.room == Room::Home) {
            startDoor(s);
        } else {
            s.petOut = s.doorAway;
            refreshEmitter(s);
        }
    }
    if (s.hasPet) s.pet.update(dtMs);
    refreshHealing(s);
    s.fx.update(dtMs);
    if (s.trip != Trip::None) advanceTrip(s, dtMs);
    buildScene(s);
    s.changed = false;
    return s.scene.draw(*s.output);
}

// Right after tick(): the scene knows when its animations change next; a set/show call since then means "now".
uint32_t nextTickMs() {
    const State& s = g_state;
    if (s.output == nullptr || s.changed) return 0;
    if (s.view == View::GameStage) return kStageTickMs;
    if (s.view == View::Result) return resultWaitMs(s);
    if (s.view == View::Splash) return kMaxTickGapMs;  // a still picture; pending walks wait
    uint32_t ms = s.scene.nextChangeMs();
    if (ms > kMaxTickGapMs) ms = kMaxTickGapMs;
    if (inTransit() && ms > kTripTickMs) ms = kTripTickMs;  // the pet moves across the screen
    return ms;
}

bool setPet(Species species, uint32_t seed) {
    g_state.changed = true;
    State& s = g_state;
    if (s.hasPet && s.species == species && s.seed == seed) return true;
    s.pet.generate(toLibrary(species), seed);
    // Restart the animation so that the new pet uses its own walking speed.
    s.pet.setAnimation(luxel::AnimationId::Idle, 0);
    if (s.walking) s.pet.setAnimation(luxel::AnimationId::Walk, 0);
    s.species = species;
    s.seed = seed;
    s.hasPet = true;
    s.pet.setFood(foodOf(s));
    resetRoom(s);
    refreshEmitter(s);
    return true;
}

bool setPetState(PetState state) {
    g_state.changed = true;
    if (state != PetState::Idle && state != PetState::Walking) return false;
    State& s = g_state;
    const bool walking = state == PetState::Walking;
    if (walking != s.walking) {
        s.walking = walking;
        if (s.trip == Trip::None) s.pet.setAnimation(walking ? luxel::AnimationId::Walk : luxel::AnimationId::Idle);  // a walk between rooms goes on
    }
    return true;
}

bool setFacing(Facing facing) {
    g_state.changed = true;
    g_state.facing = facing;
    if (g_state.trip == Trip::None) g_state.pet.setFacing(toLibrary(facing));  // a walk between rooms has its own direction
    return true;
}

bool setLamp(bool on) {
    g_state.changed = true;
    g_state.lampOn = on;
    return true;
}

// The room has space for two heaps. With more, two are shown and the request is reported as
// not (fully) shown (false).
bool setPoo(uint8_t count, uint8_t harmful) {
    g_state.changed = true;
    g_state.poo = count < kMaxPooShown ? count : kMaxPooShown;
    g_state.pooHarmful = harmful < g_state.poo ? harmful : g_state.poo;
    return count <= kMaxPooShown;
}

// At night the window shows the moon and up to kMaxStars stars; more stars are not shown (the
// request still counts as shown).
bool setSky(Sky sky, uint16_t stars) {
    g_state.changed = true;
    g_state.sky = sky;
    g_state.stars = stars < kMaxStars ? stars : kMaxStars;
    refreshEmitter(g_state);
    return true;
}

bool setRoom(Room room) {
    State& s = g_state;
    s.changed = true;
    if (static_cast<uint8_t>(room) > static_cast<uint8_t>(Room::Sickroom)) return false;
    s.destRoom = room;
    if (!s.hasPet && s.trip == Trip::None) snapRoom(s);  // nobody to walk
    return true;
}

Room room() { return g_state.room; }

bool showsPoo(Room room) { return room == Room::Home || room == Room::Sickroom; }

bool setHealing(bool on) {
    State& s = g_state;
    if (s.healing != on) {
        s.healing = on;
        s.changed = true;
    }
    return true;
}

bool inTransit() { return g_state.trip != Trip::None || g_state.room != g_state.destRoom || g_state.petOut != g_state.doorAway; }

void finishWalk() {
    State& s = g_state;
    if (!inTransit()) return;
    s.changed = true;
    s.petOut = s.doorAway;
    snapRoom(s);
}

bool setFood(Food food) {
    State& s = g_state;
    s.changed = true;
    s.food = food;
    s.pet.setFood(foodOf(s));
    return true;
}

bool petImageDone() {
    const State& s = g_state;
    if (!s.hasPet || !s.hasImage || s.trip != Trip::None) return false;
    const Look look = lookOf(s.lastImage);
    if (luxel::stateDef(look.state).loop) return true;
    return s.pet.state() == look.state && s.pet.stateFinished();
}

bool showEgg(Species species, EggPhase phase) {
    g_state.changed = true;
    State& s = g_state;
    if (phase != EggPhase::Select || !s.hasPet || s.species != species) return false;
    s.view = View::EggSelect;
    s.lockDots = -1;
    s.label = nullptr;
    s.eggName = eggNameOf(species);
    resetRoom(s);
    refreshEmitter(s);
    s.pet.setStage(luxel::LifeStage::Egg);
    if (s.pet.state() != luxel::PetState::Normal) s.pet.setState(luxel::PetState::Normal);  // the egg stands
    return true;
}

bool showPetImage(ImageId id) {
    g_state.changed = true;
    State& s = g_state;
    if (!isPetImage(id) || !s.hasPet || toSpecies(imageSpecies(id)) != s.species) return false;
    s.view = View::Room;
    s.lockDots = -1;
    s.lastImage = id;
    s.hasImage = true;
    if (s.trip == Trip::None) {
        applyLook(s, id);
    } else if (!lookWalks(lookOf(id))) {
        snapRoom(s);  // an egg, ghost, ... does not walk: the room changes at once and the picture is shown
    }  // else: the pet walks on and takes on the picture when it has arrived (endWalk)
    return true;
}

bool showActionMenu(ImageId entry) {
    g_state.changed = true;
    State& s = g_state;
    if (entry < ImageId::MENU_PLAY || entry > ImageId::MENU_BACK) return false;
    openRing(s, entry, nullptr);
    return true;
}

bool showStatus(const StatusView& view) {
    g_state.changed = true;
    State& s = g_state;
    s.view = View::Status;
    s.lockDots = -1;
    refreshEmitter(s);
    s.status = view;
    return true;
}

// The symbol belongs to the room: it is drawn there only, and it stays until showSymbol(Symbol::None).
bool showSymbol(Symbol symbol) {
    g_state.changed = true;
    g_state.symbol = symbol;
    return true;
}

bool showScreen(Screen screen) {
    g_state.changed = true;
    if (screen != Screen::Room && screen != Screen::Reset) return false;  // New, ComingSoon: not supported yet
    g_state.view = screen == Screen::Room ? View::Room : View::Reset;
    g_state.lockDots = -1;
    refreshEmitter(g_state);
    return true;
}

bool setResetProgress(ResetPhase phase, uint8_t percent) {
    State& s = g_state;
    s.changed = true;
    s.resetPhase = phase;
    s.resetPercent = percent > 100 ? 100 : percent;
    return true;
}

// The actors go straight to the library (it keeps the list of the frame until the next one), so no copy of the stage is held here.
bool showStage(const minigame::Stage& stage) {
    State& s = g_state;
    s.changed = true;
    if (s.view != View::GameStage) {
        enterGameView(s, View::GameStage);
        s.actors.clear();  // a new run: no animation state of an earlier one; clear() also turns the boxes off
        s.actors.setShowBoxes(s.stageBoxes);
    }
    const char* backdrop = minigame::nameOf(stage.backdrop);
    s.stagePlain = backdrop == nullptr;
    s.stageGroundY = stage.groundY;
    s.stageHearts = stage.hearts;
    s.stageMaxHearts = stage.maxHearts;
    s.stageTimePercent = stage.timePercent;
    s.stageBombs = stage.bombs;
    s.stageMaxBombs = stage.maxBombs;
    s.stageShotCount = stage.shotCount < minigame::Stage::kMaxShots ? stage.shotCount : minigame::Stage::kMaxShots;
    for (uint8_t i = 0; i < s.stageShotCount; ++i) s.stageShots[i] = stage.shots[i];
    s.actors.begin(backdrop, stage.scroll, stage.groundY);
    s.stageBossPercent = -1;
    const uint8_t count = stage.count < minigame::Stage::kMaxActors ? stage.count : minigame::Stage::kMaxActors;
    for (uint8_t i = 0; i < count; ++i) {
        const minigame::Actor& a = stage.actors[i];
        if (a.thing == minigame::Thing::Boss) {
            s.stageBossPercent = stage.bossPercent;
            s.stageBossBox = a.box;
        }
        s.actors.set(a.id, minigame::nameOf(a.thing), minigame::nameOf(a.action), a.progress, a.flags,
                     luxel::SceneRect{a.box.x, a.box.y, a.box.w, a.box.h});
    }
    return true;
}

bool showSplash(const char* name) {
    State& s = g_state;
    s.changed = true;
    s.splashName = name;
    if (s.view != View::Splash) enterGameView(s, View::Splash);
    return true;
}

bool showStars(uint8_t stars) {
    State& s = g_state;
    if (s.view == View::Result && s.resultStars == stars) return true;  // goes on
    s.changed = true;
    enterGameView(s, View::Result);
    s.resultStars = stars;
    s.resultStartMs = s.nowMs;
    return true;
}

void setStageBoxes(bool on) {
    State& s = g_state;
    s.changed = true;
    s.stageBoxes = on;
    s.actors.setShowBoxes(on);
}

bool setDifficulty(Difficulty difficulty) {
    g_state.changed = true;
    g_state.difficulty = difficulty;
    return true;
}

bool showText(const char* utf8) {
    g_state.changed = true;
    g_state.hasDebug = copyText(g_state.debug, kDebugBytes, kDebugMaxChars, utf8);
    return true;
}

bool showInfoBox(const char* utf8) {
    g_state.changed = true;
    g_state.hasInfo = copyText(g_state.info, kBoxTextBytes, kBoxTextChars, utf8);
    return true;
}

bool setDoorNote(bool shown) {
    State& s = g_state;
    s.changed = true;
    s.doorAway = shown;
    if (!shown) s.lockDots = -1;
    if (!s.hasPet) s.petOut = shown;  // nobody to walk
    return true;
}

bool showMenu(Menu menu, uint8_t cursor) {
    State& s = g_state;
    s.changed = true;
    switch (menu) {
        case Menu::Food: {
            if (cursor > 2) return false;
            const ImageId meal = s.species == Species::Dog   ? ImageId::MENU_FOOD_BONE
                                 : s.species == Species::Owl ? ImageId::MENU_FOOD_FISH_OWL
                                                             : ImageId::MENU_FOOD_FISH;
            openRing(s, cursor == 0 ? meal : (cursor == 1 ? ImageId::MENU_FOOD_CAKE : ImageId::MENU_BACK), nullptr);
            return true;
        }
        case Menu::Confirm:
            if (cursor > 1) return false;
            openRing(s, cursor == 0 ? ImageId::MENU_CONFIRM_NO : ImageId::MENU_CONFIRM_YES, kConfirmTitle);
            return true;
        case Menu::Lock:
            if (cursor > kDotCount) return false;
            s.view = View::Room;
            s.lockDots = static_cast<int8_t>(cursor);
            refreshEmitter(s);
            return true;
        case Menu::Difficulty:
            if (cursor > 4) return false;  // 0..3 the grades, 4 back
            openRing(s, cursor == 4 ? ImageId::MENU_BACK : imageOf(static_cast<Difficulty>(cursor)), nullptr);
            return true;
        case Menu::None: break;
    }
    return false;
}

// ---- Not supported by the library yet ------------------------------------------------------

bool setStage(Stage) { return false; }
bool showAngel(Species, AngelPhase) { return false; }

}  // namespace visu
