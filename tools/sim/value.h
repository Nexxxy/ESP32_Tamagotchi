// Werte-Baum wie JS-Objekte (nur PC): Null, Wahrheitswert, Zahl, Text, Liste, Objekt.
// Objekte behalten die Einfuegereihenfolge; keys() liefert die Reihenfolge von
// Object.keys (ganzzahlige Index-Schluessel zuerst, aufsteigend). Dazu JSON lesen und
// schreiben (Schreiben wie JSON.stringify ohne Leerraum).
#pragma once

#include <string>
#include <vector>

namespace tama {

class Value {
public:
    enum class Type { Null, Bool, Num, Str, Arr, Obj };

    Value() = default;
    static Value null() { return Value(); }
    static Value boolean(bool b);
    static Value number(double n);
    static Value string(std::string s);
    static Value array();
    static Value object();

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isNum() const { return type_ == Type::Num; }
    bool isStr() const { return type_ == Type::Str; }
    bool isArr() const { return type_ == Type::Arr; }
    bool isObj() const { return type_ == Type::Obj; }

    bool asBool() const { return b_; }
    double asNum() const { return n_; }
    const std::string& asStr() const { return s_; }

    // Liste
    std::vector<Value>& items() { return items_; }
    const std::vector<Value>& items() const { return items_; }
    Value& push(Value v);

    // Objekt (eigene Eigenschaften)
    const Value* get(const std::string& key) const;
    Value* get(const std::string& key);
    // Setzen; ein vorhandener Schluessel behaelt seine Stelle (wie obj[key] = v).
    Value& set(const std::string& key, Value v);
    bool has(const std::string& key) const { return get(key) != nullptr; }
    size_t size() const { return isObj() ? keys_.size() : items_.size(); }
    // Schluessel in der Reihenfolge von Object.keys.
    std::vector<std::string> keys() const;

    // Pfad "a.b.c" ueber Objekte (wie getPath im JS); nullptr, wenn nicht vorhanden.
    const Value* getPath(const std::string& path) const;
    // Pfad anlegen und setzen (wie setPath im JS).
    void setPath(const std::string& path, Value v);

    // Text wie String(v) im JS (Zahl, Wahrheitswert, Text, null; Liste: join(","), Objekt: "[object Object]").
    std::string toJsString() const;

    // JSON ohne Leerraum wie JSON.stringify.
    std::string toJson() const;
    void appendJson(std::string& out) const;

private:
    Type type_ = Type::Null;
    bool b_ = false;
    double n_ = 0;
    std::string s_;
    std::vector<Value> items_;      // Liste bzw. Werte des Objekts
    std::vector<std::string> keys_; // Schluessel des Objekts (parallel zu items_)
};

// JSON lesen. Bei Fehler false und Meldung in err (mit Zeile).
bool parseJson(const std::string& text, Value& out, std::string& err);

}  // namespace tama
