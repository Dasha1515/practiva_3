#ifndef NOSQL_SERVER_H
#define NOSQL_SERVER_H

#include <string>
#include <thread>
#include <mutex>
#include <map>
#include <atomic>
#include <vector>
#include "../structures/Queue.h"

using namespace std;

class NoSQLServer {
private:
    int server_fd;
    int port;
    atomic<bool> running;
    int num_workers;
    
    map<string, mutex> db_locks;
    mutex locks_mutex;

    RequestQueue write_queue;
    vector<thread> worker_threads;
    
    void handleClient(int client_fd);
    mutex& getDbLock(const string& db_name);
    void processWriteRequests();
    
    bool executeWriteRequest(const string& db_name, const string& request_json);
    
public:
    NoSQLServer(int port = 8089, int num_workers = 3);
    ~NoSQLServer();
    
    bool start();
    void stop();
    bool isRunning() const { return running; }
    int getPort() const { return port; }
};

#endif
