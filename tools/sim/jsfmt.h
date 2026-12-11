// JS-Semantik fuer Text und Zahlen (nur PC): Zahl -> Text wie String(x) bzw. JSON.stringify,
// Text -> Zahl wie Number(s), toFixed, trim/\s wie im JS, UTF-16-Laengen.
#pragma once

#include <cstddef>
#include <string>

namespace tama {
namespace js {

// String(x) fuer eine Zahl (kuerzeste Darstellung, JS-Regeln fuer Exponent): 0.1, 1e+21, -0 -> "0".
std::string numberToString(double x);
// Float32-Wert in kuerzester Float-Darstellung (liest sich mit Math.fround bitgleich zurueck).
std::string floatToString(float x);
// JSON.stringify einer Zahl: wie numberToString, NaN/Unendlich -> "null".
std::string jsonNumber(double x);
// x.toFixed(digits) (0 <= digits <= 100).
std::string toFixed(double x, int digits);
// Number(s): JS StringToNumber (Leerraum, Dezimal, 0x/0o/0b, Infinity); ungueltig -> NaN.
double stringToNumber(const std::string& s);

// JS-Leerraum (\s, trim): WhiteSpace und LineTerminator, UTF-8. Laenge des Zeichens an pos, sonst 0.
size_t spaceAt(const std::string& s, size_t pos);
std::string trim(const std::string& s);
std::string trimEnd(const std::string& s);
// s.replace(/\s+/g, ' ')
std::string collapseSpaces(const std::string& s);
// s.slice(0, n) in UTF-16-Einheiten (Zeichen ausserhalb der BMP zaehlen doppelt).
std::string sliceUtf16(const std::string& s, size_t n);
// Nur ASCII-Buchstaben klein (genuegt fuer die ASCII-Vergleiche im Schema).
std::string lowerAscii(const std::string& s);

// JSON-String mit Anfuehrungszeichen wie JSON.stringify.
void appendJsonString(std::string& out, const std::string& s);

// FNV-1a ueber UTF-16-Einheiten wie hashText() im JS (8 Hex-Ziffern).
std::string hashText(const std::string& utf8);

}  // namespace js
}  // namespace tama
