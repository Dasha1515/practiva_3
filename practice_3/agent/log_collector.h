#ifndef LOG_COLLECTOR_H
#define LOG_COLLECTOR_H

#include <string>
#include <vector>
#include <queue>
#include <mutex>
#include <thread>
#include <atomic>
#include <map>
#include <chrono>
#include "../common/protocol.h"
#include "../query/json_parser.h"
#include "../query/query_processor.h"

using namespace std;

struct LogEvent {
    string timestamp;
    string hostname;
    string source;
    string event_type;
    string severity;
    string user;
    string process;
    string command;
    string raw_log;
    
    JsonValue toJson() const;
};

class LogCollector {
private:
    string agent_id;
    queue<LogEvent> event_buffer;
    mutex buffer_mutex;
    atomic<bool> running;
    thread collection_thread;
    thread sending_thread;
    
    string hostname;
    
    // Сетевой клиент
    string server_host;
    int server_port;
    int send_interval;
    int batch_size;
    
    void collectFromAuditd();
    void collectFromSyslog();
    void collectFromBashHistory();
    void sendingLoop();
    
public:
    LogCollector(const string& agent_id, const string& server_host, int server_port, 
                 int send_interval = 30, int batch_size = 100);
    ~LogCollector();
    
    bool start();
    void stop();
    bool sendEventsToDB(const vector<LogEvent>& events);
};

#endif
