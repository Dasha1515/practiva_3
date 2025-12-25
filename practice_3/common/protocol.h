#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <string>

using namespace std;

struct Request {
    string database;
    string operation;
    string query;
    string data;
};

struct Response {
    string status;
    string message;
    string data;
    int count;
};

#endif
