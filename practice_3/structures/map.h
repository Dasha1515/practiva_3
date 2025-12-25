#ifndef MAP_H
#define MAP_H

#include <string>

using namespace std;

class JsonValue;

class Map {
private:
    struct Entry {
        string key;
        JsonValue* value;
        Entry() : key(""), value(nullptr) {}
    };
    
    Entry* data;
    size_t map_size;
    size_t map_capacity;

    void resize(size_t new_capacity);

public:
    Map();
    Map(const Map& other);
    ~Map();

    void insert(const string& key, const JsonValue& value);
    Entry& at(size_t index) const;
    Entry& operator[](size_t index) const;
    
    size_t size() const;
    void clear();
    
    int find(const string& key) const;
    
    Map& operator=(const Map& other);
    void swap(Map& other) noexcept;
};

#endif
