#include "log_collector.h"
#include "config_manager.h"
#include <iostream>
#include <csignal>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fstream>
#include <fcntl.h> 
using namespace std;

LogCollector* agent = nullptr;

void signalHandler(int signum) {
    if (agent) {
        cout << "Stopping SIEM Agent..." << endl;
        agent->stop();
    }
    exit(signum);
}

bool daemonize() {
    pid_t pid = fork();
    if (pid < 0) return false;
    if (pid > 0) exit(0);
    
    if (setsid() < 0) return false;
    
    pid = fork();
    if (pid < 0) return false;
    if (pid > 0) exit(0);
    
    chdir("/");
    
    close(STDIN_FILENO);
    close(STDOUT_FILENO);
    close(STDERR_FILENO);
    
    open("/dev/null", O_RDONLY);
    open("/dev/null", O_WRONLY);
    open("/dev/null", O_WRONLY);
    
    return true;
}

int main(int argc, char* argv[]) {
    bool run_as_daemon = false;
    string config_file = "agent_config.yaml";
    
    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--daemon" || arg == "-d") {
            run_as_daemon = true;
        } else if (arg == "--config" && i + 1 < argc) {
            config_file = argv[++i];
        } else if (arg == "--help") {
            cout << "SIEM Agent Usage:" << endl;
            cout << "  --daemon, -d    Run as daemon" << endl;
            cout << "  --config FILE   Config file (default: agent_config.yaml)" << endl;
            cout << "  --help          Show this help" << endl;
            return 0;
        }
    }
    
    if (run_as_daemon) {
        if (!daemonize()) {
            cerr << "Failed to daemonize" << endl;
            return 1;
        }
    }
    
    AgentConfig config;
    if (!ConfigManager::loadConfig(config_file, config)) {
        config.agent_id = "agent-" + string(getenv("HOSTNAME") ? getenv("HOSTNAME") : "unknown");
        config.server_host = "127.0.0.1";
        config.server_port = 8085;
        config.log_sources = {"auditd", "syslog", "bash_history"};
        config.send_interval = 30;
        config.batch_size = 100;
        
        ConfigManager::saveConfig(config_file, config);
        cout << "Created default config: " << config_file << endl;
    }
    
    cout << "Starting SIEM Agent with config:" << endl;
    cout << "  Agent ID: " << config.agent_id << endl;
    cout << "  Server: " << config.server_host << ":" << config.server_port << endl;
    cout << "  Sources: ";
    for (const auto& source : config.log_sources) {
        cout << source << " ";
    }
    cout << endl;
    cout << "  Send Interval: " << config.send_interval << " seconds" << endl;
    cout << "  Batch Size: " << config.batch_size << " events" << endl;
    
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    agent = new LogCollector(config.agent_id, config.server_host, config.server_port,
                           config.send_interval, config.batch_size);
    
    if (!agent->start()) {
        cerr << "Failed to start agent" << endl;
        return 1;
    }
    
    if (!run_as_daemon) {
        cout << "Agent running. Press Ctrl+C to stop." << endl;
        while (true) {
            pause();
        }
    } else {
        while (true) {
            sleep(60);
        }
    }
    
    delete agent;
    return 0;
}
