# Erzeugt von //tools/esp:esp_tools.bzl - nicht von Hand aendern.
# Vorlage: tools/esp/esp_tools_repo.BUILD.tpl
#
# Werkzeuge fuer die Image-Regeln (//tools/esp:image.bzl), geprueft gegen
# tools/pio-pins.yaml:
#   esptool.py %{esptool_version} (Paket tool-esptoolpy), Python %{python_version} (penv)
# esptool/ und partitions/ sind Junctions auf PlatformIO-Ordner, esptool.py und
# gen_esp32part.py Kopien. Der Python-Pfad steht in defs.bzl.

load("%{image_bzl}", "esp_tools_info")
load(":defs.bzl", "PYTHON")

package(default_visibility = ["//visibility:public"])

# Partitionstabellen und boot_app0.bin des Frameworks (<Framework>/tools/partitions).
exports_files(glob(["partitions/*.csv"]) + ["partitions/boot_app0.bin"])

esp_tools_info(
    name = "tools",
    esptool = "esptool.py",
    # Paket esptool (ohne Bytecode-Cache, den Python dort ggf. anlegt).
    esptool_files = glob(
        ["esptool/**"],
        exclude = [
            "**/__pycache__/**",
            "**/*.pyc",
        ],
    ),
    gen_esp32part = "gen_esp32part.py",
    python = PYTHON,
)
