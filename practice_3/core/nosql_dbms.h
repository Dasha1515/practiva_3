#ifndef NOSQL_DBMS_H
#define NOSQL_DBMS_H

#include "../structures/HashMap.h"
#include "../query/query_processor.h"
#include "file_manager.h"
#include <string>

using namespace std;

class NoSQLDBMS {
private:
    string generateId(const string& db_name);
    
public:
    bool insertDocument(const string& db_name, const string& collection_name, const string& document);
    bool findDocuments(const string& db_name, const string& collection_name, const string& query);
    bool findDocuments(const string& db_name, const string& collection_name, const string& query, int& found_count);
    bool deleteDocuments(const string& db_name, const string& collection_name, const string& query);
};

#endif
