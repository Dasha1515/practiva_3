#include "nosql_server.h"
#include <iostream>
#include <csignal>
#include <thread>

using namespace std;

NoSQLServer* server = nullptr;

void signalHandler(int signum) {
    if (server) {
        server->stop();
    }
    exit(signum);
}

int main(int argc, char* argv[]) {
    int port = 8089;
    int workers = 3;
    
    if (argc > 1) {
        port = stoi(argv[1]);
    }
    
    if (argc > 2) {
        workers = stoi(argv[2]);
    }
    
    signal(SIGINT, signalHandler);
    
    server = new NoSQLServer(port, workers);
    if (server->start()) {
        while (server->isRunning()) {
            this_thread::sleep_for(chrono::seconds(1));
        }
    }
    
    delete server;
    return 0;
}
