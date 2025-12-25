#include "log_collector.h"
#include <fstream>
#include <iostream>
#include <sys/stat.h>
#include <ctime>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <regex>
#include <cstdlib>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <pwd.h>

using namespace std;

JsonValue LogEvent::toJson() const {
    JsonObject* obj = new JsonObject();
    obj->set("timestamp", JsonValue(timestamp));
    obj->set("hostname", JsonValue(hostname));
    obj->set("source", JsonValue(source));
    obj->set("event_type", JsonValue(event_type));
    obj->set("severity", JsonValue(severity));
    if (!user.empty()) obj->set("user", JsonValue(user));
    if (!process.empty()) obj->set("process", JsonValue(process));
    if (!command.empty()) obj->set("command", JsonValue(command));
    obj->set("raw_log", JsonValue(raw_log));
    
    return JsonValue(obj);
}

LogCollector::LogCollector(const string& agent_id, const string& server_host, int server_port,
                           int send_interval, int batch_size)
    : agent_id(agent_id), server_host(server_host), server_port(server_port),
      send_interval(send_interval), batch_size(batch_size),
      running(false) {
    
    // Получаем hostname системы
    char hostname_buf[256];
    if (gethostname(hostname_buf, sizeof(hostname_buf)) == 0) {
        hostname = hostname_buf;
    } else {
        hostname = "unknown";
    }
}

LogCollector::~LogCollector() {
    stop();
}

bool LogCollector::start() {
    if (running) return false;
    
    running = true;
    
    // Запускаем поток сбора логов
    collection_thread = thread([this]() {
        while (running) {
            try {
                collectFromAuditd();
                collectFromSyslog();
                collectFromBashHistory();
            } catch (const exception& e) {
                cerr << "[ERROR] Exception in collection: " << e.what() << endl;
            }
            
            // Пауза между проверками
            this_thread::sleep_for(chrono::seconds(2));
        }
    });
    
    // Запускаем поток отправки
    sending_thread = thread([this]() {
        sendingLoop();
    });
    
    cout << "SIEM Agent started. Agent ID: " << agent_id << endl;
    return true;
}

void LogCollector::stop() {
    if (!running) return;
    
    running = false;
    
    if (collection_thread.joinable()) {
        collection_thread.join();
    }
    
    if (sending_thread.joinable()) {
        sending_thread.join();
    }
    
    cout << "SIEM Agent stopped." << endl;
}

// Чтение файла через sudo (для файлов с ограниченными правами)
vector<string> readFileViaSudo(const string& filepath) {
    vector<string> lines;
    string command = "sudo cat \"" + filepath + "\" 2>/dev/null";
    
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe) return lines;
    
    char buffer[4096];
    while (fgets(buffer, sizeof(buffer), pipe) != NULL) {
        string line(buffer);
        if (!line.empty() && line.back() == '\n') line.pop_back();
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) {
            lines.push_back(line);
        }
    }
    
    pclose(pipe);
    return lines;
}

void LogCollector::collectFromAuditd() {
    const string audit_path = "/var/log/audit/audit.log";
    
    // Используем sudo для чтения audit.log
    vector<string> lines = readFileViaSudo(audit_path);
    if (lines.empty()) {
        // auditd может быть отключен
        static bool warned = false;
        if (!warned) {
            warned = true;
        }
        return;
    }
    
    // Берём последние 100 строк максимум
    size_t start_idx = (lines.size() > 100) ? lines.size() - 100 : 0;
    int events_created = 0;
    
    for (size_t i = start_idx; i < lines.size(); i++) {
        const string& line = lines[i];
        
        if (!line.empty()) {
            LogEvent event;
            
            // Форматируем timestamp
            time_t now = time(nullptr);
            char time_buf[64];
            strftime(time_buf, sizeof(time_buf), "%Y-%m-%dT%H:%M:%S", localtime(&now));
            event.timestamp = time_buf;
            
            event.hostname = hostname;
            event.source = "auditd";
            event.raw_log = line;
            
            // Парсинг audit.log
            if (line.find("USER_LOGIN") != string::npos) {
                event.event_type = "user_login";
                event.severity = "medium";
            } else if (line.find("USER_CMD") != string::npos) {
                event.event_type = "user_command";
                event.severity = "low";
            } else if (line.find("SYSCALL") != string::npos) {
                event.event_type = "syscall";
                event.severity = "info";
            } else {
                event.event_type = "audit_event";
                event.severity = "info";
            }
            
            // Пытаемся извлечь пользователя
            size_t user_pos = line.find("auid=");
            if (user_pos != string::npos) {
                size_t start = user_pos + 5;
                size_t end = line.find(' ', start);
                if (end != string::npos) {
                    event.user = line.substr(start, end - start);
                }
            }
            
            lock_guard<mutex> lock(buffer_mutex);
            event_buffer.push(event);
            events_created++;
        }
    }
}

void LogCollector::collectFromSyslog() {
    vector<string> syslog_files = {"/var/log/syslog", "/var/log/auth.log"};
    
    for (const auto& filepath : syslog_files) {
        // Читаем через sudo
        vector<string> lines = readFileViaSudo(filepath);
        if (lines.empty()) {
            continue;
        }
        
        // Берём последние 50 строк максимум
        size_t start_idx = (lines.size() > 50) ? lines.size() - 50 : 0;
        int events_created = 0;
        
        for (size_t i = start_idx; i < lines.size(); i++) {
            const string& line = lines[i];
            
            if (!line.empty()) {
                LogEvent event;
                
                // Форматируем timestamp
                time_t now = time(nullptr);
                char time_buf[64];
                strftime(time_buf, sizeof(time_buf), "%Y-%m-%dT%H:%M:%S", localtime(&now));
                event.timestamp = time_buf;
                
                event.hostname = hostname;
                event.source = "syslog";
                event.raw_log = line;
                
                // Парсинг syslog - УНИВЕРСАЛЬНЫЙ для любого формата
                string line_lower = line;
                transform(line_lower.begin(), line_lower.end(), line_lower.begin(), ::tolower);
                
                if (line_lower.find("failed password") != string::npos) {
                    event.event_type = "auth_failed";
                    event.severity = "high";
                    
                    // Извлекаем пользователя
                    size_t for_pos = line_lower.find("for ");
                    if (for_pos != string::npos) {
                        size_t start = for_pos + 4;
                        size_t end = line.find(' ', start);
                        if (end != string::npos) {
                            event.user = line.substr(start, end - start);
                        }
                    }
                } 
                else if (line_lower.find("accepted password") != string::npos) {
                    event.event_type = "auth_success";
                    event.severity = "medium";
                    
                    // Извлекаем пользователя
                    size_t for_pos = line_lower.find("for ");
                    if (for_pos != string::npos) {
                        size_t start = for_pos + 4;
                        size_t end = line.find(' ', start);
                        if (end != string::npos) {
                            event.user = line.substr(start, end - start);
                        }
                    }
                }
                else if (line_lower.find("sudo:") != string::npos) {
                    event.event_type = "sudo_command";
                    event.severity = "medium";
                    
                    // Пытаемся извлечь пользователя из различных форматов
                    // Формат: "sudo:    user : TTY=" или "sudo: user :"
                    size_t sudo_pos = line_lower.find("sudo:");
                    if (sudo_pos != string::npos) {
                        size_t user_start = line.find_first_not_of(" :", sudo_pos + 5);
                        if (user_start != string::npos) {
                            size_t user_end = line.find(" :", user_start);
                            if (user_end != string::npos) {
                                event.user = line.substr(user_start, user_end - user_start);
                            }
                        }
                    }
                }
                else if (line_lower.find("pam_unix") != string::npos && 
                        (line_lower.find("session opened") != string::npos || 
                         line_lower.find("session closed") != string::npos)) {
                    event.event_type = "session_event";
                    event.severity = "info";
                    
                    size_t user_pos = line_lower.find("for user ");
                    if (user_pos != string::npos) {
                        size_t start = user_pos + 9;
                        size_t end = line.find(' ', start);
                        if (end == string::npos) end = line.length();
                        event.user = line.substr(start, end - start);
                    }
                }
                else {
                    // Любое другое событие из syslog
                    event.event_type = "system_event";
                    event.severity = "info";
                }
                
                lock_guard<mutex> lock(buffer_mutex);
                event_buffer.push(event);
                events_created++;
            }
        }
    }
}

void LogCollector::collectFromBashHistory() {
    // Прямой путь к файлу (агент запущен через sudo, root может читать)
    string bash_path = "/home/dasha/.bash_history";
    
    // Вариант 1: Пробуем открыть напрямую (root может)
    ifstream file(bash_path);
    if (file.is_open()) {
        // Читаем последние 20 команд
        vector<string> lines;
        string line;
        
        while (getline(file, line)) {
            if (!line.empty()) lines.push_back(line);
        }
        file.close();
        
        // Берём последние 20 команд
        size_t start_idx = (lines.size() > 20) ? lines.size() - 20 : 0;
        int events_created = 0;
        
        for (size_t i = start_idx; i < lines.size(); i++) {
            const string& cmd = lines[i];
            
            if (!cmd.empty() && cmd.length() > 2) { // Игнорируем очень короткие команды
                LogEvent event;
                
                time_t now = time(nullptr);
                char time_buf[64];
                strftime(time_buf, sizeof(time_buf), "%Y-%m-%dT%H:%M:%S", localtime(&now));
                event.timestamp = time_buf;
                
                event.hostname = hostname;
                event.source = "bash_history";
                event.event_type = "user_command";
                event.severity = "low";
                event.user = "dasha";
                event.command = cmd;
                event.raw_log = cmd;
                
                lock_guard<mutex> lock(buffer_mutex);
                event_buffer.push(event);
                events_created++;
            }
        }
        
        return;
    }
    
    // Вариант 2: Пробуем через cat (если не открылся напрямую)
    string command = "cat \"" + bash_path + "\" 2>/dev/null";
    
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe) {
        return;
    }
    
    vector<string> lines;
    char buffer[4096];
    while (fgets(buffer, sizeof(buffer), pipe) != NULL) {
        string line(buffer);
        if (!line.empty() && line.back() == '\n') line.pop_back();
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) {
            lines.push_back(line);
        }
    }
    pclose(pipe);
    
    if (lines.empty()) {
        return;
    }
    
    // Берём последние 20 команд
    size_t start_idx = (lines.size() > 20) ? lines.size() - 20 : 0;
    int events_created = 0;
    
    for (size_t i = start_idx; i < lines.size(); i++) {
        const string& cmd = lines[i];
        
        if (!cmd.empty() && cmd.length() > 2) {
            LogEvent event;
            
            time_t now = time(nullptr);
            char time_buf[64];
            strftime(time_buf, sizeof(time_buf), "%Y-%m-%dT%H:%M:%S", localtime(&now));
            event.timestamp = time_buf;
            
            event.hostname = hostname;
            event.source = "bash_history";
            event.event_type = "user_command";
            event.severity = "low";
            event.user = "dasha";
            event.command = cmd;
            event.raw_log = cmd;
            
            lock_guard<mutex> lock(buffer_mutex);
            event_buffer.push(event);
            events_created++;
        }
    }
}

void LogCollector::sendingLoop() {
    while (running) {
        this_thread::sleep_for(chrono::seconds(send_interval));
        
        vector<LogEvent> batch;
        
        // Берём события из буфера
        {
            lock_guard<mutex> lock(buffer_mutex);
            size_t count = min((size_t)batch_size, event_buffer.size());
            for (size_t i = 0; i < count; i++) {
                if (!event_buffer.empty()) {
                    batch.push_back(event_buffer.front());
                    event_buffer.pop();
                }
            }
        }
        
        if (!batch.empty()) {
            if (!sendEventsToDB(batch)) {
                // Если отправка не удалась, возвращаем события в буфер
                lock_guard<mutex> lock(buffer_mutex);
                for (const auto& event : batch) {
                    event_buffer.push(event);
                }
            }
        }
    }
}

bool LogCollector::sendEventsToDB(const vector<LogEvent>& events) {
    if (events.empty()) return true;
    
    cout << "Sending " << events.size() << " events to DB at " 
         << server_host << ":" << server_port << endl;
    
    // Создаём JSON для отправки
    JsonObject* root_obj = new JsonObject();
    root_obj->set("agent_id", JsonValue(agent_id));
    
    time_t now = time(nullptr);
    char time_buf[64];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%dT%H:%M:%S", localtime(&now));
    root_obj->set("timestamp", JsonValue(string(time_buf)));
    
    JsonArray* events_array = new JsonArray();
    for (const auto& event : events) {
        events_array->add(event.toJson());
    }
    root_obj->set("events", JsonValue(events_array));
    
    JsonValue root_val(root_obj);
    
    // Формируем полный запрос
    JsonObject* request_obj = new JsonObject();
    request_obj->set("database", JsonValue("security_db"));
    request_obj->set("operation", JsonValue("insert"));
    
    JsonObject* query_obj = new JsonObject();
    query_obj->set("collection", JsonValue("security_events"));
    request_obj->set("query", JsonValue(query_obj));
    
    JsonArray* data_array = new JsonArray();
    data_array->add(root_val);
    request_obj->set("data", JsonValue(data_array));
    
    JsonValue request_val(request_obj);
    string request_json = JsonParser::serialize(request_val);
    
    cout << "Request JSON (truncated): " << request_json.substr(0, 200) << "..." << endl;
    
    // Создаём TCP соединение с сервером БД
    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0) {
        cerr << "Socket creation error: " << strerror(errno) << endl;
        return false;
    }
    
    // Устанавливаем таймаут
    struct timeval timeout;
    timeout.tv_sec = 5;
    timeout.tv_usec = 0;
    setsockopt(sock_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(sock_fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    
    sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(server_port);
    
    if (inet_pton(AF_INET, server_host.c_str(), &server_addr.sin_addr) <= 0) {
        cerr << "Invalid address: " << server_host << endl;
        close(sock_fd);
        return false;
    }
    
    if (connect(sock_fd, (sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        cerr << "Connection failed to " << server_host << ":" << server_port 
             << " - " << strerror(errno) << endl;
        close(sock_fd);
        return false;
    }
    
    // Отправляем запрос
    ssize_t bytes_sent = write(sock_fd, request_json.c_str(), request_json.length());
    if (bytes_sent < 0) {
        cerr << "Write failed: " << strerror(errno) << endl;
        close(sock_fd);
        return false;
    }
    
    // Читаем ответ
    char buffer[4096];
    ssize_t bytes_read = read(sock_fd, buffer, sizeof(buffer) - 1);
    
    if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        cout << "Server response: " << buffer << endl;
    } else if (bytes_read == 0) {
        cout << "Server closed connection" << endl;
    } else {
        cerr << "Read failed: " << strerror(errno) << endl;
    }
    
    close(sock_fd);
    
    return bytes_read > 0;
}
