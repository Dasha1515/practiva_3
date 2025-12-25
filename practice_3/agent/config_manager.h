#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include <string>
#include <vector>
#include <map>

using namespace std;

struct AgentConfig {
    string server_host;
    int server_port;
    string agent_id;
    vector<string> log_sources;
    int send_interval;
    int batch_size;
    
    AgentConfig() : server_port(8085), send_interval(30), batch_size(100) {
        server_host = "127.0.0.1";
    }
};

class ConfigManager {
public:
    static bool loadConfig(const string& filename, AgentConfig& config);
    static bool saveConfig(const string& filename, const AgentConfig& config);
};

#endif
