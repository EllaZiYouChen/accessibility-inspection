#pragma once
// 轻量级 JSON 解析/序列化实现（仅依赖 C++ 标准库，供本项目的 C++ 后端使用）
#include <cctype>
#include <cstddef>
#include <map>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace mjson {

class Json {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Json() : type_(Type::Null), bool_(false), number_(0) {}
    Json(std::nullptr_t) : Json() {}
    Json(bool v) : type_(Type::Bool), bool_(v), number_(0) {}
    Json(int v) : type_(Type::Number), bool_(false), number_(static_cast<double>(v)) {}
    Json(unsigned int v) : type_(Type::Number), bool_(false), number_(static_cast<double>(v)) {}
    Json(long long v) : type_(Type::Number), bool_(false), number_(static_cast<double>(v)) {}
    Json(double v) : type_(Type::Number), bool_(false), number_(v) {}
    Json(const char* v) : type_(Type::String), bool_(false), number_(0), string_(v ? v : "") {}
    Json(const std::string& v) : type_(Type::String), bool_(false), number_(0), string_(v) {}
    Json(std::string&& v) : type_(Type::String), bool_(false), number_(0), string_(std::move(v)) {}
    Json(const std::vector<Json>& v) : type_(Type::Array), bool_(false), number_(0), array_(v) {}
    Json(std::vector<Json>&& v) : type_(Type::Array), bool_(false), number_(0), array_(std::move(v)) {}
    Json(const std::map<std::string, Json>& v) : type_(Type::Object), bool_(false), number_(0), object_(v) {}
    Json(std::map<std::string, Json>&& v) : type_(Type::Object), bool_(false), number_(0), object_(std::move(v)) {}

    static Json object() { return Json(std::map<std::string, Json>()); }
    static Json array() { return Json(std::vector<Json>()); }

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    bool asBool() const {
        if (type_ == Type::Bool) return bool_;
        if (type_ == Type::Number) return number_ != 0;
        if (type_ == Type::String) return string_ == "true" || string_ == "1";
        return false;
    }
    double asNumber() const {
        if (type_ == Type::Number) return number_;
        if (type_ == Type::String) {
            try { return std::stod(string_); } catch (...) { return 0; }
        }
        return 0;
    }
    int asInt() const { return static_cast<int>(asNumber()); }
    const std::string& asString() const {
        static const std::string empty;
        return type_ == Type::String ? string_ : empty;
    }
    const std::vector<Json>& asArray() const {
        static const std::vector<Json> empty;
        return type_ == Type::Array ? array_ : empty;
    }
    const std::map<std::string, Json>& asObject() const {
        static const std::map<std::string, Json> empty;
        return type_ == Type::Object ? object_ : empty;
    }
    std::size_t size() const {
        if (type_ == Type::Array) return array_.size();
        if (type_ == Type::Object) return object_.size();
        return 0;
    }

    Json& operator[](const std::string& key) {
        if (type_ == Type::Null) { type_ = Type::Object; object_.clear(); }
        if (type_ != Type::Object) throw std::runtime_error("Json is not an object");
        return object_[key];
    }
    const Json& operator[](const std::string& key) const {
        static const Json nullValue;
        if (type_ != Type::Object) return nullValue;
        auto it = object_.find(key);
        return it == object_.end() ? nullValue : it->second;
    }
    bool has(const std::string& key) const {
        return type_ == Type::Object && object_.find(key) != object_.end();
    }
    std::string getString(const std::string& key, const std::string& def = "") const {
        const Json& v = (*this)[key];
        return v.isString() ? v.asString() : def;
    }
    double getNumber(const std::string& key, double def = 0) const {
        const Json& v = (*this)[key];
        return v.isNumber() ? v.asNumber() : def;
    }
    bool getBool(const std::string& key, bool def = false) const {
        const Json& v = (*this)[key];
        return v.isBool() ? v.asBool() : def;
    }
    void push_back(const Json& v) {
        if (type_ == Type::Null) { type_ = Type::Array; array_.clear(); }
        if (type_ != Type::Array) throw std::runtime_error("Json is not an array");
        array_.push_back(v);
    }
    void set(const std::string& key, const Json& v) { (*this)[key] = v; }

    std::string dump() const {
        std::ostringstream os;
        write(os);
        return os.str();
    }

    static Json parse(const std::string& text) {
        Parser parser(text);
        Json value = parser.parseValue();
        parser.skipWhitespace();
        if (!parser.eof()) throw std::runtime_error("Unexpected trailing characters in JSON");
        return value;
    }

private:
    Type type_;
    bool bool_;
    double number_;
    std::string string_;
    std::vector<Json> array_;
    std::map<std::string, Json> object_;

    static void writeEscaped(std::ostream& os, const std::string& s) {
        os << '"';
        for (unsigned char c : s) {
            switch (c) {
                case '"': os << "\\\""; break;
                case '\\': os << "\\\\"; break;
                case '\b': os << "\\b"; break;
                case '\f': os << "\\f"; break;
                case '\n': os << "\\n"; break;
                case '\r': os << "\\r"; break;
                case '\t': os << "\\t"; break;
                default:
                    if (c < 0x20) {
                        static const char* hex = "0123456789abcdef";
                        os << "\\u00" << hex[(c >> 4) & 0xF] << hex[c & 0xF];
                    } else {
                        os << static_cast<char>(c); // UTF-8 原样输出
                    }
            }
        }
        os << '"';
    }

    void write(std::ostream& os) const {
        switch (type_) {
            case Type::Null: os << "null"; break;
            case Type::Bool: os << (bool_ ? "true" : "false"); break;
            case Type::Number: {
                if (number_ == static_cast<long long>(number_)) {
                    os << static_cast<long long>(number_);
                } else {
                    std::ostringstream ss;
                    ss.precision(10);
                    ss << number_;
                    os << ss.str();
                }
                break;
            }
            case Type::String: writeEscaped(os, string_); break;
            case Type::Array: {
                os << '[';
                for (std::size_t i = 0; i < array_.size(); ++i) {
                    if (i) os << ',';
                    array_[i].write(os);
                }
                os << ']';
                break;
            }
            case Type::Object: {
                os << '{';
                bool first = true;
                for (const auto& kv : object_) {
                    if (!first) os << ',';
                    first = false;
                    writeEscaped(os, kv.first);
                    os << ':';
                    kv.second.write(os);
                }
                os << '}';
                break;
            }
        }
    }

    class Parser {
    public:
        explicit Parser(const std::string& text) : text_(text), pos_(0) {}

        void skipWhitespace() {
            while (pos_ < text_.size() &&
                   (text_[pos_] == ' ' || text_[pos_] == '\t' || text_[pos_] == '\r' || text_[pos_] == '\n')) {
                ++pos_;
            }
        }
        bool eof() const { return pos_ >= text_.size(); }

        Json parseValue() {
            skipWhitespace();
            if (eof()) throw std::runtime_error("Unexpected end of JSON");
            char c = text_[pos_];
            if (c == '{') return parseObject();
            if (c == '[') return parseArray();
            if (c == '"') return Json(parseString());
            if (c == 't') { expect("true"); return Json(true); }
            if (c == 'f') { expect("false"); return Json(false); }
            if (c == 'n') { expect("null"); return Json(nullptr); }
            return parseNumber();
        }

    private:
        const std::string& text_;
        std::size_t pos_;

        void expect(const std::string& word) {
            if (text_.compare(pos_, word.size(), word) != 0) {
                throw std::runtime_error("Invalid JSON literal at position " + std::to_string(pos_));
            }
            pos_ += word.size();
        }
        void consume(char c) {
            skipWhitespace();
            if (eof() || text_[pos_] != c) {
                throw std::runtime_error(std::string("Expected '") + c + "' at position " + std::to_string(pos_));
            }
            ++pos_;
        }
        Json parseNumber() {
            skipWhitespace();
            std::size_t start = pos_;
            if (pos_ < text_.size() && text_[pos_] == '-') ++pos_;
            while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) ++pos_;
            if (pos_ < text_.size() && text_[pos_] == '.') {
                ++pos_;
                while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) ++pos_;
            }
            if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
                ++pos_;
                if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) ++pos_;
                while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) ++pos_;
            }
            if (start == pos_) throw std::runtime_error("Invalid number at position " + std::to_string(pos_));
            return Json(std::stod(text_.substr(start, pos_ - start)));
        }
        std::string parseString() {
            skipWhitespace();
            if (eof() || text_[pos_] != '"') throw std::runtime_error("Expected string at position " + std::to_string(pos_));
            ++pos_;
            std::string result;
            while (pos_ < text_.size()) {
                char c = text_[pos_++];
                if (c == '"') return result;
                if (c != '\\') { result.push_back(c); continue; }
                if (eof()) break;
                char esc = text_[pos_++];
                switch (esc) {
                    case '"': result.push_back('"'); break;
                    case '\\': result.push_back('\\'); break;
                    case '/': result.push_back('/'); break;
                    case 'b': result.push_back('\b'); break;
                    case 'f': result.push_back('\f'); break;
                    case 'n': result.push_back('\n'); break;
                    case 'r': result.push_back('\r'); break;
                    case 't': result.push_back('\t'); break;
                    case 'u': {
                        if (pos_ + 4 > text_.size()) throw std::runtime_error("Invalid unicode escape");
                        unsigned int code = 0;
                        for (int i = 0; i < 4; ++i) {
                            char h = text_[pos_++];
                            code <<= 4;
                            if (h >= '0' && h <= '9') code += static_cast<unsigned int>(h - '0');
                            else if (h >= 'a' && h <= 'f') code += static_cast<unsigned int>(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') code += static_cast<unsigned int>(h - 'A' + 10);
                            else throw std::runtime_error("Invalid unicode escape");
                        }
                        // 仅处理 BMP 基本平面字符，UTF-8 编码
                        if (code < 0x80) {
                            result.push_back(static_cast<char>(code));
                        } else if (code < 0x800) {
                            result.push_back(static_cast<char>(0xC0 | (code >> 6)));
                            result.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                        } else {
                            result.push_back(static_cast<char>(0xE0 | (code >> 12)));
                            result.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                            result.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                        }
                        break;
                    }
                    default: throw std::runtime_error("Invalid escape character");
                }
            }
            throw std::runtime_error("Unterminated string");
        }
        Json parseArray() {
            consume('[');
            std::vector<Json> items;
            skipWhitespace();
            if (!eof() && text_[pos_] == ']') { ++pos_; return Json(std::move(items)); }
            while (true) {
                items.push_back(parseValue());
                skipWhitespace();
                if (eof()) throw std::runtime_error("Unterminated array");
                if (text_[pos_] == ']') { ++pos_; break; }
                consume(',');
            }
            return Json(std::move(items));
        }
        Json parseObject() {
            consume('{');
            std::map<std::string, Json> members;
            skipWhitespace();
            if (!eof() && text_[pos_] == '}') { ++pos_; return Json(std::move(members)); }
            while (true) {
                skipWhitespace();
                std::string key = parseString();
                consume(':');
                members[key] = parseValue();
                skipWhitespace();
                if (eof()) throw std::runtime_error("Unterminated object");
                if (text_[pos_] == '}') { ++pos_; break; }
                consume(',');
            }
            return Json(std::move(members));
        }
    };
};

} // namespace mjson
