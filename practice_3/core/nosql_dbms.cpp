#include "nosql_dbms.h"
#include <iostream>
#include <chrono>
#include <random>
#include <atomic>
#include <sstream>

using namespace std;

string NoSQLDBMS::generateId(const string& db_name) {
    static atomic<size_t> counter{0};
    auto now = chrono::steady_clock::now();
    auto timestamp = chrono::duration_cast<chrono::microseconds>(
        now.time_since_epoch()).count();
    
    static random_device rd;
    static mt19937 gen(rd());
    static uniform_int_distribution<int> dis(1000, 9999);
    
    return "doc_" + db_name + "_" + to_string(++counter) + "_" + 
           to_string(timestamp) + "_" + to_string(dis(gen));
}

bool NoSQLDBMS::insertDocument(const string& db_name, const string& collection_name, const string& document) {
    HashMap collection;
    
    if (!FileManager::loadCollection(db_name, collection_name, collection)) {
        // Если коллекция не существует, создаем новую
        cout << "Creating new collection: " << collection_name << endl;
    }
    
    JsonValue doc_obj;
    try {
        doc_obj = JsonParser::parse(document);
    } catch (...) {
        cout << "Error: Failed to parse JSON document" << endl;
        return false;
    }
    
    if (doc_obj.getType() != JsonValue::OBJECT) {
        cout << "Error: Invalid JSON document - expected object" << endl;
        return false;
    }
    
    string doc_id = generateId(db_name);
    
    JsonObject* obj = doc_obj.getObject();
    if (!obj) {
        cout << "Error: Failed to get document object" << endl;
        return false;
    }
   
    // Добавляем или обновляем поле _id
    obj->set("_id", JsonValue(doc_id));
    
    // Добавляем системные поля
    auto now = chrono::system_clock::now();
    auto timestamp = chrono::duration_cast<chrono::milliseconds>(
        now.time_since_epoch()).count();
    
    obj->set("_created_at", JsonValue(static_cast<double>(timestamp)));
    obj->set("_updated_at", JsonValue(static_cast<double>(timestamp)));
    obj->set("_database", JsonValue(db_name));
    obj->set("_collection", JsonValue(collection_name));
    
    string full_document;
    try {
        full_document = JsonParser::serialize(doc_obj);
    } catch (...) {
        cout << "Error: Failed to serialize document" << endl;
        return false;
    }
    
    if (full_document.empty() || full_document == "null") {
        cout << "Error: Empty document after serialization" << endl;
        return false;
    }
    
    // Сохранение документа в коллекции
    collection.put(doc_id, full_document);
    
    if (FileManager::saveCollection(db_name, collection_name, collection)) {
        cout << "Document inserted successfully. ID: " << doc_id << endl;
        return true;
    } else {
        cout << "Error: Failed to save collection" << endl;
        return false;
    }
}

// Старая версия для совместимости
bool NoSQLDBMS::findDocuments(const string& db_name, const string& collection_name, const string& query) {
    int found_count = 0;
    return findDocuments(db_name, collection_name, query, found_count);
}

// Новая версия с подсчетом
bool NoSQLDBMS::findDocuments(const string& db_name, const string& collection_name, const string& query, int& found_count) {
    HashMap collection;
    
    if (!FileManager::loadCollection(db_name, collection_name, collection)) {
        cout << "Collection not found or empty." << endl;
        found_count = 0;
        return false;
    }
    
    JsonValue query_obj = JsonParser::parse(query);
    if (query_obj.getType() != JsonValue::OBJECT) {
        cout << "Invalid query format." << endl;
        found_count = 0;
        return false;
    }
    
    // Поддерживаем два формата запроса
    JsonValue filter_obj;
    if (query_obj.getType() == JsonValue::OBJECT) {
        JsonObject* query_obj_ptr = query_obj.getObject();
        if (query_obj_ptr->contains("filter")) {
            filter_obj = query_obj_ptr->get("filter");
        } else {
            filter_obj = query_obj;
        }
    }
    
    size_t count = collection.size();
    if (count == 0) {
        cout << "Collection is empty." << endl;
        found_count = 0;
        return false;
    }
    
    cout << "Searching in collection: " << collection_name << " (" << count << " documents)" << endl;
    
    string* keys = new string[count];
    string* values = new string[count];
    collection.getAllItems(keys, values, count);
    
    bool found = false;
    found_count = 0;
    
    for (size_t i = 0; i < count; i++) {
        JsonValue doc_obj = JsonParser::parse(values[i]);
        if (doc_obj.getType() == JsonValue::OBJECT && QueryProcessor::matchesQuery(doc_obj, filter_obj)) {
            cout << "Found document [" << (found_count + 1) << "]: " << values[i] << endl;
            found = true;
            found_count++;
        }
    }
    
    delete[] keys;
    delete[] values;
    
    if (!found) {
        cout << "No documents found matching the query." << endl;
    } else {
        cout << "Total found: " << found_count << " documents" << endl;
    }
    
    return found;
}

bool NoSQLDBMS::deleteDocuments(const string& db_name, const string& collection_name, const string& query) {
    HashMap collection;
    
    if (!FileManager::loadCollection(db_name, collection_name, collection)) {
        cout << "Collection not found." << endl;
        return false;
    }
    
    JsonValue query_obj = JsonParser::parse(query);
    if (query_obj.getType() != JsonValue::OBJECT) {
        cout << "Invalid query format." << endl;
        return false;
    }
    
    // Поддерживаем два формата запроса
    JsonValue filter_obj;
    if (query_obj.getType() == JsonValue::OBJECT) {
        JsonObject* query_obj_ptr = query_obj.getObject();
        if (query_obj_ptr->contains("filter")) {
            filter_obj = query_obj_ptr->get("filter");
        } else {
            filter_obj = query_obj;
        }
    }
    
    size_t count = collection.size();
    if (count == 0) {
        cout << "Collection is empty." << endl;
        return false;
    }
    
    cout << "Deleting from collection: " << collection_name << " (" << count << " documents)" << endl;
    
    string* keys = new string[count];
    string* values = new string[count];
    collection.getAllItems(keys, values, count);
    
    int deleted_count = 0;
    for (size_t i = 0; i < count; i++) {
        JsonValue doc_obj = JsonParser::parse(values[i]);
        if (doc_obj.getType() == JsonValue::OBJECT && QueryProcessor::matchesQuery(doc_obj, filter_obj)) {
            if (collection.remove(keys[i])) {
                deleted_count++;
            }
        }
    }
    
    delete[] keys;
    delete[] values;
    
    if (deleted_count > 0) {
        if (FileManager::saveCollection(db_name, collection_name, collection)) {
            cout << "Deleted " << deleted_count << " documents." << endl;
            return true;
        } else {
            cout << "Failed to save collection after deletion" << endl;
            return false;
        }
    } else {
        cout << "No documents found matching the query" << endl;
        return false;
    }
}
