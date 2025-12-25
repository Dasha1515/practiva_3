#ifndef JSON_PARSER_H
#define JSON_PARSER_H

#include <string>

using namespace std;

class JsonValue;
class JsonArray;
class JsonObject;
class Vector;
class Map;

class JsonArray {
private:
    Vector* values;

public:
    JsonArray();
    JsonArray(const JsonArray& other);
    ~JsonArray();

    void add(const JsonValue& value);
    JsonValue& get(size_t index) const;
    size_t size() const;
    void clear();
    
    JsonArray& operator=(const JsonArray& other);
};

class JsonObject {
private:
    Map* entries;

public:
    JsonObject();
    JsonObject(const JsonObject& other);
    ~JsonObject();

    void set(const string& key, const JsonValue& value);
    JsonValue& get(const string& key) const;
    bool contains(const string& key) const;
    size_t size() const;
    const string& getKey(size_t index) const;
    JsonValue& getValue(size_t index) const;
    void clear();
    
    JsonObject& operator=(const JsonObject& other);
};

class JsonValue {
public:
    enum Type {
        NULL_VALUE,
        STRING,
        NUMBER,
        BOOL,
        OBJECT,
        ARRAY
    };

private:
    Type type;
    union {
        string* string_val;
        double number_val;
        bool bool_val;
        JsonObject* object_val;
        JsonArray* array_val;
    };

public:
    JsonValue();
    JsonValue(const string& str);
    JsonValue(const char* str);  // Добавлено
    JsonValue(double num);
    JsonValue(int num);          // Добавлено
    JsonValue(bool b);
    JsonValue(JsonObject* obj);
    JsonValue(JsonArray* arr);
    JsonValue(const JsonValue& other);
    ~JsonValue();

    JsonValue& operator=(const JsonValue& other);

    Type getType() const;
    const string& getString() const;
    double getNumber() const;
    bool getBool() const;
    JsonObject* getObject() const;
    JsonArray* getArray() const;

    bool operator==(const JsonValue& other) const;
    bool operator>(const JsonValue& other) const;
    bool operator<(const JsonValue& other) const;
};

class JsonParser {
public:
    static JsonValue parse(const string& json_str);
    static string serialize(const JsonValue& value);

private:
    static JsonValue parseValue(const string& str, size_t& pos);
    static JsonValue parseString(const string& str, size_t& pos);
    static JsonValue parseNumber(const string& str, size_t& pos);
    static JsonValue parseObject(const string& str, size_t& pos);
    static JsonValue parseArray(const string& str, size_t& pos);
    static JsonValue parseBool(const string& str, size_t& pos);
    static JsonValue parseNull(const string& str, size_t& pos);
    static void skipWhitespace(const string& str, size_t& pos);
};

#endif
