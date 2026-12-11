// JS-Zahlensemantik bitgleich zu V8, siehe jsmath.h.
//
// log und cos sind Uebertragungen von fdlibm 5.3 (Sun Microsystems, frei verwendbar):
//   e_log.c, s_cos.c, k_cos.c, k_sin.c, e_rem_pio2.c
// in der Fassung, die V8 in src/base/ieee754.cc nutzt. Gegen Node geprueft (bitgleich auf
// 4 Mio. Argumenten aus dem Simulator: log(1 - rnd()), cos(2 pi rnd())).
//
// ====================================================
// Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
//
// Developed at SunSoft, a Sun Microsystems, Inc. business.
// Permission to use, copy, modify, and distribute this
// software is freely granted, provided that this notice
// is preserved.
// ====================================================

#include "src/core/rng/jsmath.h"

#include <cmath>
#include <cstring>
#include <limits>

namespace tama {
namespace js {

namespace {

inline uint32_t hiWord(double x) {
    uint64_t u;
    std::memcpy(&u, &x, sizeof u);
    return static_cast<uint32_t>(u >> 32);
}

inline uint32_t loWord(double x) {
    uint64_t u;
    std::memcpy(&u, &x, sizeof u);
    return static_cast<uint32_t>(u);
}

inline double fromWords(uint32_t hi, uint32_t lo) {
    const uint64_t u = (static_cast<uint64_t>(hi) << 32) | lo;
    double d;
    std::memcpy(&d, &u, sizeof d);
    return d;
}

const double kNaN = std::numeric_limits<double>::quiet_NaN();

// __kernel_cos(x, y): cos auf [-pi/4, pi/4], y = Rest von x.
double kernelCos(double x, double y) {
    const double one = 1.00000000000000000000e+00;
    const double C1 = 4.16666666666666019037e-02;   // 0x3FA55555, 0x5555554C
    const double C2 = -1.38888888888741095749e-03;  // 0xBF56C16C, 0x16C15177
    const double C3 = 2.48015872894767294178e-05;   // 0x3EFA01A0, 0x19CB1590
    const double C4 = -2.75573143513906633035e-07;  // 0xBE927E4F, 0x809C52AD
    const double C5 = 2.08757232129817482790e-09;   // 0x3E21EE9E, 0xBDB4B1C4
    const double C6 = -1.13596475577881948265e-11;  // 0xBDA8FAE9, 0xBE8838D4
    const int32_t ix = static_cast<int32_t>(hiWord(x) & 0x7fffffff);
    if (ix < 0x3e400000) {  // |x| < 2**-27
        if (static_cast<int>(x) == 0) return one;
    }
    const double z = x * x;
    const double r = z * (C1 + z * (C2 + z * (C3 + z * (C4 + z * (C5 + z * C6)))));
    if (ix < 0x3FD33333) {  // |x| < 0.3
        return one - (0.5 * z - (z * r - x * y));
    }
    double qx;
    if (ix > 0x3fe90000) {  // x > 0.78125
        qx = 0.28125;
    } else {
        qx = fromWords(static_cast<uint32_t>(ix - 0x00200000), 0);  // x/4
    }
    const double hz = 0.5 * z - qx;
    const double a = one - qx;
    return a - (hz - (z * r - x * y));
}

// __kernel_sin(x, y, iy): sin auf [-pi/4, pi/4]; iy = 0: y ist 0.
double kernelSin(double x, double y, int iy) {
    const double half = 5.00000000000000000000e-01;
    const double S1 = -1.66666666666666324348e-01;  // 0xBFC55555, 0x55555549
    const double S2 = 8.33333333332248946124e-03;   // 0x3F811111, 0x1110F8A6
    const double S3 = -1.98412698298579493134e-04;  // 0xBF2A01A0, 0x19C161D5
    const double S4 = 2.75573137070700676789e-06;   // 0x3EC71DE3, 0x57B1FE7D
    const double S5 = -2.50507602534068634195e-08;  // 0xBE5AE5E6, 0x8A2B9CEB
    const double S6 = 1.58969099521155010221e-10;   // 0x3DE5D93A, 0x5ACFD57C
    const int32_t ix = static_cast<int32_t>(hiWord(x) & 0x7fffffff);
    if (ix < 0x3e400000) {  // |x| < 2**-27
        if (static_cast<int>(x) == 0) return x;
    }
    const double z = x * x;
    const double v = z * x;
    const double r = S2 + z * (S3 + z * (S4 + z * (S5 + z * S6)));
    if (iy == 0) return x + v * (S1 + z * r);
    return x - ((z * (half * y - v * r) - y) - v * S1);
}

const int32_t kNpio2Hw[] = {
    0x3FF921FB, 0x400921FB, 0x4012D97C, 0x401921FB, 0x401F6A7A, 0x4022D97C, 0x4025FDBB, 0x402921FB,
    0x402C463A, 0x402F6A7A, 0x4031475C, 0x4032D97C, 0x40346B9C, 0x4035FDBB, 0x40378FDB, 0x403921FB,
    0x403AB41B, 0x403C463A, 0x403DD85A, 0x403F6A7A, 0x40407E4C, 0x4041475C, 0x4042106C, 0x4042D97C,
    0x4043A28C, 0x40446B9C, 0x404534AC, 0x4045FDBB, 0x4046C6CB, 0x40478FDB, 0x404858EB, 0x404921FB,
};

// __ieee754_rem_pio2(x, y): x - n*pi/2 = y[0] + y[1], liefert n. Nur bis |x| ~<= 2^19*(pi/2)
// (fdlibm "medium size"); darueber y = NaN (im Simulator nicht erreichbar).
int32_t remPio2(double x, double* y) {
    const double half = 5.00000000000000000000e-01;
    const double invpio2 = 6.36619772367581382433e-01;  // 0x3FE45F30, 0x6DC9C883
    const double pio2_1 = 1.57079632673412561417e+00;   // 0x3FF921FB, 0x54400000
    const double pio2_1t = 6.07710050650619224932e-11;  // 0x3DD0B461, 0x1A626331
    const double pio2_2 = 6.07710050630396597660e-11;   // 0x3DD0B461, 0x1A600000
    const double pio2_2t = 2.02226624879595063154e-21;  // 0x3BA3198A, 0x2E037073
    const double pio2_3 = 2.02226624871116645580e-21;   // 0x3BA3198A, 0x2E000000
    const double pio2_3t = 8.47842766036889956997e-32;  // 0x397B839A, 0x252049C1
    const int32_t hx = static_cast<int32_t>(hiWord(x));
    const int32_t ix = hx & 0x7fffffff;
    if (ix <= 0x3fe921fb) {  // |x| ~<= pi/4
        y[0] = x;
        y[1] = 0;
        return 0;
    }
    if (ix < 0x4002d97c) {  // |x| < 3pi/4
        double z;
        if (hx > 0) {
            z = x - pio2_1;
            if (ix != 0x3ff921fb) {
                y[0] = z - pio2_1t;
                y[1] = (z - y[0]) - pio2_1t;
            } else {
                z -= pio2_2;
                y[0] = z - pio2_2t;
                y[1] = (z - y[0]) - pio2_2t;
            }
            return 1;
        }
        z = x + pio2_1;
        if (ix != 0x3ff921fb) {
            y[0] = z + pio2_1t;
            y[1] = (z - y[0]) + pio2_1t;
        } else {
            z += pio2_2;
            y[0] = z + pio2_2t;
            y[1] = (z - y[0]) + pio2_2t;
        }
        return -1;
    }
    if (ix <= 0x413921fb) {  // |x| ~<= 2^19*(pi/2)
        double t = std::fabs(x);
        const int32_t n = static_cast<int32_t>(t * invpio2 + half);
        const double fn = static_cast<double>(n);
        double r = t - fn * pio2_1;
        double w = fn * pio2_1t;  // 1st round good to 85 bit
        if (n < 32 && ix != kNpio2Hw[n - 1]) {
            y[0] = r - w;  // quick check no cancellation
        } else {
            const int32_t j = ix >> 20;
            y[0] = r - w;
            int32_t i = j - static_cast<int32_t>((hiWord(y[0]) >> 20) & 0x7ff);
            if (i > 16) {  // 2nd iteration needed, good to 118
                t = r;
                w = fn * pio2_2;
                r = t - w;
                w = fn * pio2_2t - ((t - r) - w);
                y[0] = r - w;
                i = j - static_cast<int32_t>((hiWord(y[0]) >> 20) & 0x7ff);
                if (i > 49) {  // 3rd iteration need, 151 bits acc
                    t = r;
                    w = fn * pio2_3;
                    r = t - w;
                    w = fn * pio2_3t - ((t - r) - w);
                    y[0] = r - w;
                }
            }
        }
        y[1] = (r - y[0]) - w;
        if (hx < 0) {
            y[0] = -y[0];
            y[1] = -y[1];
            return -n;
        }
        return n;
    }
    y[0] = y[1] = kNaN;
    return 0;
}

}  // namespace

double round(double x) {
    if (!(std::fabs(x) < 4503599627370496.0)) return x;  // NaN, Unendlich, |x| >= 2^52: schon ganz
    if (x < 0 && x >= -0.5) return -0.0;
    const double r = std::floor(x);
    return (x - r >= 0.5) ? r + 1.0 : r;  // x - floor(x) ist fuer |x| < 2^52 exakt
}

double log(double x) {
    const double ln2_hi = 6.93147180369123816490e-01;  // 3fe62e42 fee00000
    const double ln2_lo = 1.90821492927058770002e-10;  // 3dea39ef 35793c76
    const double two54 = 1.80143985094819840000e+16;   // 43500000 00000000
    const double Lg1 = 6.666666666666735130e-01;       // 3FE55555 55555593
    const double Lg2 = 3.999999999940941908e-01;       // 3FD99999 9997FA04
    const double Lg3 = 2.857142874366239149e-01;       // 3FD24924 94229359
    const double Lg4 = 2.222219843214978396e-01;       // 3FCC71C5 1D8E78AF
    const double Lg5 = 1.818357216161805012e-01;       // 3FC74664 96CB03DE
    const double Lg6 = 1.531383769920937332e-01;       // 3FC39A09 D078C69F
    const double Lg7 = 1.479819860511658591e-01;       // 3FC2F112 DF3E5244
    int32_t hx = static_cast<int32_t>(hiWord(x));
    const uint32_t lx = loWord(x);
    int32_t k = 0;
    if (hx < 0x00100000) {  // x < 2**-1022
        if (((hx & 0x7fffffff) | static_cast<int32_t>(lx)) == 0) return -std::numeric_limits<double>::infinity();
        if (hx < 0) return kNaN;  // log(-#) = NaN
        k -= 54;
        x *= two54;  // subnormal number, scale up x
        hx = static_cast<int32_t>(hiWord(x));
    }
    if (hx >= 0x7ff00000) return x + x;
    k += (hx >> 20) - 1023;
    hx &= 0x000fffff;
    int32_t i = (hx + 0x95f64) & 0x100000;
    x = fromWords(static_cast<uint32_t>(hx | (i ^ 0x3ff00000)), loWord(x));  // normalize x or x/2
    k += (i >> 20);
    const double f = x - 1.0;
    double dk;
    if ((0x000fffff & (2 + hx)) < 3) {  // -2**-20 <= f < 2**-20
        if (f == 0.0) {
            if (k == 0) return 0.0;
            dk = static_cast<double>(k);
            return dk * ln2_hi + dk * ln2_lo;
        }
        const double R = f * f * (0.5 - 0.33333333333333333 * f);
        if (k == 0) return f - R;
        dk = static_cast<double>(k);
        return dk * ln2_hi - ((R - dk * ln2_lo) - f);
    }
    const double s = f / (2.0 + f);
    dk = static_cast<double>(k);
    const double z = s * s;
    i = hx - 0x6147a;
    const double w = z * z;
    const int32_t j = 0x6b851 - hx;
    const double t1 = w * (Lg2 + w * (Lg4 + w * Lg6));
    const double t2 = z * (Lg1 + w * (Lg3 + w * (Lg5 + w * Lg7)));
    i |= j;
    const double R = t2 + t1;
    if (i > 0) {
        const double hfsq = 0.5 * f * f;
        if (k == 0) return f - (hfsq - s * (hfsq + R));
        return dk * ln2_hi - ((hfsq - (s * (hfsq + R) + dk * ln2_lo)) - f);
    }
    if (k == 0) return f - s * (f - R);
    return dk * ln2_hi - ((s * (f - R) - dk * ln2_lo) - f);
}

double cos(double x) {
    const int32_t ix = static_cast<int32_t>(hiWord(x) & 0x7fffffff);
    if (ix <= 0x3fe921fb) return kernelCos(x, 0.0);  // |x| ~< pi/4
    if (ix >= 0x7ff00000) return x - x;              // cos(Inf or NaN) is NaN
    double y[2];
    const int32_t n = remPio2(x, y);
    switch (n & 3) {
        case 0:
            return kernelCos(y[0], y[1]);
        case 1:
            return -kernelSin(y[0], y[1], 1);
        case 2:
            return -kernelCos(y[0], y[1]);
        default:
            return kernelSin(y[0], y[1], 1);
    }
}

uint32_t toUint32(double x) {
    if (!std::isfinite(x)) return 0;
    double m = std::fmod(std::trunc(x), 4294967296.0);
    if (m < 0) m += 4294967296.0;
    return static_cast<uint32_t>(m);
}

int32_t toInt32(double x) {
    return static_cast<int32_t>(toUint32(x));
}

}  // namespace js
}  // namespace tama
