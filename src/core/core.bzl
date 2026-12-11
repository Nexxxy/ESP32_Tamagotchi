"""Gemeinsame Einstellungen der plattformneutralen Kern-Bibliotheken (src/core).

CORE_COPTS: gleiche Zahlen auf PC und ESP32 (docs: plan_sim "Gleiche Zahlen ueberall"):
-ffp-contract=off (keine FMA-Zusammenfassung), kein -ffast-math; C++17 wie der eigene
Firmware-Code. Die PC-Toolchain setzt beides schon, die ESP32-Toolchain nicht.
"""

CORE_COPTS = [
    "-std=gnu++17",
    "-ffp-contract=off",
]
