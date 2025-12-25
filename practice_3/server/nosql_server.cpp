#include "nosql_server.h"
#include "../core/nosql_dbms.h"
#include "../core/file_manager.h"
#include "../common/protocol.h"
#include "../query/json_parser.h"
#include <iostream>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <thread>
#include <chrono>
#include <sstream>
#include <vector>

#define BUFFER_SIZE 4096
#define MAX_CLIENTS 5
#define REQUEST_TIMEOUT_SEC 30

using namespace std;

//конструктор сервера
NoSQLServer::NoSQLServer(int port, int num_workers) 
    : port(port), running(false), server_fd(-1), num_workers(num_workers), write_queue(1000) {}

NoSQLServer::~NoSQLServer() {
    stop();
}

//получение мьютекса для бд
mutex& NoSQLServer::getDbLock(const string& db_name) {
    lock_guard<mutex> lock(locks_mutex); //захват для безопасного достпуа
    return db_locks[db_name];
}

//запрос на запись
bool NoSQLServer::executeWriteRequest(const string& db_name, const string& request_json) {
    try {
        JsonValue request = JsonParser::parse(request_json);
        
        if (request.getType() != JsonValue::OBJECT) {
            cout << "Error: Request is not an object" << endl;
            return false;
        }
        
        JsonObject* req_obj = request.getObject();
        if (!req_obj->contains("operation") || !req_obj->contains("database")) {
            cout << "Error: Missing operation or database field" << endl;
            return false;
        }
        
        string operation = req_obj->get("operation").getString();
        string database = req_obj->get("database").getString();
        
        if (database != db_name) {
            cout << "Error: Database name mismatch" << endl;
            return false;
        }
        
        //экземпляр бд
        NoSQLDBMS dbms;
        string query = "{}";
        string data = "[]";
        
        if (req_obj->contains("query")) {
            query = JsonParser::serialize(req_obj->get("query"));
        }
        
        if (req_obj->contains("data")) {
            data = JsonParser::serialize(req_obj->get("data"));
        }
        
        //извлечение имени коллекции
        string collection_name = "default";
        JsonValue query_json = JsonParser::parse(query);
        if (query_json.getType() == JsonValue::OBJECT) {
            JsonObject* query_obj = query_json.getObject();
            if (query_obj && query_obj->contains("collection")) {
                collection_name = query_obj->get("collection").getString();
            }
        }
        
        cout << "Processing insert for collection: " << collection_name << endl;
        
        if (operation == "insert") {
            JsonValue data_json = JsonParser::parse(data);
            if (data_json.getType() == JsonValue::ARRAY) {
                JsonArray* arr = data_json.getArray();
                int inserted = 0;
                
                cout << "Inserting " << arr->size() << " documents into " << collection_name << endl;
                
                for (size_t i = 0; i < arr->size(); i++) {
                    JsonValue doc_val = arr->get(i);
                    
                
                    // Нужно распаковать события как отдельные документ
                    if (doc_val.getType() == JsonValue::OBJECT) {
                        JsonObject* doc_obj = doc_val.getObject();
                        
                        if (doc_obj->contains("events")) {
                            
                            JsonValue events_val = doc_obj->get("events");
                            if (events_val.getType() == JsonValue::ARRAY) {
                                JsonArray* events = events_val.getArray();
                                
                                // Получаем метаданные агента
                                string agent_id = "";
                                string agent_timestamp = "";
                                if (doc_obj->contains("agent_id")) {
                                    agent_id = doc_obj->get("agent_id").getString();
                                }
                                if (doc_obj->contains("timestamp")) {
                                    agent_timestamp = doc_obj->get("timestamp").getString();
                                }
                                
                                // Каждое событие сохраняем как отдельный документ
                                for (size_t j = 0; j < events->size(); j++) {
                                    JsonValue event_val = events->get(j);
                                    
                                    if (event_val.getType() == JsonValue::OBJECT) {
                                        JsonObject* event_obj = event_val.getObject();
                                        
                                        // Добавляем метаданные агента в каждое событие
                                    
                                        if (!agent_id.empty() && !event_obj->contains("agent_id")) {
                                            event_obj->set("agent_id", JsonValue(agent_id));
                                        }
                                        if (!agent_timestamp.empty() && !event_obj->contains("agent_timestamp")) {
                                            event_obj->set("agent_timestamp", JsonValue(agent_timestamp));
                                        }
                                        
                                        string event_str = JsonParser::serialize(event_val);
                                        if (dbms.insertDocument(database, collection_name, event_str)) {
                                            inserted++;
                                            cout << "Document inserted successfully. ID: doc_" << database << "_" << collection_name << "_" << inserted << "_" << time(NULL) << endl;
                                            cout << "Inserted event " << j << " from batch" << endl;
                                        }
                                    }
                                }
                            }
                        } else {
                            
                            string doc_str = JsonParser::serialize(doc_val);
                            if (dbms.insertDocument(database, collection_name, doc_str)) {
                                inserted++;
                                cout << "Document inserted successfully. ID: doc_" << database << "_" << collection_name << "_" << inserted << "_" << time(NULL) << endl;
                                cout << "Inserted single document" << endl;
                            }
                        }
                    }
                }
                
                cout << "Document inserted successfully. Total inserted: " << inserted << endl;
                return inserted > 0;
            } else {
                cout << "Error: Data is not an array" << endl;
                return false;
            }
        } else if (operation == "delete") {
            return dbms.deleteDocuments(database, collection_name, query);
        }
        
        return false;
        
    } catch (...) {
        cout << "Error: Exception in executeWriteRequest" << endl;
        return false;
    }
}

//подсчет соответствующих документов 
int countMatchingDocuments(const string& db_name, const string& collection_name, const string& query) {
    HashMap collection;
    if (!FileManager::loadCollection(db_name, collection_name, collection)) {
        cout << "Collection is empty." << endl;
        return 0;
    }
    
    JsonValue query_obj;
    try {
        query_obj = JsonParser::parse(query);
    } catch (...) {
        cout << "Error: Invalid query JSON" << endl;
        return 0;
    }
    
    //извлечение фильтра из запроса
    JsonValue filter_obj;
    bool has_filter = false;
    
    if (query_obj.getType() == JsonValue::OBJECT) {
        JsonObject* query_obj_ptr = query_obj.getObject();
        if (query_obj_ptr) {
            
            if (query_obj_ptr->contains("collection")) {
            
                if (query_obj_ptr->contains("filter")) {
                    filter_obj = query_obj_ptr->get("filter");
                    has_filter = (filter_obj.getType() == JsonValue::OBJECT && filter_obj.getObject()->size() > 0);
                }
            } else {
                
                filter_obj = query_obj;
                has_filter = (query_obj_ptr->size() > 0);
            }
        }
    }
    
    size_t total_count = collection.size(); //общее количество документов
    if (total_count == 0) {
        cout << "Collection is empty. (" << total_count << " documents)" << endl;
        return 0;
    }
    
    cout << "Searching in collection: " << collection_name << " (" << total_count << " documents)" << endl;
    
    
    vector<string> keys_vec(total_count);
    vector<string> values_vec(total_count);
    
    string* keys = keys_vec.data();
    string* values = values_vec.data();
    
    collection.getAllItems(keys, values, total_count);
    
    //счетчик совпадающих документов
    int matched_count = 0;
    
    
    if (!has_filter) {
        cout << "No filter specified, returning all " << total_count << " documents" << endl;
        matched_count = total_count;
    } else {
        // Ищем с фильтром
        for (size_t i = 0; i < total_count; i++) {
            try {
                JsonValue doc_obj = JsonParser::parse(values[i]);
                
                if (doc_obj.getType() != JsonValue::OBJECT) {
                    continue;
                }
                
                // Прямой поиск в документе
                if (QueryProcessor::matchesQuery(doc_obj, filter_obj)) {
                    matched_count++;
                }
            } catch (...) {
                continue;
            }
        }
    }
    
    if (matched_count == 0) {
        cout << "No documents found matching the query." << endl;
    } else {
        cout << "Found " << matched_count << " matching documents" << endl;
    }
    
    return matched_count;
}

//обработка запросов на запись из очереди
void NoSQLServer::processWriteRequests() {
    while (write_queue.isRunning() || !write_queue.empty()) {
        string request_data = write_queue.pop(-1); //извлекаем запрос из очереди
        
        if (request_data.empty()) { //если пустой
            if (write_queue.isRunning()) {
                this_thread::sleep_for(chrono::milliseconds(10));
                continue;
            } else {
                break;
            }
        }
        
        size_t sep_pos = request_data.find('|');
        if (sep_pos != string::npos) {
            string db_name = request_data.substr(0, sep_pos);
            string request_json = request_data.substr(sep_pos + 1);
            
            //получение мьютекса для бд
            mutex& db_lock = getDbLock(db_name);
            lock_guard<mutex> lock(db_lock);
            
            if (executeWriteRequest(db_name, request_json)) {
                cout << "Document inserted successfully." << endl;
            } else {
                cout << "Error inserting document." << endl;
            }
        }
        
        this_thread::sleep_for(chrono::milliseconds(1));
    }
}

//обработка клиенского подключения
void NoSQLServer::handleClient(int client_fd) {
    char buffer[BUFFER_SIZE];
    ssize_t bytes_read;
    
    //установка таймаутов
    struct timeval timeout;
    timeout.tv_sec = REQUEST_TIMEOUT_SEC;
    timeout.tv_usec = 0;
    setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    
    //чтение данных от клиента
    bytes_read = read(client_fd, buffer, BUFFER_SIZE - 1);
    if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        
        Response resp;
        resp.status = "error";
        resp.message = "Invalid request";
        resp.count = 0;
        resp.data = "[]";
        
        try {
            JsonValue request_json = JsonParser::parse(buffer);
            
            if (request_json.getType() == JsonValue::OBJECT) {
                JsonObject* req_obj = request_json.getObject();
                
                if (req_obj && req_obj->contains("database") && req_obj->contains("operation")) {
                    string database = req_obj->get("database").getString();
                    string operation = req_obj->get("operation").getString();
                    string query = "{}";
                    string data = "[]";
                    
                    if (req_obj->contains("query")) {
                        query = JsonParser::serialize(req_obj->get("query"));
                    }
                    
                    if (req_obj->contains("data")) {
                        data = JsonParser::serialize(req_obj->get("data"));
                    }
                    
                    string collection_name = "default";
                    JsonValue query_json = JsonParser::parse(query);
                    if (query_json.getType() == JsonValue::OBJECT) {
                        JsonObject* query_obj = query_json.getObject();
                        if (query_obj && query_obj->contains("collection")) {
                            collection_name = query_obj->get("collection").getString();
                        }
                    }
                    
                    NoSQLDBMS dbms;
                    
                    if (operation == "insert" || operation == "delete") {
                        string request_data = database + "|" + string(buffer);
                        
                        if (write_queue.push(request_data, 1000)) {
                            resp.status = "success";
                            resp.message = operation + " запрос добавлен в очередь";
                            resp.count = 1;
                        } else {
                            resp.message = "Очередь переполнена";
                        }
                    } 
                    else if (operation == "find") {
                        int found_count = countMatchingDocuments(database, collection_name, query);
                        
                        // Всегда возвращаем success если есть документы
                        resp.status = found_count > 0 ? "success" : "error";
                        resp.message = found_count > 0 ? "Документы найдены" : "Документы не найдены";
                        resp.count = found_count;
                        
            
                        resp.data = "[]";
                        
                    } 
                    else if (operation == "use") {
                        resp.status = "success";
                        resp.message = "База данных изменена";
                        resp.count = 1;
                    }
                    else {
                        resp.message = "Неизвестная операция";
                    }
                }
            }
        } catch (...) {
            resp.message = "Ошибка парсинга JSON";
        }
        
        string resp_json = "{\"status\":\"" + resp.status + 
                          "\",\"message\":\"" + resp.message + 
                          "\",\"data\":" + resp.data + 
                          ",\"count\":" + to_string(resp.count) + "}";
        
        //ответ клиенту
        write(client_fd, resp_json.c_str(), resp_json.length());
    }
    
    close(client_fd);
}

bool NoSQLServer::start() {
    cout << "=== NoSQL Сервер ===" << endl;
    cout << "Порт: " << port << endl;
    cout << "Для остановки нажмите Ctrl+C" << endl;
    
    //создание TCP сокета
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        return false;
    }
    
    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        return false;
    }
    
    //настройка адреса сервера
    sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);
    
    //привязка сокета к адресу
    if (bind(server_fd, (sockaddr*)&address, sizeof(address)) < 0) {
        return false;
    }
    
    if (listen(server_fd, 5) < 0) {
        return false;
    }
    
    //запуск рабочих потоков
    for (int i = 0; i < num_workers; i++) {
        worker_threads.emplace_back(&NoSQLServer::processWriteRequests, this);
    }
    
    running = true;
    cout << "Сервер запущен. Ожидание подключений..." << endl;
    
    while (running) {
        sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        
        int client_fd = accept(server_fd, (sockaddr*)&client_addr, &client_len);
        if (client_fd < 0) {
            if (running) {
                continue;
            }
            break;
        }
        
        thread client_thread(&NoSQLServer::handleClient, this, client_fd);
        client_thread.detach();
    }
    
    return true;
}

void NoSQLServer::stop() {
    if (!running) return;
    
    running = false;
    write_queue.stop();
    
    for (auto& thread : worker_threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    worker_threads.clear();
    
    if (server_fd >= 0) {
        close(server_fd);
        server_fd = -1;
    }
}
