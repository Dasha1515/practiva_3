#include "HashMap.h"
#include <iostream>

using namespace std;

HashNode::HashNode(const string& k, const string& v) 
    : key(k), value(v), next(nullptr) {}

size_t HashMap::hash(const string& key) const {
    size_t hash = 5381;
    for (char c : key) {
        hash = ((hash << 5) + hash) + c;
    }
    return hash % capacity;
}

void HashMap::rehash() {
    size_t oldCapacity = capacity;
    capacity *= 2;
    
    HashNode** newTable = new HashNode*[capacity];
    for (size_t i = 0; i < capacity; ++i) {
        newTable[i] = nullptr;
    }

    for (size_t i = 0; i < oldCapacity; ++i) {
        HashNode* node = table[i];
        while (node != nullptr) {
            HashNode* next = node->next;
            size_t index = hash(node->key);
            node->next = newTable[index];
            newTable[index] = node;
            node = next;
        }
    }
    
    delete[] table;
    table = newTable;
}

HashMap::HashMap(size_t initialCapacity, double lf) 
    : capacity(initialCapacity), sizeCount(0), loadFactor(lf) {
    table = new HashNode*[capacity];
    for (size_t i = 0; i < capacity; ++i) {
        table[i] = nullptr;
    }
}

HashMap::~HashMap() {
    clear();
    delete[] table;
}

void HashMap::put(const string& key, const string& value) {
    if (static_cast<double>(sizeCount) / capacity >= loadFactor) {
        rehash();
    }

    size_t index = hash(key);
    HashNode* node = table[index];
    HashNode* prev = nullptr;

    while (node != nullptr) {
        if (node->key == key) {
            node->value = value;
            return;
        }
        prev = node;
        node = node->next;
    }

    HashNode* newNode = new HashNode(key, value);
    if (prev == nullptr) {
        table[index] = newNode;
    } else {
        prev->next = newNode;
    }
    ++sizeCount;
}

string* HashMap::get(const string& key) {
    size_t index = hash(key);
    HashNode* node = table[index];
    while (node != nullptr) {
        if (node->key == key) {
            return &(node->value);
        }
        node = node->next;
    }
    return nullptr;
}

const string* HashMap::get(const string& key) const {
    size_t index = hash(key);
    HashNode* node = table[index];
    while (node != nullptr) {
        if (node->key == key) {
            return &(node->value);
        }
        node = node->next;
    }
    return nullptr;
}

bool HashMap::remove(const string& key) {
    size_t index = hash(key);
    HashNode* node = table[index];
    HashNode* prev = nullptr;

    while (node != nullptr) {
        if (node->key == key) {
            if (prev == nullptr) {
                table[index] = node->next;
            } else {
                prev->next = node->next;
            }
            delete node;
            --sizeCount;
            return true;
        }
        prev = node;
        node = node->next;
    }
    return false;
}

bool HashMap::contains(const string& key) const {
    return get(key) != nullptr;
}

void HashMap::getAllItems(string* keys, string* values, size_t maxItems) const {
    size_t count = 0;
    for (size_t i = 0; i < capacity && count < maxItems; ++i) {
        HashNode* node = table[i];
        while (node != nullptr && count < maxItems) {
            keys[count] = node->key; //копирование ключа
            values[count] = node->value;
            ++count;
            node = node->next;
        }
    }
}

void HashMap::clear() {
    for (size_t i = 0; i < capacity; ++i) {
        HashNode* node = table[i];
        while (node != nullptr) {
            HashNode* next = node->next;
            delete node;
            node = next;
        }
        table[i] = nullptr;
    }
    sizeCount = 0;
}

size_t HashMap::size() const {
    return sizeCount;
}
