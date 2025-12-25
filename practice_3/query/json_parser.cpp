#include "json_parser.h"
#include "../structures/vector.h"
#include "../structures/map.h"
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <cmath>

using namespace std;

JsonArray::JsonArray() {
    values = new Vector();
}

JsonArray::JsonArray(const JsonArray& other) {
    values = new Vector(*other.values);
}

JsonArray::~JsonArray() {
    if (values) {
        delete values;
    }
}

void JsonArray::add(const JsonValue& value) {
    values->push_back(value);
}

JsonValue& JsonArray::get(size_t index) const {
    return values->at(index);
}

size_t JsonArray::size() const {
    return values->size();
}

void JsonArray::clear() {
    values->clear();
}

JsonArray& JsonArray::operator=(const JsonArray& other) {
    if (this != &other) {
        delete values;
        values = new Vector(*other.values);
    }
    return *this;
}

JsonObject::JsonObject() {
    entries = new Map();
}

JsonObject::JsonObject(const JsonObject& other) {
    entries = new Map(*other.entries);
}

JsonObject::~JsonObject() {
    if (entries) {
        delete entries;
    }
}

void JsonObject::set(const string& key, const JsonValue& value) {
    int index = entries->find(key);
    if (index >= 0) {
        delete entries->at(index).value;
        entries->at(index).value = new JsonValue(value);
    } else {
        entries->insert(key, value);
    }
}

JsonValue& JsonObject::get(const string& key) const {
    int index = entries->find(key);
    if (index >= 0) {
        return *entries->at(index).value;
    }
    static JsonValue null_value;
    return null_value;
}

bool JsonObject::contains(const string& key) const {
    return entries->find(key) >= 0;
}

size_t JsonObject::size() const {
    return entries->size();
}

const string& JsonObject::getKey(size_t index) const {
    return entries->at(index).key;
}

JsonValue& JsonObject::getValue(size_t index) const {
    return *entries->at(index).value;
}

void JsonObject::clear() {
    entries->clear();
}

JsonObject& JsonObject::operator=(const JsonObject& other) {
    if (this != &other) {
        delete entries;
        entries = new Map(*other.entries);
    }
    return *this;
}

JsonValue::JsonValue() : type(NULL_VALUE) {
    memset(&string_val, 0, sizeof(string_val));
}

JsonValue::JsonValue(const string& str) : type(STRING) {
    string_val = new string(str);
}

JsonValue::JsonValue(const char* str) : type(STRING) {
    string_val = new string(str ? str : "");
}

JsonValue::JsonValue(double num) : type(NUMBER), number_val(num) {}

JsonValue::JsonValue(int num) : type(NUMBER), number_val(num) {}

JsonValue::JsonValue(bool b) : type(BOOL), bool_val(b) {}

JsonValue::JsonValue(JsonObject* obj) : type(OBJECT), object_val(obj) {}

JsonValue::JsonValue(JsonArray* arr) : type(ARRAY), array_val(arr) {}

JsonValue::JsonValue(const JsonValue& other) : type(other.type) {
    switch (type) {
        case STRING:
            string_val = new string(*other.string_val);
            break;
        case NUMBER:
            number_val = other.number_val;
            break;
        case BOOL:
            bool_val = other.bool_val;
            break;
        case OBJECT:
            object_val = new JsonObject(*other.object_val);
            break;
        case ARRAY:
            array_val = new JsonArray(*other.array_val);
            break;
        case NULL_VALUE:
            break;
    }
}

JsonValue::~JsonValue() {
    switch (type) {
        case STRING:
            delete string_val;
            break;
        case OBJECT:
            delete object_val;
            break;
        case ARRAY:
            delete array_val;
            break;
        default:
            break;
    }
}

JsonValue& JsonValue::operator=(const JsonValue& other) {
    if (this != &other) {
        this->~JsonValue();
        type = other.type;
        
        switch (type) {
            case STRING:
                string_val = new string(*other.string_val);
                break;
            case NUMBER:
                number_val = other.number_val;
                break;
            case BOOL:
                bool_val = other.bool_val;
                break;
            case OBJECT:
                object_val = new JsonObject(*other.object_val);
                break;
            case ARRAY:
                array_val = new JsonArray(*other.array_val);
                break;
            case NULL_VALUE:
                break;
        }
    }
    return *this;
}

JsonValue::Type JsonValue::getType() const { return type; }

const string& JsonValue::getString() const { 
    if (type == STRING) {
        return *string_val;
    }
    static string empty;
    return empty;
}

double JsonValue::getNumber() const { 
    return type == NUMBER ? number_val : 0.0; 
}

bool JsonValue::getBool() const { 
    return type == BOOL ? bool_val : false; 
}

JsonObject* JsonValue::getObject() const { 
    return type == OBJECT ? object_val : nullptr; 
}

JsonArray* JsonValue::getArray() const { 
    return type == ARRAY ? array_val : nullptr; 
}

bool JsonValue::operator==(const JsonValue& other) const {
    if (type != other.type) return false;
    
    switch (type) {
        case STRING: return *string_val == *other.string_val;
        case NUMBER: return number_val == other.number_val;
        case BOOL: return bool_val == other.bool_val;
        case NULL_VALUE: return true;
        case OBJECT:
            if (!object_val && !other.object_val) return true;
            if (!object_val || !other.object_val) return false;
            // Для объектов сравниваем указатели
            return object_val == other.object_val;
        case ARRAY:
            if (!array_val && !other.array_val) return true;
            if (!array_val || !other.array_val) return false;
            // Для массивов сравниваем указатели
            return array_val == other.array_val;
        default: return false;
    }
}

bool JsonValue::operator>(const JsonValue& other) const {
    if (type != other.type) return false;
    
    switch (type) {
        case NUMBER: return number_val > other.number_val;
        case STRING: return *string_val > *other.string_val;
        default: return false;
    }
}

bool JsonValue::operator<(const JsonValue& other) const {
    if (type != other.type) return false;
    
    switch (type) {
        case NUMBER: return number_val < other.number_val;
        case STRING: return *string_val < *other.string_val;
        default: return false;
    }
}

JsonValue JsonParser::parse(const string& json_str) {
    size_t pos = 0;
    skipWhitespace(json_str, pos);
    JsonValue result = parseValue(json_str, pos);
    skipWhitespace(json_str, pos);
    return result;
}

JsonValue JsonParser::parseValue(const string& str, size_t& pos) {
    skipWhitespace(str, pos);
    
    if (pos >= str.length()) {
        return JsonValue();
    }
    
    char c = str[pos];
    if (c == '"') return parseString(str, pos);
    if (c == '{') return parseObject(str, pos);
    if (c == '[') return parseArray(str, pos);
    if (c == 't' || c == 'f') return parseBool(str, pos);
    if (c == 'n') return parseNull(str, pos);
    if (isdigit(c) || c == '-' || c == '+') return parseNumber(str, pos);
    
    return JsonValue();
}

JsonValue JsonParser::parseString(const string& str, size_t& pos) {
    string result;
    pos++;
    
    bool escaped = false;
    while (pos < str.length()) {
        char c = str[pos];
        
        if (escaped) {
            switch (c) {
                case '"': result += '"'; break;
                case '\\': result += '\\'; break;
                case '/': result += '/'; break;
                case 'b': result += '\b'; break;
                case 'f': result += '\f'; break;
                case 'n': result += '\n'; break;
                case 'r': result += '\r'; break;
                case 't': result += '\t'; break;
                case 'u': 
                    // Пропускаем юникод символы
                    pos += 4;
                    result += '?';
                    break;
                default: result += c; break;
            }
            escaped = false;
        } else {
            if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                pos++;
                return JsonValue(result);
            } else {
                result += c;
            }
        }
        pos++;
    }
    
    return JsonValue(result);
}

JsonValue JsonParser::parseNumber(const string& str, size_t& pos) {
    string num_str;
    
    while (pos < str.length()) {
        char c = str[pos];
        if (isdigit(c) || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E') {
            num_str += c;
            pos++;
        } else {
            break;
        }
    }
    
    try {
        double value = stod(num_str);
        return JsonValue(value);
    } catch (...) {
        return JsonValue(0.0);
    }
}

JsonValue JsonParser::parseObject(const string& str, size_t& pos) {
    JsonObject* obj = new JsonObject();
    pos++;
    skipWhitespace(str, pos);
    
    if (pos < str.length() && str[pos] == '}') {
        pos++;
        return JsonValue(obj);
    }
    
    while (pos < str.length() && str[pos] != '}') {
        skipWhitespace(str, pos);
        if (str[pos] != '"') {
            delete obj;
            return JsonValue();
        }
        
        JsonValue key_val = parseString(str, pos);
        string key = key_val.getString();
        
        skipWhitespace(str, pos);
        if (pos >= str.length() || str[pos] != ':') {
            delete obj;
            return JsonValue();
        }
        pos++;
        
        JsonValue value = parseValue(str, pos);
        obj->set(key, value);
        
        skipWhitespace(str, pos);
        if (pos < str.length() && str[pos] == ',') {
            pos++;
        } else {
            break;
        }
    }
    
    skipWhitespace(str, pos);
    if (pos < str.length() && str[pos] == '}') {
        pos++;
    }
    
    return JsonValue(obj);
}

JsonValue JsonParser::parseArray(const string& str, size_t& pos) {
    JsonArray* arr = new JsonArray();
    pos++;
    skipWhitespace(str, pos);
    
    if (pos < str.length() && str[pos] == ']') {
        pos++;
        return JsonValue(arr);
    }
    
    while (pos < str.length() && str[pos] != ']') {
        JsonValue value = parseValue(str, pos);
        arr->add(value);
        
        skipWhitespace(str, pos);
        if (pos < str.length() && str[pos] == ',') {
            pos++;
        } else {
            break;
        }
    }
    
    skipWhitespace(str, pos);
    if (pos < str.length() && str[pos] == ']') {
        pos++;
    }
    
    return JsonValue(arr);
}

JsonValue JsonParser::parseBool(const string& str, size_t& pos) {
    if (str.substr(pos, 4) == "true") {
        pos += 4;
        return JsonValue(true);
    } else if (str.substr(pos, 5) == "false") {
        pos += 5;
        return JsonValue(false);
    }
    return JsonValue();
}

JsonValue JsonParser::parseNull(const string& str, size_t& pos) {
    if (str.substr(pos, 4) == "null") {
        pos += 4;
    }
    return JsonValue();
}

void JsonParser::skipWhitespace(const string& str, size_t& pos) {
    while (pos < str.length() && isspace(str[pos])) {
        pos++;
    }
}

// Функция для экранирования спецсимволов в строках
static string escapeString(const string& str) {
    string result;
    for (char c : str) {
        switch (c) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '/': result += "\\/"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (c >= 0 && c < 32) {
                    // Управляющие символы
                    char buf[7];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    result += buf;
                } else {
                    result += c;
                }
                break;
        }
    }
    return result;
}

string JsonParser::serialize(const JsonValue& value) {
    switch (value.getType()) {
        case JsonValue::STRING: {
            const string& str = value.getString();
            return "\"" + escapeString(str) + "\"";
        }
        case JsonValue::NUMBER: {
            double num = value.getNumber();
            // Проверяем, целое ли число
            if (num == floor(num) && num == ceil(num)) {
                // Целое число
                return to_string(static_cast<long long>(num));
            } else {
                // Дробное число
                stringstream ss;
                ss << num;
                return ss.str();
            }
        }
        case JsonValue::BOOL:
            return value.getBool() ? "true" : "false";
        case JsonValue::NULL_VALUE:
            return "null";
        case JsonValue::OBJECT: {
            JsonObject* obj = value.getObject();
            if (!obj || obj->size() == 0) return "{}";
            
            string result = "{";
            for (size_t i = 0; i < obj->size(); i++) {
                if (i > 0) result += ",";
                const string& key = obj->getKey(i);
                const JsonValue& val = obj->getValue(i);
                result += "\"" + escapeString(key) + "\":" + serialize(val);
            }
            result += "}";
            return result;
        }
        case JsonValue::ARRAY: {
            JsonArray* arr = value.getArray();
            if (!arr || arr->size() == 0) return "[]";
            
            string result = "[";
            for (size_t i = 0; i < arr->size(); i++) {
                if (i > 0) result += ",";
                result += serialize(arr->get(i));
            }
            result += "]";
            return result;
        }
        default:
            return "null";
    }
}
