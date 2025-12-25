#include "vector.h"
#include "../query/json_parser.h"
#include <stdexcept>

using namespace std;

Vector::Vector() : data(nullptr), vector_size(0), vector_capacity(0) {}

//конструктор копирования
Vector::Vector(const Vector& other) : vector_size(other.vector_size), vector_capacity(other.vector_capacity) {
    data = new JsonValue[vector_capacity];
    for (size_t i = 0; i < vector_size; i++) {
        data[i] = other.data[i];
    }
}

Vector::~Vector() {
    delete[] data;
}

void Vector::resize(size_t new_capacity) {
    if (new_capacity <= vector_capacity) return;
    
    JsonValue* new_data = new JsonValue[new_capacity];
    for (size_t i = 0; i < vector_size; i++) {
        new_data[i] = data[i];
    }
    
    delete[] data;
    data = new_data;
    vector_capacity = new_capacity;
}

void Vector::push_back(const JsonValue& value) {
    if (vector_size >= vector_capacity) {
        resize(vector_capacity == 0 ? 4 : vector_capacity * 2);
    }
    data[vector_size] = value;
    vector_size++;
}

void Vector::pop_back() {
    if (vector_size > 0) {
        vector_size--;
    }
}

JsonValue& Vector::at(size_t index) const {
    if (index >= vector_size) {
        throw out_of_range("Vector index out of range");
    }
    return data[index];
}

JsonValue& Vector::operator[](size_t index) const {
    return data[index];
}

size_t Vector::size() const {
    return vector_size;
}

void Vector::clear() {
    vector_size = 0;
}

Vector& Vector::operator=(const Vector& other) {
    if (this != &other) {
        delete[] data;
        
        vector_size = other.vector_size;
        vector_capacity = other.vector_capacity;
        data = new JsonValue[vector_capacity];
        
        for (size_t i = 0; i < vector_size; i++) {
            data[i] = other.data[i];
        }
    }
    return *this;
}
