#ifndef HASHMAP_H
#define HASHMAP_H

#include <string>

using namespace std;

class HashNode {
public:
    string key;
    string value;
    HashNode* next;

    HashNode(const string& k, const string& v);
};

class HashMap {
private:
    HashNode** table;
    size_t capacity;
    size_t sizeCount;
    double loadFactor;

    size_t hash(const string& key) const;
    void rehash();

public:
    HashMap(size_t initialCapacity = 16, double lf = 0.75);
    ~HashMap();

    void put(const string& key, const string& value);
    string* get(const string& key);
    const string* get(const string& key) const;
    bool remove(const string& key);
    bool contains(const string& key) const;
    void getAllItems(string* keys, string* values, size_t maxItems) const;
    
    void clear();
    size_t size() const;

    HashMap(const HashMap&) = delete;
    HashMap& operator=(const HashMap&) = delete;
};

#endif
