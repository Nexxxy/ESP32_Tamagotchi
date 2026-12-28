"""Generator fuer das Parameter-Schema des Pflege-Simulators (nur Python-Standardbibliothek).

Liest tools/sim/schema/params.json und erzeugt je nach --part:

    balance  C++-Header der Balancing-Struktur (tama::Balance, Standardwerte als
             constexpr defaultBalance()); plattformneutral, fuer Firmware und PC.
             Ziel: //src/core/balance (balance_gen.h).
    sim      C++-Header nur fuer den PC: tama::SimParams (Kind-Profile, Tagesabschnitte,
             Zeitaufwand, Auswertung, Simulation), tama::SimConfig und die
             Parameter-Tabelle tama::schema::kParams (Pfad, Typ, Bereich, Schritt,
             Zugriff) samt Konstanten (Wochentage, Stufen, Profile, Ordnungsketten,
             Zeitfenster). Ziel: //tools/sim (sim_params_gen.h).
    json     JSON fuer die Regler im HTML (Gruppen mit Parametern, Konstanten).
             Ziel: //tools/sim/schema:sim_schema_json (sim_schema.json).

Aufruf (Bazel-Regel sim_schema_gen in schema.bzl, oder direkt):
    python gen_schema.py --schema params.json --part balance --out balance_gen.h

Alle Zahlen sind double wie im JS-Simulator; Standardwerte werden mit repr() exakt
uebernommen (kuerzeste Darstellung, liest sich bitgleich zurueck).
"""

import argparse
import json
import re
import sys

TYPES = ("num", "time", "weekday", "choice", "text")
IDENT_RE = re.compile(r"^[a-z_][a-z0-9_]*$")
CPP_KEYWORDS = {
    "alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch", "char",
    "class", "const", "continue", "default", "delete", "do", "double", "else", "enum",
    "explicit", "export", "extern", "false", "float", "for", "friend", "goto", "if",
    "inline", "int", "long", "mutable", "namespace", "new", "not", "operator", "or",
    "private", "protected", "public", "register", "return", "short", "signed", "sizeof",
    "static", "struct", "switch", "template", "this", "throw", "true", "try", "typedef",
    "typename", "union", "unsigned", "using", "virtual", "void", "volatile", "while",
}


class SchemaError(Exception):
    pass


def fail(msg):
    raise SchemaError(msg)


# --- Laden und pruefen -------------------------------------------------------------------


def load(path):
    with open(path, "r", encoding="utf-8") as f:
        data = json.load(f)
    params = []
    seen = set()
    for g in data.get("groups", []):
        for key in ("id", "tab", "title", "help", "params"):
            if key not in g:
                fail("Gruppe ohne '%s': %r" % (key, g.get("id")))
        for p in g["params"]:
            for key in ("path", "label", "def", "min", "max", "step", "unit", "type", "help"):
                if key not in p:
                    fail("Parameter ohne '%s': %r" % (key, p.get("path")))
            path = p["path"]
            if path in seen:
                fail("Pfad doppelt: " + path)
            seen.add(path)
            parts = path.split(".")
            for part in parts:
                if not IDENT_RE.match(part) or part in CPP_KEYWORDS:
                    fail("Pfadteil '%s' in %s ist kein gueltiger C++-Name" % (part, path))
            if p["type"] not in TYPES:
                fail("%s: unbekannter Typ %r" % (path, p["type"]))
            if p["type"] == "text":
                if not isinstance(p["def"], str):
                    fail("%s: Standardwert eines Textes muss ein String sein" % path)
            else:
                for key in ("def", "min", "max", "step"):
                    if isinstance(p[key], bool) or not isinstance(p[key], (int, float)):
                        fail("%s: %s ist keine Zahl" % (path, key))
                if not (p["min"] <= p["def"] <= p["max"]):
                    fail("%s: Standardwert %r ausserhalb %r..%r" % (path, p["def"], p["min"], p["max"]))
                if p["step"] <= 0:
                    fail("%s: Schritt muss > 0 sein" % path)
            if p["type"] == "choice" and not p.get("choices"):
                fail("%s: Auswahl ohne choices" % path)
            q = dict(p)
            q["group"] = g["id"]
            params.append(q)
    if not params:
        fail("Schema ohne Parameter")
    for chain in data.get("order_chains", []):
        for path in chain:
            if path not in seen:
                fail("order_chains: unbekannter Pfad " + path)
    for rule in data.get("window_rules", []):
        for key in ("path", "from", "to"):
            if rule.get(key) not in seen:
                fail("window_rules: unbekannter Pfad %r" % rule.get(key))
    targets = data.get("targets", {})
    check_levels(data, params)
    roots = []
    for p in params:
        r = p["path"].split(".")[0]
        if r not in roots:
            roots.append(r)
    for r in roots:
        n = sum(1 for t in ("balance", "sim") if r in targets.get(t, []))
        if n != 1:
            fail("targets: Wurzel '%s' muss genau einem Ziel (balance/sim) zugeordnet sein" % r)
    return data, params


def check_levels(data, params):
    """levels: unique keys and numbers; the choices of schwierigkeit.stufe are the labels at their numbers (gapless from 0)."""
    lv = data.get("levels")
    if not lv or not lv.get("list") or "all" not in lv:
        fail("levels: list und all erwartet")
    entries = [(e["number"], e["label"]) for e in lv["list"]] + [(lv["all"]["number"], lv["all"]["label"])]
    keys = [e["key"] for e in lv["list"]]
    if len(set(keys)) != len(keys):
        fail("levels: Schluessel doppelt")
    for e in lv["list"]:
        if "legacy" not in e:
            fail("levels.%s: legacy fehlt (Zahl bzw. null)" % e["key"])
    if sorted(n for n, _ in entries) != list(range(len(entries))):
        fail("levels: number muss eindeutig und ab 0 lueckenlos sein (einschliesslich all)")
    stufe = next((p for p in params if p["path"] == "schwierigkeit.stufe"), None)
    want = [label for _, label in sorted(entries)]
    if stufe is None or stufe.get("choices") != want or stufe["min"] != 0 or stufe["max"] != len(want) - 1:
        fail("schwierigkeit.stufe: choices/min/max passen nicht zu levels (erwartet %r)" % want)


def decimals(step):
    """Nachkommastellen wie decimals() im JS (String(step))."""
    s = js_number(step)
    return 0 if "." not in s else len(s) - s.index(".") - 1


def js_number(v):
    """Zahl wie JS String(v) fuer die im Schema vorkommenden Werte."""
    if isinstance(v, bool):
        fail("Wahrheitswert statt Zahl")
    if isinstance(v, int) or float(v).is_integer():
        return str(int(v))
    r = repr(float(v))
    if "e" in r:
        fail("Zahl %r: Exponentenschreibweise wird nicht unterstuetzt" % v)
    return r


def cpp_double(v):
    r = repr(float(v))
    if r in ("inf", "-inf", "nan"):
        fail("Zahl %r nicht darstellbar" % v)
    return r


def cpp_string(s):
    out = ['"']
    for ch in s:
        o = ord(ch)
        if ch == '"':
            out.append('\\"')
        elif ch == "\\":
            out.append("\\\\")
        elif ch == "\n":
            out.append("\\n")
        elif o < 0x20:
            out.append("\\x%02x" % o)
        elif o < 0x80:
            out.append(ch)
        else:
            # UTF-8 als Oktal-Escapes: unabhaengig von der Quell-Kodierung des Compilers
            out.extend("\\%03o" % b for b in ch.encode("utf-8"))
    out.append('"')
    return "".join(out)


# --- Baum und Typen ----------------------------------------------------------------------


class Node:
    def __init__(self, path):
        self.path = path
        self.children = []  # Liste (name, Node | Param), Reihenfolge wie im Schema
        self.index = {}
        self.type_name = None

    def child(self, name):
        if name in self.index:
            return self.children[self.index[name]][1]
        n = Node(self.path + "." + name if self.path else name)
        self.index[name] = len(self.children)
        self.children.append((name, n))
        return n

    def leaf(self, name, p):
        if name in self.index:
            fail("Pfad %s ist zugleich Wert und Abschnitt" % p["path"])
        self.index[name] = len(self.children)
        self.children.append((name, p))


def build_tree(params, roots):
    root = Node("")
    for p in params:
        parts = p["path"].split(".")
        if parts[0] not in roots:
            continue
        node = root
        for part in parts[:-1]:
            if not isinstance(node.child(part), Node):
                fail("Pfad %s: %s ist ein Wert, kein Abschnitt" % (p["path"], part))
            node = node.child(part)
        node.leaf(parts[-1], p)
    return root


def shape(node):
    items = []
    for name, c in node.children:
        if isinstance(c, Node):
            items.append((name, shape(c)))
        else:
            items.append((name, "s" if c["type"] == "text" else "d"))
    return tuple(items)


def camel(path):
    return "".join(part[:1].upper() + part[1:] for p in path.split(".") for part in p.split("_"))


def pattern_match(pattern, path):
    a, b = pattern.split("."), path.split(".")
    return len(a) == len(b) and all(x == "*" or x == y for x, y in zip(a, b))


def assign_types(root, ctypes, taken):
    """Typnamen fuer alle Unterbaeume (post-order). Gleich gebaute Baeume mit gleichem Hinweis teilen den Typ."""
    order = []  # (name, node) in Ausgabereihenfolge
    by_name = {}

    def visit(node):
        for _, c in node.children:
            if isinstance(c, Node):
                visit(c)
        if node is root:
            return
        hint = None
        for pat, name in ctypes.items():
            if pattern_match(pat, node.path):
                hint = name
        name = hint or camel(node.path)
        sh = shape(node)
        if name in by_name:
            if by_name[name][1] != sh:
                fail("Typ %s: %s ist anders aufgebaut als %s" % (name, node.path, by_name[name][0].path))
            node.type_name = name
            return
        if name in taken:
            fail("Typname %s doppelt vergeben (%s)" % (name, node.path))
        taken.add(name)
        by_name[name] = (node, sh)
        node.type_name = name
        order.append((name, node))

    visit(root)
    return order


def emit_structs(order, out):
    for name, node in order:
        out.append("struct %s {" % name)
        for cname, c in node.children:
            if isinstance(c, Node):
                out.append("    %s %s{};" % (c.type_name, cname))
            elif c["type"] == "text":
                out.append("    std::string %s;" % cname)
            else:
                out.append("    double %s = 0;" % cname)
        out.append("};")
        out.append("")


def leaves(node, prefix):
    for name, c in node.children:
        if isinstance(c, Node):
            yield from leaves(c, prefix + [name])
        else:
            yield prefix + [name], c


HEADER = "// Erzeugt von tools/sim/schema/gen_schema.py aus tools/sim/schema/params.json - nicht von Hand aendern.\n"


def gen_balance(data, params):
    roots = data["targets"]["balance"]
    root = build_tree(params, roots)
    for _, p in leaves(root, []):
        if p["type"] == "text":
            fail("%s: Texte gehoeren nicht in Balance (Firmware)" % p["path"])
    order = assign_types(root, data.get("ctypes", {}), {"Balance"})
    out = [HEADER.rstrip("\n")]
    out.append("//")
    out.append("// Balancing-Struktur der Spiellogik: alle Parameter der Wurzeln")
    out.append("// " + ", ".join(roots) + ";")
    out.append("// Pfade wie in sim-config.yml (z. B. b.schlaf.unruhig.ab). Alle Werte double wie im")
    out.append("// JS-Simulator; Uhrzeiten in Minuten seit Mitternacht. Plattformneutral (Firmware und PC).")
    out.append("#pragma once")
    out.append("")
    out.append("namespace tama {")
    out.append("namespace cfg {")
    out.append("")
    emit_structs(order, out)
    out.append("}  // namespace cfg")
    out.append("")
    out.append("struct Balance {")
    for name, c in root.children:
        out.append("    cfg::%s %s{};" % (c.type_name, name))
    out.append("};")
    out.append("")
    out.append("// Standardwerte aus dem Schema.")
    out.append("constexpr Balance defaultBalance() {")
    out.append("    Balance b{};")
    n = 0
    for path, p in leaves(root, []):
        out.append("    b.%s = %s;" % (".".join(path), cpp_double(p["def"])))
        n += 1
    out.append("    return b;")
    out.append("}")
    out.append("")
    out.append("// Anzahl der Parameter in Balance.")
    out.append("constexpr int kBalanceParamCount = %d;" % n)
    out.append("")
    out.append("}  // namespace tama")
    return "\n".join(out) + "\n"


def gen_sim(data, params, balance_include):
    roots = data["targets"]["sim"]
    root = build_tree(params, roots)
    broot = build_tree(params, data["targets"]["balance"])
    # Typnamen der Balance-Seite reservieren (gleicher Namensraum cfg)
    taken = {"Balance", "SimParams", "SimConfig"}
    for name, _ in assign_types(broot, data.get("ctypes", {}), set()):
        taken.add(name)
    order = assign_types(root, data.get("ctypes", {}), taken)
    out = [HEADER.rstrip("\n")]
    out.append("//")
    out.append("// Nur PC (Simulator): Parameter der Wurzeln " + ", ".join(roots) + " (SimParams),")
    out.append("// Gesamt-Konfiguration SimConfig und Parameter-Tabelle tama::schema::kParams.")
    out.append("#pragma once")
    out.append("")
    out.append("#include <string>")
    out.append("")
    out.append('#include "%s"' % balance_include)
    out.append("")
    out.append("namespace tama {")
    out.append("namespace cfg {")
    out.append("")
    emit_structs(order, out)
    out.append("}  // namespace cfg")
    out.append("")
    out.append("struct SimParams {")
    for name, c in root.children:
        out.append("    cfg::%s %s{};" % (c.type_name, name))
    out.append("};")
    out.append("")
    out.append("// Standardwerte aus dem Schema.")
    out.append("inline SimParams defaultSimParams() {")
    out.append("    SimParams s{};")
    for path, p in leaves(root, []):
        val = cpp_string(p["def"]) if p["type"] == "text" else cpp_double(p["def"])
        out.append("    s.%s = %s;" % (".".join(path), val))
    out.append("    return s;")
    out.append("}")
    out.append("")
    out.append("// Gesamte Konfiguration (alle Parameter des Schemas).")
    out.append("struct SimConfig {")
    out.append("    Balance bal = defaultBalance();")
    out.append("    SimParams sim = defaultSimParams();")
    out.append("};")
    out.append("")
    out.append("namespace schema {")
    out.append("")
    out.append("enum class Type { Num, Time, Weekday, Choice, Text };")
    out.append("")
    out.append("struct Param {")
    out.append("    const char* path;          // YAML-Pfad")
    out.append("    Type type;")
    out.append("    double def;                // Standard (Zahlen)")
    out.append("    const char* defText;       // Standard (Text), sonst nullptr")
    out.append("    double min, max, step;")
    out.append("    int decimals;              // Nachkommastellen des Schritts (wie decimals() im JS)")
    out.append("    const char* const* choices;  // Auswahl (Type::Choice), sonst nullptr")
    out.append("    int choiceCount;")
    out.append("    double* (*num)(SimConfig&);       // Zugriff auf Zahlen, sonst nullptr")
    out.append("    std::string* (*text)(SimConfig&);  // Zugriff auf Texte, sonst nullptr")
    out.append("};")
    out.append("")
    # Zugriffsfunktionen und Auswahllisten
    accessors = []
    for p in params:
        ident = p["path"].replace(".", "_")
        top = p["path"].split(".")[0]
        member = ("bal." if top in data["targets"]["balance"] else "sim.") + p["path"]
        if p["type"] == "text":
            out.append("inline std::string* t_%s(SimConfig& c) { return &c.%s; }" % (ident, member))
        else:
            out.append("inline double* n_%s(SimConfig& c) { return &c.%s; }" % (ident, member))
        if p["type"] == "choice":
            out.append("inline const char* const c_%s[] = {%s};" % (ident, ", ".join(cpp_string(c) for c in p["choices"])))
        accessors.append(ident)
    out.append("")
    out.append("inline const Param kParams[] = {")
    for p in params:
        ident = p["path"].replace(".", "_")
        is_text = p["type"] == "text"
        typ = "Type::" + p["type"].capitalize()
        num_def = "0" if is_text else cpp_double(p["def"])
        text_def = cpp_string(p["def"]) if is_text else "nullptr"
        choices = ("c_" + ident, str(len(p["choices"]))) if p["type"] == "choice" else ("nullptr", "0")
        dec = 0 if is_text else decimals(p["step"])
        out.append("    {%s, %s, %s, %s, %s, %s, %s, %d, %s, %s, %s, %s}," % (
            cpp_string(p["path"]), typ, num_def, text_def, cpp_double(p["min"]), cpp_double(p["max"]),
            cpp_double(p["step"]), dec, choices[0], choices[1],
            "nullptr" if is_text else "n_" + ident, "t_" + ident if is_text else "nullptr"))
    out.append("};")
    out.append("constexpr int kParamCount = %d;" % len(params))
    out.append("")
    out.append("constexpr int kVersion = %d;" % data.get("version", 1))
    labels = data.get("labels", {})
    out.append("inline const char* const kWeekdays[] = {%s};" % ", ".join(cpp_string(w) for w in labels.get("weekdays", [])))
    lv = data["levels"]
    out.append("// The difficulty levels in the order in which they are shown and calculated. number = value of schwierigkeit.stufe (not")
    out.append("// ascending in this order), legacy = factor of the old setting simulation.schwierigkeit (0 = none).")
    out.append("struct Level { int number; const char* key; const char* label; double legacy; };")
    out.append("inline const Level kLevels[] = {%s};" % ", ".join(
        "{%d, %s, %s, %s}" % (e["number"], cpp_string(e["key"]), cpp_string(e["label"]), cpp_double(e["legacy"] or 0))
        for e in lv["list"]))
    out.append("constexpr int kLevelCount = %d;" % len(lv["list"]))
    out.append("// Value of schwierigkeit.stufe for \"Alle\": every level of kLevels is calculated.")
    out.append("constexpr int kLevelAll = %d;" % lv["all"]["number"])
    out.append("// The level with this number (nullptr for \"Alle\" and unknown numbers).")
    out.append("inline const Level* findLevel(int number) {")
    out.append("    for (const Level& l : kLevels) {")
    out.append("        if (l.number == number) return &l;")
    out.append("    }")
    out.append("    return nullptr;")
    out.append("}")
    pr = data["profiles"]
    out.append("constexpr int kProfileCount = %d;" % len(pr["keys"]))
    out.append("inline const char* const kProfileKeys[] = {%s};" % ", ".join(cpp_string(k) for k in pr["keys"]))
    out.append("inline const char* const kProfileNames[] = {%s};" % ", ".join(cpp_string(pr["info"][k]["name"]) for k in pr["keys"]))
    out.append("")
    out.append("// Ordnungsketten (aufsteigend) und Zeitfenster wie ORDER_CHAINS / WINDOW_RULES im JS.")
    chains = data.get("order_chains", [])
    for i, chain in enumerate(chains):
        out.append("inline const char* const kChain%d[] = {%s};" % (i, ", ".join(cpp_string(c) for c in chain)))
    out.append("struct OrderChain { const char* const* paths; int count; };")
    out.append("inline const OrderChain kOrderChains[] = {%s};" % ", ".join(
        "{kChain%d, %d}" % (i, len(c)) for i, c in enumerate(chains)))
    out.append("constexpr int kOrderChainCount = %d;" % len(chains))
    rules = data.get("window_rules", [])
    out.append("struct WindowRule { const char* path; const char* from; const char* to; };")
    out.append("inline const WindowRule kWindowRules[] = {%s};" % ", ".join(
        "{%s, %s, %s}" % (cpp_string(r["path"]), cpp_string(r["from"]), cpp_string(r["to"])) for r in rules))
    out.append("constexpr int kWindowRuleCount = %d;" % len(rules))
    out.append("")
    out.append("}  // namespace schema")
    out.append("}  // namespace tama")
    return "\n".join(out) + "\n"


def gen_json(data, params):
    groups = []
    for g in data["groups"]:
        gg = {k: g.get(k) for k in ("id", "tab", "title", "help", "yaml", "profile")}
        gg["params"] = []
        for p in g["params"]:
            q = dict(p)
            q["group"] = g["id"]
            q["decimals"] = 0 if p["type"] == "text" else decimals(p["step"])
            gg["params"].append(q)
        groups.append(gg)
    doc = {
        "version": data.get("version", 1),
        "labels": data.get("labels", {}),
        "levels": data["levels"],
        "profiles": data["profiles"],
        "order_chains": data.get("order_chains", []),
        "window_rules": data.get("window_rules", []),
        "groups": groups,
    }
    return json.dumps(doc, ensure_ascii=False, indent=1) + "\n"


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--schema", required=True, help="params.json")
    ap.add_argument("--part", required=True, choices=("balance", "sim", "json"))
    ap.add_argument("--out", required=True, help="Ausgabedatei")
    ap.add_argument("--balance-include", default="src/core/balance/balance_gen.h",
                    help="Include-Pfad des Balance-Headers (nur --part sim)")
    args = ap.parse_args(argv)
    try:
        data, params = load(args.schema)
        if args.part == "balance":
            text = gen_balance(data, params)
        elif args.part == "sim":
            text = gen_sim(data, params, args.balance_include)
        else:
            text = gen_json(data, params)
    except (SchemaError, OSError, ValueError) as e:
        sys.stderr.write("gen_schema: FEHLER: %s\n" % e)
        return 1
    with open(args.out, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
