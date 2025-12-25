#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H

#include "../structures/HashMap.h"
#include <string>
#include <fstream>
#include <filesystem> 

using namespace std;

class FileManager {
public:
    static bool saveCollection(const string& db_name, const string& collection_name, const HashMap& data);
    static bool loadCollection(const string& db_name, const string& collection_name, HashMap& data);
    static bool fileExists(const string& filename);
    static bool createDirectory(const string& path);
    
private:
    static string getCollectionPath(const string& db_name, const string& collection_name);
};
#endif

