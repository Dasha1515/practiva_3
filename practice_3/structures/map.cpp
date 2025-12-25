#include "map.h"
#include "../query/json_parser.h"
#include <stdexcept>

using namespace std;

Map::Map() : data(nullptr), map_size(0), map_capacity(0) {}

Map::Map(const Map& other) : map_size(other.map_size), map_capacity(other.map_capacity) {
    data = new Entry[map_capacity];
    for (size_t i = 0; i < map_size; i++) {
        data[i].key = other.data[i].key;
        data[i].value = new JsonValue(*other.data[i].value);
    }
}

Map::~Map() {
    for (size_t i = 0; i < map_size; i++){
	delete data[i].value;
    }
    delete[] data;
}

void Map::resize(size_t new_capacity) {
    if (new_capacity <= map_capacity) return;
    
    Entry* new_data = new Entry[new_capacity];
    for (size_t i = 0; i < map_size; i++) {
        new_data[i] = data[i];
    }
    
    delete[] data;
    data = new_data;
    map_capacity = new_capacity;
}

void Map::insert(const string& key, const JsonValue& value) {
    int index = find(key); //поиск ключа
    if (index >= 0) {
        delete data[index].value;
        data[index].value = new JsonValue(value);
    } else {
        if (map_size >= map_capacity) {
            resize(map_capacity == 0 ? 4 : map_capacity * 2);
        }
        data[map_size].key = key;
        data[map_size].value = new JsonValue(value);
        map_size++;
    }
}

Map::Entry& Map::at(size_t index) const {
    if (index >= map_size) {
        throw out_of_range("Map index out of range");
    }
    return data[index];
}

Map::Entry& Map::operator[](size_t index) const {
    if (index >= map_size) {
        throw out_of_range("Map index out of range");
    }
    return data[index];
}

size_t Map::size() const {
    return map_size;
}

void Map::clear() {
    for (size_t i = 0; i < map_size; i++) {
        delete data[i].value;
        data[i].value = nullptr;
    }
    map_size = 0;
}

int Map::find(const string& key) const {
    for (size_t i = 0; i < map_size; i++) {
        if (data[i].key == key) {
            return i;
        }
    }
    return -1;
}

Map& Map::operator=(const Map& other) {
    if (this != &other) {
        Map temp(other);
        swap(temp);
    }
    return *this;
}

void Map::swap(Map& other) noexcept {
    std::swap(data, other.data);
    std::swap(map_size, other.map_size);
    std::swap(map_capacity, other.map_capacity);
}
