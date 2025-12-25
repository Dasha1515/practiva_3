/#include "core/nosql_dbms.h"
#include <iostream>
#include <string>

using namespace std;

int main(int argc, char* argv[]) {
    if (argc < 4) {
        cout << "Usage: " << argv[0] << " <database> <operation> <query>" << endl;
        cout << "Operations: insert, find, delete" << endl;
        cout << "Examples:" << endl;
        cout << "  " << argv[0] << " mydb insert '{\"name\": \"Alice\", \"age\": 25}'" << endl;
        cout << "  " << argv[0] << " mydb find '{\"age\": 25}'" << endl;
        cout << "  " << argv[0] << " mydb delete '{\"name\": {\"$like\": \"A%\"}}'" << endl;
        return 1;
    }
    
    string db_name = argv[1];
    string operation = argv[2];
    string query = argv[3];
    
    // Используем фиксированное имя коллекции как указано в задании
    string collection_name = "default";
    
    NoSQLDBMS dbms;
    
    if (operation == "insert") {
        if (dbms.insertDocument(db_name, collection_name, query)) {
            return 0;
        } else {
            cerr << "Failed to insert document" << endl;
            return 1;
        }
    } else if (operation == "find") {
        if (dbms.findDocuments(db_name, collection_name, query)) {
            return 0;
        } else {
            cerr << "No documents found or error occurred" << endl;
            return 1;
        }
    } else if (operation == "delete") {
        if (dbms.deleteDocuments(db_name, collection_name, query)) {
            return 0;
        } else {
            cerr << "Failed to delete documents or no documents matched" << endl;
            return 1;
        }
    } else {
        cout << "Unknown operation: " << operation << endl;
        cout << "Supported operations: insert, find, delete" << endl;
        return 1;
    }
}

