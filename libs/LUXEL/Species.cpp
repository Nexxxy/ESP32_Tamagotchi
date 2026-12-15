// LUXEL - species tables (see LUXEL/Species.h). New species: add another entry
// (same family = same blueprint, only different numbers), append the id at the end of
// Types.h and register it in speciesDef(). Dog, cat, rabbit and fox share anatomy,
// skeleton, rasterization and animation; they differ only here.

#include "LUXEL/Species.h"

namespace luxel {

namespace {

// Mask helpers (more readable than chained bitOf expressions).
constexpr uint8_t ears(EarShape a) {
    return bitOf(a);
}
constexpr uint8_t ears(EarShape a, EarShape b) {
    return static_cast<uint8_t>(bitOf(a) | bitOf(b));
}

// Hundredths -> Q8.8 (speeds in leg lengths/s: LS(160) = 1.6 L/s).
constexpr int16_t LS(int hundredths) {
    return static_cast<int16_t>(hundredths * 256 / 100);
}

// Gait missing (periodMs[0] = 0).
constexpr GaitDef kNoGait = {{0, 0}, {0, 0}, {0, 0, 0, 0}, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 64, {{0, 0, 0}, {0, 0, 0}}};

// Leg order of the phases: far hind, near hind, far fore, near fore. Step in the
// lateral-sequence pattern of quadrupeds: near hind 0, near fore 1/4, far hind
// 1/2, far fore 3/4.

// Dog: roundish body, relatively large head, short to medium snout, floppy,
// erect or button ears, mobile tail, four legs. The limits are chosen so that
// every combination remains readable as a dog (head never tiny, legs never stilts).
// The shape factors (shape) are those of the blueprint from part A. Size and proportions
// vary widely (small compact dogs with a relatively large head up to large, elongated,
// long-legged dogs): overall scale from bodySize, wide ranges for body, legs, head.
constexpr SpeciesDef kDog = {
    SpeciesId::Dog,
    "dog",
    SkeletonFamily::Quadruped,
    // bodyShape, bodySize, bodyLength, headSize, earLength, tailLength, legLength,
    // patternDensity, personality, temperament
    {0, 255},
    {0, 255},
    {0, 255},
    {0, 255},
    {0, 255},
    {0, 255},
    {0, 255},
    {0, 255},
    {0, 255},
    {0, 255},
    // Masks: ears, tail, snout, eyes, pattern (all shapes from part A).
    static_cast<uint8_t>(bitOf(EarShape::Floppy) | bitOf(EarShape::Erect) | bitOf(EarShape::Button)),
    static_cast<uint8_t>(bitOf(TailShape::Up) | bitOf(TailShape::Curled) | bitOf(TailShape::Down) | bitOf(TailShape::Stub)),
    static_cast<uint8_t>(bitOf(SnoutShape::Short) | bitOf(SnoutShape::Medium) | bitOf(SnoutShape::Long)),
    static_cast<uint8_t>(bitOf(EyeShape::Round) | bitOf(EyeShape::Dot) | bitOf(EyeShape::Tall) | bitOf(EyeShape::Happy)),
    static_cast<uint8_t>(bitOf(FurPattern::Solid) | bitOf(FurPattern::Bicolor) | bitOf(FurPattern::Spots) | bitOf(FurPattern::Patches) |
                         bitOf(FurPattern::Saddle)),
    // Weights: ears, tail, snout, eyes, pattern
    {{45, 35, 20, 0}, {35, 25, 20, 20, 0, 0}, {25, 50, 25}, {50, 20, 15, 15, 0}, {22, 30, 12, 20, 16, 0, 0}},
    // Coat colors
    10,
    {
        {52, 50, 62},     // 0 black (slightly lightened, otherwise outlines vanish)
        {74, 48, 34},     // 1 dark brown
        {116, 72, 44},    // 2 chocolate brown
        {182, 94, 46},    // 3 red
        {216, 160, 78},   // 4 golden
        {200, 162, 114},  // 5 fawn
        {238, 218, 178},  // 6 cream
        {244, 240, 232},  // 7 white
        {124, 130, 144},  // 8 gray/blue
        {188, 124, 70},   // 9 tan
    },
    {14, 6, 8, 9, 12, 8, 12, 13, 9, 9},
    {14, 6, 8, 9, 12, 8, 12, 13, 9, 9},  // secondary same as primary
    // Eye colors
    5,
    {
        {58, 34, 22},    // dark brown
        {104, 62, 30},   // brown
        {184, 124, 40},  // amber
        {92, 156, 214},  // blue
        {26, 20, 24},    // black
    },
    {14, 10, 5, 3, 6},
    // Minimum contrast primary/secondary
    64,
    // Nose light/dark, tongue from temperament 176
    {{34, 26, 30}, {12, 8, 12}},
    176,
    // Proportions (Q8.8)
    {
        {T(42), T(66)},                                                    // bodyRx
        {T(25), T(31)},                                                    // bodyRy
        {T(32), T(40)},                                                    // headR
        {T(17), T(38)},                                                    // legLen
        {T(8), T(10)},                                                     // legR
        {{T(24), T(36)}, {T(15), T(25)}, {T(12), T(17)}, {T(40), T(50)}},  // earLen per ear shape
        {T(26), T(46)},                                                    // tailLen
        {T(10), T(7)},                                                     // tailR base, tip
        {{T(11), T(14)}, {T(15), T(19)}, {T(20), T(25)}},                  // snoutRx per snout shape
        {T(13), T(17)},                                                    // snoutRy
        {222, 255},                                                        // slimToRound
        {P(66), 256},                                                      // sizeScale: small .. sturdy
        P(20),                                                             // smallHead
        P(40),                                                             // smallLegs
        // Shape factors: hip, chest, head x/y, head ellipse, neck, snout, eye, ear
        // (shift, width), legs (attachment hind/fore, front legs), paws,
        // reserves when fitting (top, sideways, tail lower edge)
        {P(84), P(12), P(34), P(30),  P(80),  P(62), P(104), P(96), P(56),  P(30),  P(60), P(30), P(26),      P(22),
         0,     0,     256,   P(140), P(108), 256,   P(30),  P(30), P(120), P(120), T(6),  0,     kFxOne / 8, 0},
    },
    // Idle animation
    {
        {2300, 3100},                    // breathPeriodMs
        T(4),                            // breathGrow
        T(6),                            // breathLift (1 px stroke only at the peak of deeper breaths)
        40,                              // breathJitter
        {760, 420},                      // wagPeriodMs
        {10, 22},                        // wagAmp
        44,                              // wagLag
        {256, 170, 160, 220, 200, 200},  // tailShapeAmp: up, curled, hanging, stub, (J, flat)
        {2500, 7000},                    // wagBurstMs
        {2400, 6200},                    // blinkMs
        50,                              // doubleBlink
        {3500, 9000},                    // earTwitchMs
        18,                              // earTwitchAmp
        {3000, 8000},                    // headEventMs
        6,                               // headTurnAmp
        5300,                            // headSwayMs
        10,                              // headSwayAmp16
        {9000, 20000},                   // postureMs
        1,                               // postureTilt
        {30, 28, 24, 18},                // headEventWeights: raise, sniff, look around, prick up
        {4000, 9000},                    // noseTwitchMs (no effect, stroke 0)
        0,                               // noseTwitchAmp
    },
    // Locomotion: step with pronounced head nodding and slight bobbing; running as
    // gallop (hind legs, then fore legs, short flight phase, body pitches), tail stretches
    // backward, ears fly back slightly.
    {
        {
            // Walk
            {{900, 460}, {160, 160}, {128, 0, 192, 64}, 80, 44, LS(160), T(4), 0, 8, 0, 20, 32, 96, 0, 32, 0, 200, 0, 0, 64, {{0, 0, 0}, {0, 0, 0}}},
            // Run: gallop
            {{600, 330}, {92, 92}, {26, 0, 141, 115},     116, 60, LS(500), T(5), 40, 40, 200, 24, 64, 160, -48, 40, 64, 64, 96,
             T(10),      64,       {{0, 0, 0}, {0, 0, 0}}},
            kNoGait,
        },
        static_cast<uint8_t>(GaitId::Run),
        LS(240),   // fastUp
        LS(190),   // fastDown
        LS(1500),  // accel
    },
};

// Cat: slim body, small round head, short small snout, triangular
// erect ears, long thin tail (mostly J-shaped or up), slender legs. Eyes with
// slit pupil or large and round. Calm, deep breathing, slow tail swinging
// with a pronounced wave, frequent ear twitching, rare blinking.
constexpr SpeciesDef kCat = {
    SpeciesId::Cat,
    "cat",
    SkeletonFamily::Quadruped,
    {0, 255},  // bodyShape
    {0, 255},  // bodySize
    {0, 255},  // bodyLength
    {0, 255},  // headSize
    {0, 255},  // earLength
    {0, 255},  // tailLength
    {0, 255},  // legLength
    {0, 255},  // patternDensity
    {0, 255},  // personality
    {0, 200},  // temperament (no hyperactive cats)
    ears(EarShape::Erect),
    static_cast<uint8_t>(bitOf(TailShape::Up) | bitOf(TailShape::Sweep) | bitOf(TailShape::Down)),
    static_cast<uint8_t>(bitOf(SnoutShape::Short)),
    static_cast<uint8_t>(bitOf(EyeShape::Round) | bitOf(EyeShape::Slit)),
    static_cast<uint8_t>(bitOf(FurPattern::Solid) | bitOf(FurPattern::Bicolor) | bitOf(FurPattern::Spots) | bitOf(FurPattern::Patches) |
                         bitOf(FurPattern::Stripes)),
    {{0, 1, 0, 0}, {30, 0, 18, 0, 52, 0}, {1, 0, 0}, {12, 0, 0, 0, 20}, {20, 22, 8, 14, 0, 36, 0}},
    9,
    {
        {46, 44, 54},     // 0 black
        {242, 240, 236},  // 1 white
        {130, 136, 152},  // 2 blue-gray
        {218, 128, 56},   // 3 red (ginger)
        {238, 210, 164},  // 4 cream
        {156, 124, 92},   // 5 brown (tabby base)
        {196, 198, 204},  // 6 silver
        {108, 72, 52},    // 7 chocolate
        {82, 84, 96},     // 8 dark gray
    },
    {10, 12, 10, 14, 8, 12, 8, 6, 8},
    {12, 22, 8, 10, 10, 8, 6, 6, 10},
    5,
    {
        {116, 188, 76},   // green
        {222, 168, 48},   // amber
        {226, 206, 74},   // yellow
        {104, 168, 228},  // blue
        {206, 120, 52},   // copper
    },
    {12, 10, 8, 5, 5},
    64,
    {{206, 122, 130}, {48, 36, 42}},  // nose pink / dark
    0,                                // no tongue
    {
        {T(50), T(62)},                                                    // bodyRx (long)
        {T(18), T(23)},                                                    // bodyRy (slim)
        {T(29), T(33)},                                                    // headR
        {T(26), T(36)},                                                    // legLen
        {T(6), T(7)},                                                      // legR
        {{T(20), T(26)}, {T(22), T(29)}, {T(12), T(16)}, {T(40), T(50)}},  // earLen
        {T(52), T(74)},                                                    // tailLen (long)
        {T(6), T(5)},                                                      // tailR (thin)
        {{T(8), T(10)}, {T(10), T(12)}, {T(12), T(14)}},                   // snoutRx
        {T(8), T(10)},                                                     // snoutRy
        {205, 250},                                                        // slimToRound
        {256, 256},                                                        // sizeScale (no spread)
        0,                                                                 // smallHead
        0,                                                                 // smallLegs
        {P(90), P(8), P(36), P(26),  P(86),  P(58), P(102), P(96), P(52),  P(30),  P(54), P(30), P(24), P(16),
         P(4),  P(2), P(92), P(115), P(100), 256,   P(30),  P(40), P(120), P(130), T(10), T(14), -T(6), kQuadInnerEar},
    },
    {
        {3000, 4000},                    // breathPeriodMs: calm and deep
        T(5),                            // breathGrow
        T(6),                            // breathLift
        30,                              // breathJitter
        {2600, 1300},                    // wagPeriodMs: slow swinging
        {9, 15},                         // wagAmp (long tail: small angle, long travel)
        84,                              // wagLag: pronounced wave along the tail
        {150, 150, 130, 200, 256, 200},  // tailShapeAmp: up and hanging calmer
        {3500, 9000},                    // wagBurstMs
        {3500, 9500},                    // blinkMs: rare
        24,                              // doubleBlink
        {1100, 3800},                    // earTwitchMs: frequent
        28,                              // earTwitchAmp: pronounced
        {2600, 7000},                    // headEventMs
        6,                               // headTurnAmp
        6400,                            // headSwayMs
        8,                               // headSwayAmp16
        {9000, 20000},                   // postureMs
        1,                               // postureTilt
        {26, 18, 30, 26},                // headEventWeights: more looking around and pricking up
        {4000, 9000},                    // noseTwitchMs
        0,                               // noseTwitchAmp
    },
    // Locomotion: deliberate, low step (long stance phase, flat paws, head
    // calm, the slow tail swinging remains); running as bounding gallop (hind legs almost
    // simultaneous, long strides, strong body pitching), tail stretched.
    {
        {
            // Walk
            {{1100, 540}, {176, 176}, {128, 0, 192, 64}, 96, 30, LS(140), T(1), 0, 0, 0, 0, 0, 255, 0, 16, 0, 255, 0, 0, 64, {{0, 0, 0}, {0, 0, 0}}},
            // Run: bounding gallop
            {{560, 300}, {84, 84}, {10, 0, 128, 143},     144, 64, LS(550), T(4), 40, 32, 220, 0, 0, 230, -32, 32, 64, 0, 128,
             T(10),      64,       {{0, 0, 0}, {0, 0, 0}}},
            kNoGait,
        },
        static_cast<uint8_t>(GaitId::Run),
        LS(250),   // fastUp
        LS(200),   // fastDown
        LS(1600),  // accel
    },
};

// Rabbit: compact, round body, hindquarters higher than the shoulder (crouching), large
// thighs with long hind paws, small front legs, short round snout, always long
// ears (upright or hanging as a lop) and always a short fluffy tail. Fast,
// shallow breathing, nose twitching, slow large ears.
constexpr SpeciesDef kRabbit = {
    SpeciesId::Rabbit,
    "rabbit",
    SkeletonFamily::Quadruped,
    {0, 255},  // bodyShape
    {0, 255},  // bodySize
    {0, 255},  // bodyLength
    {0, 255},  // headSize
    {0, 255},  // earLength
    {0, 255},  // tailLength
    {0, 255},  // legLength
    {0, 255},  // patternDensity
    {0, 255},  // personality
    {0, 150},  // temperament (fluffballs mostly calm)
    ears(EarShape::Floppy, EarShape::Long),
    static_cast<uint8_t>(bitOf(TailShape::Stub)),
    static_cast<uint8_t>(bitOf(SnoutShape::Short)),
    static_cast<uint8_t>(bitOf(EyeShape::Round)),
    static_cast<uint8_t>(bitOf(FurPattern::Solid) | bitOf(FurPattern::Bicolor) | bitOf(FurPattern::Patches) | bitOf(FurPattern::Countershade)),
    {{18, 0, 0, 82}, {0, 0, 0, 1, 0, 0}, {1, 0, 0}, {1, 0, 0, 0, 0}, {30, 20, 0, 16, 0, 0, 34}},
    8,
    {
        {150, 114, 80},   // 0 wild colored (agouti)
        {244, 242, 238},  // 1 white
        {52, 50, 58},     // 2 black
        {138, 140, 150},  // 3 gray
        {214, 154, 90},   // 4 reddish yellow
        {236, 216, 180},  // 5 cream
        {110, 76, 56},    // 6 chocolate
        {198, 198, 204},  // 7 light gray
    },
    {16, 12, 8, 10, 10, 8, 8, 8},
    {6, 22, 6, 6, 6, 14, 4, 8},
    4,
    {
        {60, 36, 24},     // dark brown
        {28, 22, 26},     // black
        {112, 132, 172},  // blue-gray
        {196, 64, 86},    // ruby
    },
    {14, 8, 4, 1},
    64,
    {{216, 130, 146}, {168, 100, 116}},  // nose pink
    0,
    {
        {T(44), T(54)},                                                    // bodyRx (compact)
        {T(30), T(36)},                                                    // bodyRy
        {T(29), T(34)},                                                    // headR
        {T(8), T(14)},                                                     // legLen (short)
        {T(7), T(8)},                                                      // legR
        {{T(30), T(40)}, {T(15), T(25)}, {T(12), T(17)}, {T(52), T(66)}},  // earLen: lop, -, -, long
        {T(7), T(11)},                                                     // tailLen (fluffy tail)
        {T(14), T(14)},                                                    // tailR
        {{T(9), T(11)}, {T(10), T(12)}, {T(12), T(14)}},                   // snoutRx
        {T(9), T(11)},                                                     // snoutRy
        {236, 255},                                                        // slimToRound
        {256, 256},                                                        // sizeScale (no spread)
        0,                                                                 // smallHead
        0,                                                                 // smallLegs
        {P(116), P(16),  P(58),  P(30),  P(42),  P(34), P(108),
         P(92),  P(56),  P(30),  P(56),  P(28),  P(24), P(20),
         0,      0,      P(78),  P(240), P(100), P(80), P(110),
         P(30),  P(230), P(110), T(14),  T(4),   -T(4), static_cast<uint8_t>(kQuadPlainEars | kQuadInnerEar)},
    },
    {
        {800, 1200},                     // breathPeriodMs: fast
        T(3),                            // breathGrow: shallow
        T(2),                            // breathLift (never a whole pixel)
        30,                              // breathJitter
        {520, 320},                      // wagPeriodMs: short twitching of the fluffy tail
        {3, 7},                          // wagAmp
        20,                              // wagLag
        {200, 200, 200, 220, 200, 200},  // tailShapeAmp
        {3000, 8000},                    // wagBurstMs
        {4000, 11000},                   // blinkMs: rabbits blink rarely
        20,                              // doubleBlink
        {1600, 5000},                    // earTwitchMs
        12,                              // earTwitchAmp (long ears: small angle, long travel)
        {2600, 6500},                    // headEventMs
        5,                               // headTurnAmp
        4200,                            // headSwayMs
        6,                               // headSwayAmp16
        {8000, 16000},                   // postureMs
        1,                               // postureTilt
        {30, 40, 15, 15},                // headEventWeights: lots of sniffing
        {1200, 3600},                    // noseTwitchMs
        T(10),                           // noseTwitchAmp: 1 px
    },
    // Locomotion: slow lolloping as the step (hind legs almost together, fore legs
    // alternating); fast speed uses the hop (own sequence from the data: crouch with compressed
    // hind legs, stretch, flight as a parabola with ears laid back, landing on the
    // fore legs, body compresses, hind legs swing forward). The flight height is limited
    // per creature by the envelope check (head reserve of the buffer).
    {
        {
            // Walk
            {{1000, 560}, {150, 150}, {8, 0, 150, 128}, 64, 40, LS(120), T(4), 0, 16, 0, 16, 0, 128, 0, 16, 0, 255, 0, 0, 64, {{0, 0, 0}, {0, 0, 0}}},
            kNoGait,
            // Hop
            {{600, 400}, {100, 128}, {0, 6, 200, 206},
             120,        48,         LS(450),
             0,          0,          96,
             141,        0,          0,
             64,         0,          16,
             0,          128,        416,
             T(40),      128,        {{38, 100, T(9)}, {225, 46, T(7)}}},
        },
        static_cast<uint8_t>(GaitId::Hop),
        LS(160),   // fastUp
        LS(120),   // fastDown
        LS(1300),  // accel
    },
};

// Fox: slim, long body, long pointed snout, large triangular ears, large
// bushy tail (thicker than the dog's, light tip with countershading), almost
// black lower legs (kQuadDarkLegs: accent color, hence no tongue). Coloring
// red/orange/rust with a light belly that fades out at chest and throat, also silver-gray or
// almost black.
// Cautious posture (head slightly lower), looks around often.
constexpr SpeciesDef kFox = {
    SpeciesId::Fox,
    "fox",
    SkeletonFamily::Quadruped,
    {0, 255},  // bodyShape
    {0, 255},  // bodySize
    {0, 255},  // bodyLength
    {0, 255},  // headSize
    {0, 255},  // earLength
    {0, 255},  // tailLength
    {0, 255},  // legLength
    {0, 255},  // patternDensity
    {0, 255},  // personality
    {0, 220},  // temperament
    ears(EarShape::Erect),
    static_cast<uint8_t>(bitOf(TailShape::Down) | bitOf(TailShape::Low) | bitOf(TailShape::Sweep)),
    static_cast<uint8_t>(bitOf(SnoutShape::Long)),
    static_cast<uint8_t>(bitOf(EyeShape::Tall) | bitOf(EyeShape::Slit)),
    static_cast<uint8_t>(bitOf(FurPattern::Solid) | bitOf(FurPattern::Countershade)),
    {{0, 1, 0, 0}, {0, 0, 28, 0, 14, 58}, {0, 0, 1}, {0, 0, 10, 0, 16}, {16, 0, 0, 0, 0, 0, 84}},
    8,
    {
        {206, 96, 40},    // 0 red fox
        {226, 130, 52},   // 1 orange
        {158, 70, 38},    // 2 rust
        {150, 152, 162},  // 3 silver-gray
        {64, 60, 68},     // 4 almost black (silver fox)
        {244, 238, 226},  // 5 white (markings only)
        {236, 222, 196},  // 6 cream (markings only)
        {196, 150, 96},   // 7 sand-colored
    },
    {30, 24, 14, 8, 4, 0, 0, 6},
    {0, 0, 0, 0, 0, 40, 30, 0},
    3,
    {
        {214, 150, 40},  // amber
        {190, 120, 44},  // golden brown
        {120, 74, 36},   // brown
    },
    {12, 8, 4},
    48,
    {{30, 22, 26}, {12, 8, 12}},
    0,
    {
        {T(44), T(56)},                                                    // bodyRx
        {T(21), T(26)},                                                    // bodyRy
        {T(28), T(33)},                                                    // headR
        {T(26), T(38)},                                                    // legLen
        {T(6), T(8)},                                                      // legR
        {{T(24), T(36)}, {T(24), T(32)}, {T(12), T(17)}, {T(40), T(50)}},  // earLen: large
        {T(46), T(62)},                                                    // tailLen
        {T(9), T(18)},                                                     // tailR: bushy, thick tip
        {{T(11), T(14)}, {T(15), T(19)}, {T(22), T(27)}},                  // snoutRx: long
        {T(9), T(11)},                                                     // snoutRy: narrow
        {205, 240},                                                        // slimToRound
        {256, 256},                                                        // sizeScale (no spread)
        0,                                                                 // smallHead
        0,                                                                 // smallLegs
        {P(88), P(10), P(40),  P(30),  P(70),  P(52), P(100), P(92), P(50),  P(30),  P(58), P(34), P(24),  P(20),
         P(2),  0,     P(108), P(118), P(100), 256,   P(30),  P(30), P(120), P(120), T(8),  T(16), -T(12), kQuadDarkLegs},
    },
    {
        {2400, 3200},                    // breathPeriodMs
        T(4),                            // breathGrow
        T(5),                            // breathLift
        40,                              // breathJitter
        {1400, 800},                     // wagPeriodMs: calm brush
        {6, 14},                         // wagAmp
        60,                              // wagLag
        {200, 150, 220, 200, 220, 256},  // tailShapeAmp
        {3000, 8000},                    // wagBurstMs
        {2600, 7000},                    // blinkMs
        40,                              // doubleBlink
        {2000, 6000},                    // earTwitchMs
        20,                              // earTwitchAmp
        {1800, 5000},                    // headEventMs: alert
        6,                               // headTurnAmp
        5800,                            // headSwayMs
        10,                              // headSwayAmp16
        {9000, 18000},                   // postureMs
        1,                               // postureTilt
        {20, 22, 36, 22},                // headEventWeights: looks around often
        {4000, 9000},                    // noseTwitchMs
        0,                               // noseTwitchAmp
    },
    // Locomotion: nimble step with a deeply nodding head; running as trot (diagonal
    // leg pairs simultaneously, two short flight phases per cycle), brush calmly stretched.
    {
        {
            // Walk
            {{800, 420}, {150, 150}, {128, 0, 192, 64}, 68, 44, LS(180), T(2), 0, 0, 0, 28, 32, 64, 0, 24, 0, 160, 0, 0, 64, {{0, 0, 0}, {0, 0, 0}}},
            // Run: Trab
            {{560, 330}, {106, 106}, {128, 0, 0, 128},      112, 52, LS(450), T(4), 32, 0, 0, 16, 32, 128, -32, 16, 0, 64, 64,
             0,          64,         {{0, 0, 0}, {0, 0, 0}}},
            kNoGait,
        },
        static_cast<uint8_t>(GaitId::Run),
        LS(220),   // fastUp
        LS(180),   // fastDown
        LS(1500),  // accel
    },
};

// Owl: own bird family (Anatomy.cpp, buildBird). Upright round body, large
// head with a light facial disc and two eyes, beak, feather tufts, wings. Waddles
// when stepping, flutters fast in flat hops (wings beat in flight). Looks around
// often. Secondary colors are consistently light (disc, belly), they are never swapped.
constexpr SpeciesDef kOwl = {
    SpeciesId::Owl,
    "owl",
    SkeletonFamily::Bird,
    {0, 255},  // bodyShape
    {0, 255},  // bodySize
    {0, 255},  // bodyLength
    {0, 255},  // headSize
    {0, 255},  // earLength
    {0, 255},  // tailLength
    {0, 255},  // legLength
    {0, 255},  // patternDensity
    {0, 255},  // personality
    {0, 180},  // temperament
    ears(EarShape::Erect, EarShape::Button),
    static_cast<uint8_t>(bitOf(TailShape::Down) | bitOf(TailShape::Low)),
    static_cast<uint8_t>(bitOf(SnoutShape::Short)),
    static_cast<uint8_t>(bitOf(EyeShape::Round) | bitOf(EyeShape::Slit) | bitOf(EyeShape::Tall) | bitOf(EyeShape::Happy)),
    static_cast<uint8_t>(bitOf(FurPattern::Solid) | bitOf(FurPattern::Spots) | bitOf(FurPattern::Stripes)),
    // Ears (tufts tall/short), tail, beak, eyes, pattern
    {{0, 60, 40, 0}, {0, 0, 1, 0, 0, 1}, {1, 0, 0}, {30, 0, 10, 8, 52}, {30, 0, 32, 0, 0, 38, 0}},
    8,
    {
        {150, 108, 66},   // 0 brown
        {104, 76, 52},    // 1 dark brown
        {146, 142, 140},  // 2 gray
        {188, 128, 68},   // 3 reddish brown
        {232, 230, 226},  // 4 snow white
        {70, 62, 70},     // 5 dark
        {232, 214, 176},  // 6 cream (light)
        {248, 240, 224},  // 7 light beige
    },
    {28, 22, 18, 18, 8, 6, 0, 0},
    {0, 0, 4, 0, 4, 0, 30, 30},
    3,
    {
        {250, 200, 40},  // yellow
        {240, 136, 30},  // orange
        {130, 80, 40},   // brown
    },
    {12, 8, 4},
    16,
    {{240, 160, 36}, {232, 168, 52}},  // beak and feet
    0,
    {
        {T(40), T(52)},                                                                                     // bodyRx (half width)
        {T(40), T(50)},                                                                                     // bodyRy (half height)
        {T(42), T(50)},                                                                                     // headR
        {T(15), T(22)},                                                                                     // legLen
        {T(5), T(6)},                                                                                       // legR
        {{T(20), T(30)}, {T(22), T(32)}, {T(12), T(18)}, {T(20), T(30)}},                                   // tufts
        {T(26), T(36)},                                                                                     // tailLen
        {T(11), T(9)},                                                                                      // tailR
        {{T(10), T(10)}, {T(10), T(10)}, {T(10), T(10)}},                                                   // snoutRx (unused)
        {T(10), T(10)},                                                                                     // snoutRy (unused)
        {225, 255},                                                                                         // slimToRound (width)
        {224, 256},                                                                                         // sizeScale
        0,                                                                                                  // smallHead
        0,                                                                                                  // smallLegs
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, T(36), T(20), -T(12), 0},  // reserves only: top, side, ground
    },
    {
        {1800, 2600},                    // breathPeriodMs
        T(3),                            // breathGrow
        T(4),                            // breathLift
        30,                              // breathJitter
        {2200, 1200},                    // wagPeriodMs: tail feathers barely
        {2, 5},                          // wagAmp
        30,                              // wagLag
        {200, 200, 200, 200, 200, 200},  // tailShapeAmp
        {4000, 9000},                    // wagBurstMs
        {2400, 6000},                    // blinkMs
        60,                              // doubleBlink
        {2500, 7000},                    // earTwitchMs
        14,                              // earTwitchAmp
        {1200, 3500},                    // headEventMs: often turns the head
        12,                              // headTurnAmp
        5000,                            // headSwayMs
        14,                              // headSwayAmp16
        {5000, 11000},                   // postureMs
        1,                               // postureTilt
        {25, 0, 55, 20},                 // headEventWeights: look around
        {4000, 9000},                    // noseTwitchMs
        0,                               // noseTwitchAmp
    },
    // Locomotion: waddling (the congruent leg pairs alternate), fast
    // fluttering hops with a long flight phase.
    {
        {
            // Walk
            {{760, 440}, {154, 154}, {0, 128, 0, 128}, 72, 56, LS(120), T(5), 0, 24, 0, 0, 0, 192, 0, 8, 0, 200, 0, 0, 64, {{0, 0, 0}, {0, 0, 0}}},
            kNoGait,
            // Hop: fluttering
            {{760, 520}, {84, 84}, {0, 0, 0, 0}, 80, 72,    LS(350), 0,
             0,          40,       64,           0,  0,     128,     0,
             8,          0,        128,          0,  T(45), 84,      {{48, 80, T(6)}, {232, 46, T(6)}}},
        },
        static_cast<uint8_t>(GaitId::Hop),
        LS(170),   // fastUp
        LS(130),   // fastDown
        LS(1200),  // accel
    },
};

}  // namespace

const SpeciesDef& speciesDef(SpeciesId id) {
    switch (id) {
        case SpeciesId::Cat:
            return kCat;
        case SpeciesId::Rabbit:
            return kRabbit;
        case SpeciesId::Owl:
            return kOwl;
        case SpeciesId::Fox:
            return kFox;
        case SpeciesId::Dog:
        default:
            return kDog;
    }
}

bool isValidSpecies(uint8_t id) {
    return id < static_cast<uint8_t>(SpeciesId::Count);
}

int luminance(Rgb c) {
    return (c.r * 77 + c.g * 150 + c.b * 29) >> 8;
}

}  // namespace luxel
