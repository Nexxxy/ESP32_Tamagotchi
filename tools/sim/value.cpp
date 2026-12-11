#include "tools/sim/value.h"

#include <algorithm>
#include <cstdint>
#include <utility>

#include "tools/sim/jsfmt.h"

namespace tama {

Value Value::boolean(bool b) {
    Value v;
    v.type_ = Type::Bool;
    v.b_ = b;
    return v;
}

Value Value::number(double n) {
    Value v;
    v.type_ = Type::Num;
    v.n_ = n;
    return v;
}

Value Value::string(std::string s) {
    Value v;
    v.type_ = Type::Str;
    v.s_ = std::move(s);
    return v;
}

Value Value::array() {
    Value v;
    v.type_ = Type::Arr;
    return v;
}

Value Value::object() {
    Value v;
    v.type_ = Type::Obj;
    return v;
}

Value& Value::push(Value v) {
    items_.push_back(std::move(v));
    return items_.back();
}

const Value* Value::get(const std::string& key) const {
    if (!isObj()) return nullptr;
    for (size_t i = 0; i < keys_.size(); i++) {
        if (keys_[i] == key) return &items_[i];
    }
    return nullptr;
}

Value* Value::get(const std::string& key) {
    return const_cast<Value*>(static_cast<const Value*>(this)->get(key));
}

Value& Value::set(const std::string& key, Value v) {
    if (Value* old = get(key)) {
        *old = std::move(v);
        return *old;
    }
    keys_.push_back(key);
    items_.push_back(std::move(v));
    return items_.back();
}

namespace {

// Kanonischer Array-Index ("0", "17", kleiner 2^32 - 1): Object.keys stellt ihn nach vorn.
bool arrayIndex(const std::string& k, uint64_t& v) {
    if (k.empty() || k.size() > 10) return false;
    if (k.size() > 1 && k[0] == '0') return false;
    v = 0;
    for (const char c : k) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + static_cast<uint64_t>(c - '0');
    }
    return v < 4294967295ull;
}

}  // namespace

std::vector<std::string> Value::keys() const {
    std::vector<std::pair<uint64_t, std::string>> idx;
    std::vector<std::string> rest;
    for (const std::string& k : keys_) {
        uint64_t v;
        if (arrayIndex(k, v)) idx.emplace_back(v, k);
        else rest.push_back(k);
    }
    std::sort(idx.begin(), idx.end());
    std::vector<std::string> out;
    for (auto& p : idx) out.push_back(p.second);
    for (auto& k : rest) out.push_back(k);
    return out;
}

const Value* Value::getPath(const std::string& path) const {
    const Value* o = this;
    size_t pos = 0;
    while (true) {
        const size_t dot = path.find('.', pos);
        const std::string part = path.substr(pos, dot == std::string::npos ? std::string::npos : dot - pos);
        if (!o->isObj()) return nullptr;
        o = o->get(part);
        if (!o) return nullptr;
        if (dot == std::string::npos) return o;
        pos = dot + 1;
    }
}

void Value::setPath(const std::string& path, Value v) {
    Value* o = this;
    size_t pos = 0;
    while (true) {
        const size_t dot = path.find('.', pos);
        if (dot == std::string::npos) {
            o->set(path.substr(pos), std::move(v));
            return;
        }
        const std::string part = path.substr(pos, dot - pos);
        Value* c = o->get(part);
        if (!c || !c->isObj()) c = &o->set(part, Value::object());
        o = c;
        pos = dot + 1;
    }
}

std::string Value::toJsString() const {
    switch (type_) {
        case Type::Null:
            return "null";
        case Type::Bool:
            return b_ ? "true" : "false";
        case Type::Num:
            return js::numberToString(n_);
        case Type::Str:
            return s_;
        case Type::Arr: {
            std::string out;
            for (size_t i = 0; i < items_.size(); i++) {
                if (i) out += ',';
                if (!items_[i].isNull()) out += items_[i].toJsString();
            }
            return out;
        }
        case Type::Obj:
            return "[object Object]";
    }
    return "";
}

void Value::appendJson(std::string& out) const {
    switch (type_) {
        case Type::Null:
            out += "null";
            return;
        case Type::Bool:
            out += b_ ? "true" : "false";
            return;
        case Type::Num:
            out += js::jsonNumber(n_);
            return;
        case Type::Str:
            js::appendJsonString(out, s_);
            return;
        case Type::Arr:
            out += '[';
            for (size_t i = 0; i < items_.size(); i++) {
                if (i) out += ',';
                items_[i].appendJson(out);
            }
            out += ']';
            return;
        case Type::Obj: {
            out += '{';
            bool first = true;
            for (const std::string& k : keys()) {
                if (!first) out += ',';
                first = false;
                js::appendJsonString(out, k);
                out += ':';
                get(k)->appendJson(out);
            }
            out += '}';
            return;
        }
    }
}

std::string Value::toJson() const {
    std::string out;
    appendJson(out);
    return out;
}

// --- JSON lesen ----------------------------------------------------------------------------

namespace {

class JsonParser {
public:
    explicit JsonParser(const std::string& t) : t_(t) {}

    bool parse(Value& out, std::string& err) {
        skip();
        if (!value(out, 0)) {
            err = err_;
            return false;
        }
        skip();
        if (p_ != t_.size()) {
            fail("Text nach dem JSON-Wert");
            err = err_;
            return false;
        }
        return true;
    }

private:
    bool fail(const char* msg) {
        if (err_.empty()) {
            int line = 1;
            for (size_t i = 0; i < p_ && i < t_.size(); i++) {
                if (t_[i] == '\n') line++;
            }
            err_ = "JSON Zeile " + std::to_string(line) + ": " + msg;
        }
        return false;
    }

    void skip() {
        while (p_ < t_.size() && (t_[p_] == ' ' || t_[p_] == '\t' || t_[p_] == '\n' || t_[p_] == '\r')) p_++;
    }

    bool lit(const char* w) {
        size_t i = 0;
        while (w[i]) {
            if (p_ + i >= t_.size() || t_[p_ + i] != w[i]) return false;
            i++;
        }
        p_ += i;
        return true;
    }

    static void putUtf8(std::string& s, uint32_t cp) {
        if (cp < 0x80) {
            s += static_cast<char>(cp);
        } else if (cp < 0x800) {
            s += static_cast<char>(0xC0 | (cp >> 6));
            s += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            s += static_cast<char>(0xE0 | (cp >> 12));
            s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            s += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            s += static_cast<char>(0xF0 | (cp >> 18));
            s += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            s += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    bool hex4(uint32_t& v) {
        if (p_ + 4 > t_.size()) return fail("\\u ohne vier Hex-Ziffern");
        v = 0;
        for (int i = 0; i < 4; i++) {
            const char c = t_[p_++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<uint32_t>(c - 'A' + 10);
            else return fail("\\u ohne vier Hex-Ziffern");
        }
        return true;
    }

    bool str(std::string& s) {
        p_++;  // "
        while (true) {
            if (p_ >= t_.size()) return fail("Text nicht geschlossen");
            const char c = t_[p_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return fail("Steuerzeichen im Text");
            if (c != '\\') {
                s += c;
                continue;
            }
            if (p_ >= t_.size()) return fail("Text nicht geschlossen");
            const char e = t_[p_++];
            switch (e) {
                case '"': s += '"'; break;
                case '\\': s += '\\'; break;
                case '/': s += '/'; break;
                case 'b': s += '\b'; break;
                case 'f': s += '\f'; break;
                case 'n': s += '\n'; break;
                case 'r': s += '\r'; break;
                case 't': s += '\t'; break;
                case 'u': {
                    uint32_t cp;
                    if (!hex4(cp)) return false;
                    if (cp >= 0xD800 && cp < 0xDC00 && p_ + 6 <= t_.size() && t_[p_] == '\\' && t_[p_ + 1] == 'u') {
                        const size_t save = p_;
                        p_ += 2;
                        uint32_t lo;
                        if (!hex4(lo)) return false;
                        if (lo >= 0xDC00 && lo < 0xE000) cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        else p_ = save;
                    }
                    putUtf8(s, cp);
                    break;
                }
                default:
                    return fail("ungueltige Escape-Sequenz");
            }
        }
    }

    bool num(Value& out) {
        const size_t a = p_;
        if (p_ < t_.size() && t_[p_] == '-') p_++;
        if (p_ >= t_.size()) return fail("Zahl erwartet");
        if (t_[p_] == '0') {
            p_++;
        } else if (t_[p_] >= '1' && t_[p_] <= '9') {
            while (p_ < t_.size() && t_[p_] >= '0' && t_[p_] <= '9') p_++;
        } else {
            return fail("Zahl erwartet");
        }
        if (p_ < t_.size() && t_[p_] == '.') {
            p_++;
            const size_t d = p_;
            while (p_ < t_.size() && t_[p_] >= '0' && t_[p_] <= '9') p_++;
            if (p_ == d) return fail("Ziffer nach dem Punkt erwartet");
        }
        if (p_ < t_.size() && (t_[p_] == 'e' || t_[p_] == 'E')) {
            p_++;
            if (p_ < t_.size() && (t_[p_] == '+' || t_[p_] == '-')) p_++;
            const size_t d = p_;
            while (p_ < t_.size() && t_[p_] >= '0' && t_[p_] <= '9') p_++;
            if (p_ == d) return fail("Ziffer im Exponenten erwartet");
        }
        out = Value::number(js::stringToNumber(t_.substr(a, p_ - a)));
        return true;
    }

    bool value(Value& out, int depth) {
        if (depth > 200) return fail("zu tief verschachtelt");
        if (p_ >= t_.size()) return fail("Wert erwartet");
        const char c = t_[p_];
        if (c == '{') {
            p_++;
            out = Value::object();
            skip();
            if (p_ < t_.size() && t_[p_] == '}') {
                p_++;
                return true;
            }
            while (true) {
                skip();
                if (p_ >= t_.size() || t_[p_] != '"') return fail("Schluessel erwartet");
                std::string k;
                if (!str(k)) return false;
                skip();
                if (p_ >= t_.size() || t_[p_] != ':') return fail("':' erwartet");
                p_++;
                skip();
                Value v;
                if (!value(v, depth + 1)) return false;
                out.set(k, std::move(v));
                skip();
                if (p_ < t_.size() && t_[p_] == ',') {
                    p_++;
                    continue;
                }
                if (p_ < t_.size() && t_[p_] == '}') {
                    p_++;
                    return true;
                }
                return fail("',' oder '}' erwartet");
            }
        }
        if (c == '[') {
            p_++;
            out = Value::array();
            skip();
            if (p_ < t_.size() && t_[p_] == ']') {
                p_++;
                return true;
            }
            while (true) {
                skip();
                Value v;
                if (!value(v, depth + 1)) return false;
                out.push(std::move(v));
                skip();
                if (p_ < t_.size() && t_[p_] == ',') {
                    p_++;
                    continue;
                }
                if (p_ < t_.size() && t_[p_] == ']') {
                    p_++;
                    return true;
                }
                return fail("',' oder ']' erwartet");
            }
        }
        if (c == '"') {
            std::string s;
            if (!str(s)) return false;
            out = Value::string(std::move(s));
            return true;
        }
        if (lit("true")) {
            out = Value::boolean(true);
            return true;
        }
        if (lit("false")) {
            out = Value::boolean(false);
            return true;
        }
        if (lit("null")) {
            out = Value::null();
            return true;
        }
        return num(out);
    }

    const std::string& t_;
    size_t p_ = 0;
    std::string err_;
};

}  // namespace

bool parseJson(const std::string& text, Value& out, std::string& err) {
    std::string t = text;
    if (t.size() >= 3 && static_cast<unsigned char>(t[0]) == 0xEF && static_cast<unsigned char>(t[1]) == 0xBB &&
        static_cast<unsigned char>(t[2]) == 0xBF) {
        t = t.substr(3);
    }
    JsonParser p(t);
    return p.parse(out, err);
}

}  // namespace tama
