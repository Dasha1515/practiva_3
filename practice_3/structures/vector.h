#ifndef VECTOR_H
#define VECTOR_H

#include <cstddef>
#include <stdexcept>

using namespace std;

class JsonValue;

class Vector {
private:
    JsonValue* data;
    size_t vector_size;
    size_t vector_capacity;

    void resize(size_t new_capacity);

public:
    Vector();
    Vector(const Vector& other);
    ~Vector();

    void push_back(const JsonValue& value);
    void pop_back();
    JsonValue& at(size_t index) const;
    JsonValue& operator[](size_t index) const;
    
    size_t size() const;
    void clear();
    
    Vector& operator=(const Vector& other);
};

#endif
