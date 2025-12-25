#include "config_manager.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>

using namespace std;

//загрузка конфигурации из файла
bool ConfigManager::loadConfig(const string& filename, AgentConfig& config) {
    ifstream file(filename);
    if (!file.is_open()) {
        cerr << "Cannot open config file: " << filename << endl;
        return false;
    }
    
    string line;
    string current_section = "";
   
    while (getline(file, line)) {
	//удаление комментариев
        size_t comment_pos = line.find('#');
        if (comment_pos != string::npos) {
            line = line.substr(0, comment_pos);
        }
        
        line.erase(0, line.find_first_not_of(" \t"));
        line.erase(line.find_last_not_of(" \t") + 1);
        
        if (line.empty()) continue;
        
        if (line.back() == ':') {
            current_section = line.substr(0, line.length() - 1);
            current_section.erase(current_section.find_last_not_of(" \t") + 1);
            continue;
        }
        //обработка ключ : значение
        size_t pos = line.find(':');
        if (pos != string::npos) {
            string key = line.substr(0, pos);
            string value = line.substr(pos + 1);
            //убираем пробелы
            key.erase(0, key.find_first_not_of(" \t"));
            key.erase(key.find_last_not_of(" \t") + 1);
            
            value.erase(0, value.find_first_not_of(" \t"));
            value.erase(value.find_last_not_of(" \t") + 1);
            //убираем кавычки
            if (!value.empty() && value.front() == '"' && value.back() == '"') {
                value = value.substr(1, value.length() - 2);
            }
            //обработка секций
            if (current_section == "server") {
                if (key == "host") {
                    config.server_host = value;
                } else if (key == "port") {
                    config.server_port = stoi(value);
                }
            } 
            else if (current_section == "logging") {
                if (key == "agent_id") {
                    config.agent_id = value;
                } else if (key == "send_interval") {
                    config.send_interval = stoi(value);
                } else if (key == "batch_size") {
                    config.batch_size = stoi(value);
                } else if (key == "sources") {
                    if (value.empty()) {
                        streampos current_pos = file.tellg();
                        string next_line;
                        
                        while (getline(file, next_line)) {
                            size_t comment_pos = next_line.find('#');
                            if (comment_pos != string::npos) {
                                next_line = next_line.substr(0, comment_pos);
                            }
                            
                            next_line.erase(0, next_line.find_first_not_of(" \t"));
                            
                            if (next_line.empty()) continue;
                            
                            if (next_line.find("- ") == 0) {
                                string source = next_line.substr(2);
                                source.erase(0, source.find_first_not_of(" \t"));
                                source.erase(source.find_last_not_of(" \t") + 1);
                                if (!source.empty() && source.front() == '"' && source.back() == '"') {
                                    source = source.substr(1, source.length() - 2);
                                }
                                config.log_sources.push_back(source);
                            } else {
                                file.seekg(current_pos);
                                break;
                            }
                            current_pos = file.tellg();
                        }
                    } else {
                        stringstream ss(value);
                        string source;
                        while (getline(ss, source, ',')) {
                            source.erase(0, source.find_first_not_of(" \t"));
                            source.erase(source.find_last_not_of(" \t") + 1);
                            if (!source.empty()) {
                                config.log_sources.push_back(source);
                            }
                        }
                    }
                }
            }
        }
    }
    
    file.close();
    
    if (config.log_sources.empty()) {
        config.log_sources = {"auditd", "syslog", "bash_history"};
    }
    
    return true;
}

bool ConfigManager::saveConfig(const string& filename, const AgentConfig& config) {
    ofstream file(filename);
    if (!file.is_open()) return false;
    
    file << "# SIEM Agent Configuration" << endl;
    file << "server:" << endl;
    file << "  host: \"" << config.server_host << "\"" << endl;
    file << "  port: " << config.server_port << endl;
    file << endl;
    file << "logging:" << endl;
    file << "  agent_id: \"" << config.agent_id << "\"" << endl;
    file << "  sources:" << endl;
    for (const auto& source : config.log_sources) {
        file << "    - " << source << endl;
    }
    file << "  send_interval: " << config.send_interval << endl;
    file << "  batch_size: " << config.batch_size << endl;
    
    file.close();
    return true;
}
