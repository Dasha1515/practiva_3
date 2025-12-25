#include "nosql_client.h"
#include "../common/protocol.h"
#include "../query/json_parser.h"
#include <iostream>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sstream>
#include <regex>
#include <vector>
#include <algorithm>

#define BUFFER_SIZE 4096
#define CONNECTION_TIMEOUT_SEC 10 
#define RESPONSE_TIMEOUT_SEC 30

using namespace std;

NoSQLClient::NoSQLClient(const string& host, int port, const string& database) 
    : host(host), port(port), current_database(database) {}

//подключение к серверу   
bool NoSQLClient::connect(int& sock_fd) {
    sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0) {
        return false;
    }
    
    //структура для таймаута
    struct timeval timeout;
    timeout.tv_sec = CONNECTION_TIMEOUT_SEC;
    timeout.tv_usec = 0;
    
    //установка таймаутов на сокет
    setsockopt(sock_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(sock_fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    
    sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    
    string connect_host = (host == "localhost") ? "127.0.0.1" : host;
    if (inet_pton(AF_INET, connect_host.c_str(), &server_addr.sin_addr) <= 0) {
        close(sock_fd);
        return false;
    }
    //установка соединения
    if (::connect(sock_fd, (sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        close(sock_fd);
        return false;
    }
    
    return true;
}

//отправка запроса на сервер
bool NoSQLClient::sendRequest(const string& operation, const string& data, const string& query) {
    if (current_database.empty() && operation != "use") {
        cout << "Ошибка: База данных не выбрана. Используйте 'USE имя_базы' сначала." << endl;
        return false;
    }
    
    int sock_fd;
    if (!connect(sock_fd)) {
        cout << "Ошибка подключения к серверу" << endl;
        return false;
    }
    
    string request = "{";
    request += "\"database\":\"" + current_database + "\",";
    request += "\"operation\":\"" + operation + "\",";
    
    if (!data.empty()) {
        request += "\"data\":" + data + ",";
    }
    
    if (!query.empty() && query != "{}") {
        request += "\"query\":" + query;
    } else {
        if (request.back() == ',') {
            request.pop_back();
        }
    }
    
    request += "}";
    
    cout << "[DEBUG] Отправка запроса: " << request.substr(0, 200) << "..." << endl;
    
    //установка таймаутов на получение ответа
    struct timeval timeout;
    timeout.tv_sec = RESPONSE_TIMEOUT_SEC;
    timeout.tv_usec = 0;
    setsockopt(sock_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    
    if (write(sock_fd, request.c_str(), request.length()) < 0) {
        close(sock_fd);
        return false;
    }
    
    char buffer[BUFFER_SIZE];
    ssize_t bytes_read = read(sock_fd, buffer, BUFFER_SIZE - 1);
    
    if (bytes_read <= 0) {
        close(sock_fd);
        return false;
    }
    
    buffer[bytes_read] = '\0';
    
    cout << "[DEBUG] Получен ответ (" << bytes_read << " байт): " 
         << string(buffer).substr(0, 200) << "..." << endl;
    
    try {
        JsonValue resp_json = JsonParser::parse(buffer);
        if (resp_json.getType() == JsonValue::OBJECT) {
            JsonObject* obj = resp_json.getObject();
            
            string status = "error";
            if (obj->contains("status")) {
                JsonValue status_val = obj->get("status");
                if (status_val.getType() == JsonValue::STRING) {
                    status = status_val.getString();
                }
            }
            
            string message = "";
            if (obj->contains("message")) {
                JsonValue msg_val = obj->get("message");
                if (msg_val.getType() == JsonValue::STRING) {
                    message = msg_val.getString();
                }
            }
            
            if (obj->contains("data")) {
                JsonValue data_val = obj->get("data");
                string data_str = JsonParser::serialize(data_val);
                if (data_str != "[]" && data_str != "{}" && data_str != "null") {
                    cout << data_str << endl;
                }
            }
            
            if (obj->contains("count")) {
                JsonValue count_val = obj->get("count");
                if (count_val.getType() == JsonValue::NUMBER) {
                    int count = count_val.getNumber();
                    if (count > 0 && operation == "find") {
                        cout << "Найдено документов: " << count << endl;
                    }
                }
            }
            
            close(sock_fd);
            
            if (operation == "insert" && status == "success") {
                cout << "Документ успешно добавлен в очередь" << endl;
            } else if (operation == "delete" && status == "success") {
                cout << "Запрос на удаление отправлен в очередь" << endl;
            }
            
            return status == "success";
        }
    } catch (...) {
        
        cout << string(buffer).substr(0, 500) << endl;
    }
    
    close(sock_fd);
    return false;
}

//установка текущей бд
void NoSQLClient::setDatabase(const string& database) {
    current_database = database;
    cout << "Текущая база данных: " << current_database << endl;
}

string fixJsonString(const string& json_str) {
    string result = json_str;
    
    // Убираем пробелы в начале и конце
    result = regex_replace(result, regex("^\\s+|\\s+$"), "");
    
    if (result.empty()) {
        return "{}";
    }
    
    // Удаляем точку с запятой
    if (!result.empty() && result.back() == ';') {
        result.pop_back();
        
        result = regex_replace(result, regex("^\\s+|\\s+$"), "");
    }
    
    //строка в круглых скобках
    if (result.front() == '(' && result.back() == ')') {
        result.front() = '{';
        result.back() = '}';
    }
    
    //обёрнут ли в фигурные скобки
    bool has_braces = (result.front() == '{' && result.back() == '}');
    
    
    if (!has_braces && result.find('=') != string::npos) {
        
        vector<string> pairs;
        string current;
        
       
        size_t start = 0;
        for (size_t i = 0; i <= result.length(); i++) {
            if (i == result.length() || (result[i] == ' ' && i > 0 && result[i-1] != '\\')) {
                if (!current.empty()) {
                    pairs.push_back(current);
                    current.clear();
                }
            } else {
                current += result[i];
            }
        }
        if (!current.empty()) {
            pairs.push_back(current);
        }
        
        
        result = "{";
        for (size_t i = 0; i < pairs.size(); i++) {
            size_t eq_pos = pairs[i].find('=');
            if (eq_pos != string::npos) {
                string key = pairs[i].substr(0, eq_pos);
                string value = pairs[i].substr(eq_pos + 1);
                
                // Убираем пробелы
                key = regex_replace(key, regex("^\\s+|\\s+$"), "");
                value = regex_replace(value, regex("^\\s+|\\s+$"), "");
                
                // Удаляем возможные кавычки
                if (!key.empty() && key.front() == '"' && key.back() == '"') {
                    key = key.substr(1, key.length() - 2);
                }
                if (!value.empty() && value.front() == '"' && value.back() == '"') {
                    value = value.substr(1, value.length() - 2);
                }
                
                result += "\"" + key + "\":\"" + value + "\"";
                if (i < pairs.size() - 1) result += ",";
            }
        }
        result += "}";
        has_braces = true;
    }
    
  
    if (!has_braces && result.front() != '{') {
        result = "{" + result + "}";
    }
    
   
    bool in_string = false;
    bool escaped = false;
    for (size_t i = 0; i < result.length(); i++) {
        char c = result[i];
        
        if (escaped) {
            escaped = false;
            continue;
        }
        
        if (c == '\\') {
            escaped = true;
        } else if (c == '"') {
            in_string = !in_string;
        } else if (c == '\'' && !in_string) {
            result[i] = '"';
        }
    }
    
    try {
        regex key_pattern("([{,][\\s]*)([a-zA-Z_][a-zA-Z0-9_]*)([\\s]*:)");
        result = regex_replace(result, key_pattern, "$1\"$2\"$3");
    } catch (...) {
        // Если ошибка в regex, просто пропускаем
    }
    
    return result;
}

bool NoSQLClient::sendRequestInteractive() {
    string line;
    cout << "NoSQL Клиент запущен. Доступные команды: USE, INSERT, FIND, DELETE, QUIT, HELP" << endl;
    cout << "Формат команд:" << endl;
    cout << "  USE database_name" << endl;
    cout << "  INSERT collection_name {json_data}" << endl;
    cout << "  FIND collection_name {filter_json}" << endl;
    cout << "  DELETE collection_name {filter_json}" << endl;
    cout << "  QUIT - выход" << endl;
    
    while (true) {
        cout << "> ";
        if (!getline(cin, line)) {
            break;
        }
        
        line = regex_replace(line, regex("^\\s+|\\s+$"), "");
        if (line.empty()) continue;
        
        string upper_line = line;
        transform(upper_line.begin(), upper_line.end(), upper_line.begin(), ::toupper);
        
        if (upper_line == "QUIT" || upper_line == "EXIT") {
            cout << "Завершение работы" << endl;
            break;
        }
        
        if (upper_line == "HELP") {
            cout << "========================================" << endl;
            cout << "Доступные команды: USE, INSERT, FIND, DELETE, QUIT" << endl;
            cout << "Формат:" << endl;
            cout << "  USE database_name - выбор базы данных" << endl;
            cout << "  INSERT collection_name {json} - вставка документа" << endl;
            cout << "  FIND collection_name {filter} - поиск документов" << endl;
            cout << "    Поддерживаемые форматы фильтров:" << endl;
            cout << "      {} - все документы" << endl;
            cout << "      {\"ключ\":\"значение\"} - стандартный JSON" << endl;
            cout << "      {'ключ':'значение'} - одинарные кавычки" << endl;
            cout << "      ключ=значение - упрощённый синтаксис" << endl;
            cout << "      ключ1=знач1 ключ2=знач2 - несколько условий" << endl;
            cout << "    Примеры:" << endl;
            cout << "      FIND security_events {}" << endl;
            cout << "      FIND security_events {\"source\":\"syslog\"}" << endl;
            cout << "      FIND security_events source=syslog" << endl;
            cout << "      FIND security_events severity=high source=auditd" << endl;
            cout << "  DELETE collection_name {filter} - удаление документов" << endl;
            cout << "    ВНИМАНИЕ: DELETE без фильтра удалит ВСЕ документы!" << endl;
            cout << "========================================" << endl;
            continue;
        }
        
        istringstream iss(line);
        string command;
        iss >> command;
        
        transform(command.begin(), command.end(), command.begin(), ::toupper);
        
        if (command == "USE") {
            string db;
            iss >> db;
            if (!db.empty()) {
                setDatabase(db);
            } else {
                cout << "Использование: USE database_name" << endl;
            }
        }
        else if (command == "INSERT") {
            string collection;
            iss >> collection;
            
            if (collection.empty()) {
                cout << "Использование: INSERT collection_name {json_data}" << endl;
                continue;
            }
            
            string json_str;
            getline(iss, json_str);
            
            json_str = fixJsonString(json_str);
            
            string data = "[" + json_str + "]";
            string query = "{\"collection\":\"" + collection + "\"}";
            sendRequest("insert", data, query);
        }
        else if (command == "FIND") {
            string collection;
            iss >> collection;
            
            if (collection.empty()) {
                cout << "Использование: FIND collection_name {filter_json}" << endl;
                cout << "  Пример: FIND security_events {} - найти все документы" << endl;
                cout << "  Пример: FIND security_events {\"source\":\"syslog\"} - найти по фильтру" << endl;
                continue;
            }
            
            string filter_str;
            getline(iss, filter_str);
            
            // Убираем лишние пробелы
            filter_str = regex_replace(filter_str, regex("^\\s+|\\s+$"), "");
            
            cout << "[DEBUG] Введённый фильтр: '" << filter_str << "'" << endl;
            
            string query;
            
            if (filter_str.empty() || filter_str == "{}" || filter_str == "{};") {
                // Пустой фильтр - ищем все документы
                query = "{\"collection\":\"" + collection + "\",\"filter\":{}}";
                cout << "[DEBUG] Используется пустой фильтр" << endl;
            } 
            else {
                
                string fixed_json = fixJsonString(filter_str);
                cout << "[DEBUG] Исправленный JSON: " << fixed_json << endl;
                
                bool json_is_valid = false;
                try {
                    JsonValue test_json = JsonParser::parse(fixed_json);
                    json_is_valid = true;
                    cout << "[DEBUG] JSON валиден" << endl;
                } catch (const exception& e) {
                    cout << "[DEBUG] Ошибка парсинга JSON: " << e.what() << endl;
                    
                    
                    if (filter_str.find('=') != string::npos) {
                        
                        vector<string> pairs;
                        stringstream ss(filter_str);
                        string pair;
                        
                        while (getline(ss, pair, ' ')) {
                            if (!pair.empty()) pairs.push_back(pair);
                        }
                        
                        fixed_json = "{";
                        for (size_t i = 0; i < pairs.size(); i++) {
                            size_t eq_pos = pairs[i].find('=');
                            if (eq_pos != string::npos) {
                                string key = pairs[i].substr(0, eq_pos);
                                string value = pairs[i].substr(eq_pos + 1);
                                
                                // Убираем кавычки если есть
                                if (!key.empty() && key.front() == '"' && key.back() == '"') {
                                    key = key.substr(1, key.length() - 2);
                                }
                                if (!value.empty() && value.front() == '"' && value.back() == '"') {
                                    value = value.substr(1, value.length() - 2);
                                }
                                
                                fixed_json += "\"" + key + "\":\"" + value + "\"";
                                if (i < pairs.size() - 1) fixed_json += ",";
                            }
                        }
                        fixed_json += "}";
                        
                        try {
                            JsonValue test_json = JsonParser::parse(fixed_json);
                            json_is_valid = true;
                            cout << "[DEBUG] Упрощённый синтаксис распознан" << endl;
                        } catch (...) {
                            json_is_valid = false;
                        }
                    }
                }
                
                if (!json_is_valid) {
                    cout << "Ошибка: Неверный формат фильтра. Используйте один из форматов:" << endl;
                    cout << "  {\"ключ\":\"значение\"}" << endl;
                    cout << "  {'ключ':'значение'}" << endl;
                    cout << "  ключ=значение" << endl;
                    cout << "Пример: FIND security_events {\"source\":\"syslog\"}" << endl;
                    continue;
                }
                
                // Формируем полный запрос
                query = "{\"collection\":\"" + collection + "\",\"filter\":" + fixed_json + "}";
            }
            
            cout << "[DEBUG] Итоговый запрос: " << query << endl;
            
            // Отправляем запрос
            if (!sendRequest("find", "", query)) {
                cout << "Документы не найдены" << endl;
            }
        }
        else if (command == "DELETE") {
            string collection;
            iss >> collection;
            
            if (collection.empty()) {
                cout << "DELETE collection_name {filter_json}" << endl;
                continue;
            }
            
            string json_str;
            getline(iss, json_str);
            
            json_str = fixJsonString(json_str);
            
            string query;
            if (json_str == "{}" || json_str.empty()) {
                cout << "ВНИМАНИЕ: Вы пытаетесь удалить ВСЕ документы в коллекции!" << endl;
                cout << "Для подтверждения введите 'DELETE_ALL " << collection << "': ";
                
                string confirm;
                getline(cin, confirm);
                if (confirm != "DELETE_ALL " + collection) {
                    cout << "Отменено" << endl;
                    continue;
                }
                
                query = "{\"collection\":\"" + collection + "\",\"filter\":{}}";
            } else {
                
                query = "{\"collection\":\"" + collection + "\",\"filter\":" + json_str + "}";
            }
            
            sendRequest("delete", "", query);
        }
        else {
            cout << "Неизвестная команда. Введите HELP для справки." << endl;
        }
    }
    
    return true;
}
