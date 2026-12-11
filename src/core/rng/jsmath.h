// JS-Zahlensemantik, die der Simulator braucht, bitgleich zu V8 (Node, Browser):
//
//   round(x)     Math.round: naechste ganze Zahl, bei .5 Richtung +Unendlich (auch negativ:
//                -2.5 -> -2), -0.5 <= x < 0 -> -0.
//   log(x)       Math.log: fdlibm __ieee754_log (wie V8 base::ieee754::log).
//   cos(x)       Math.cos: fdlibm cos mit __kernel_cos/__kernel_sin und
//                __ieee754_rem_pio2 (wie V8 base::ieee754::cos). Argumente bis
//                |x| <= 2^19 * pi/2 exakt wie fdlibm; groessere werden nicht reduziert
//                (Ergebnis NaN) - der Simulator braucht nur [0, 2 pi).
//   toUint32/toInt32   ToUint32/ToInt32 (x >>> 0, x | 0).
//
// floor, ceil, sqrt, fabs und die Grundrechenarten sind nach IEEE 754 exakt gerundet und
// brauchen keine eigene Fassung (std::floor usw.). Die Bibliotheksfunktionen log/cos der
// C-Laufzeit weichen dagegen im letzten Bit ab (MinGW/UCRT, newlib), darum eigene.
#pragma once

#include <cstdint>

namespace tama {
namespace js {

double round(double x);
double log(double x);
double cos(double x);
uint32_t toUint32(double x);
int32_t toInt32(double x);

}  // namespace js
}  // namespace tama
