// Mini-YAML-Leser wie <script id="yaml-core"> im JS-Simulator (MiniYaml.parse), genug fuer
// sim-config.yml: verschachtelte Mappings (Einrueckung mit Leerzeichen), Skalare (Zahl,
// true/false, null/~, "doppelt"/'einfach' gequotet, nackt), Kommentare mit '#'. Listen,
// Flow-Syntax, Block-Skalare, Anker/Aliase und Tabs in der Einrueckung sind Fehler. Gleiche
// Meldungen wie im JS.
#pragma once

#include <string>
#include <vector>

#include "tools/sim/value.h"

namespace tama {
namespace yaml {

struct Message {
    int line;
    std::string msg;
};

struct ParseResult {
    Value data = Value::object();
    std::vector<Message> errors;
    std::vector<Message> warnings;
};

ParseResult parse(const std::string& text);

}  // namespace yaml
}  // namespace tama
