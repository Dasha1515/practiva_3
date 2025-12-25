#include "file_manager.h"
#include "../query/json_parser.h"
#include <filesystem>
#include <iostream>
#include <sstream>
#include <cstring>

using namespace std;

string FileManager::getCollectionPath(const string& db_name, const string& collection_name) {
    return db_name + "/" + collection_name + ".json";
}

bool FileManager::saveCollection(const string& db_name, const string& collection_name, const HashMap& data) {
    error_code ec;
    filesystem::create_directories(db_name, ec);
    if (ec) {
        cerr << "Error creating directory '" << db_name << "': " << ec.message() << endl;
        return false;
    }
    
    string filename = getCollectionPath(db_name, collection_name);
    
    // Используем временный файл
    string temp_filename = filename + ".tmp";
    ofstream file(temp_filename);
    
    if (!file.is_open()) {
        cerr << "Error opening file for writing: " << temp_filename << endl;
        return false;
    }
    
    // Сохранение коллекции как json объект
    file << "{" << endl;
    
    size_t count = data.size();
    if (count > 0) {
        string* keys = new string[count];
        string* values = new string[count];
        data.getAllItems(keys, values, count);
        
        for (size_t i = 0; i < count; i++) {
            file << "  \"" << keys[i] << "\": " << values[i];
            if (i < count - 1) file << ",";
            file << endl;
        }
        
        delete[] keys;
        delete[] values;
    }
    
    file << "}" << endl;
    file.close();
    
    // Переименовываем временный файл
    if (rename(temp_filename.c_str(), filename.c_str()) != 0) {
        cerr << "Error renaming temp file: " << strerror(errno) << endl;
        // Пытаемся удалить временный файл
        remove(temp_filename.c_str());
        return false;
    }
    
    return true;
}

bool FileManager::loadCollection(const string& db_name, const string& collection_name, HashMap& data) {
    string filename = getCollectionPath(db_name, collection_name);
    
    ifstream file(filename);
    if (!file.is_open()) {
        // Файл не существует - это нормально, возвращаем пустую коллекцию
        return true;
    }
    
    stringstream buffer;
    buffer << file.rdbuf();
    string json_content = buffer.str();
    file.close();
    
    if (json_content.empty()) {
        return true;
    }
    
    // Парсинг коллекции
    JsonValue collection_json = JsonParser::parse(json_content);
    if (collection_json.getType() != JsonValue::OBJECT) {
        cerr << "Error: Invalid collection file format" << endl;
        return false;
    }
    
    JsonObject* collection_obj = collection_json.getObject();
    if (!collection_obj) {
        return false;
    }
    
    // Загрузка коллекций в hashmap
    for (size_t i = 0; i < collection_obj->size(); i++) {
        const string& key = collection_obj->getKey(i);
        JsonValue& doc_value = collection_obj->getValue(i);
        string doc_str = JsonParser::serialize(doc_value);
        
        if (!doc_str.empty() && doc_str != "null") {
            data.put(key, doc_str);
        }
    }
    
    return true;
}

bool FileManager::fileExists(const string& filename) {
    ifstream file(filename);
    return file.good();
}

bool FileManager::createDirectory(const string& path) {
    error_code ec;
    return filesystem::create_directories(path, ec);
}
