#include "nosql_client.h"
#include <iostream>

using namespace std;

int main(int argc, char* argv[]) {
    string host = "127.0.0.1";
    int port = 8089;
    string database;
    
    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--host" && i + 1 < argc) {
            host = argv[++i];
        } else if (arg == "--port" && i + 1 < argc) {
            port = stoi(argv[++i]);
        } else if (arg == "--database" && i + 1 < argc) {
            database = argv[++i];
        } else if (arg == "--help") {
            cout << "Использование: " << argv[0] << " [опции]" << endl;
            cout << "  --host HOST      Имя хоста сервера" << endl;
            cout << "  --port PORT      Порт сервера" << endl;
            cout << "  --database DB    Имя базы данных" << endl;
            cout << "  --help           Показать справку" << endl;
            return 0;
        }
    }
    
    cout << "Запуск NoSQL клиента..." << endl;
    cout << "Сервер: " << host << ":" << port << endl;
    if (!database.empty()) {
        cout << "База данных: " << database << endl;
    }
    
    NoSQLClient client(host, port, database);
    return client.sendRequestInteractive() ? 0 : 1;
}
