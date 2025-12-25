#ifndef NOSQL_CLIENT_H
#define NOSQL_CLIENT_H

#include <string>

using namespace std;

class NoSQLClient {
private:
    string host;
    int port;
    string current_database;
    
    bool connect(int& sock_fd);
    
public:
    NoSQLClient(const string& host = "localhost", int port = 8089, const string& database = "");
    
    bool sendRequest(const string& operation, const string& data = "", const string& query = "{}");
    bool sendRequestInteractive();
    
    void setDatabase(const string& database);
};

#endif
