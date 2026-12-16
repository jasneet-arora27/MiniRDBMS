#include "database.h"
#include "table.h"
#include "sqlparser.h"
#include <iostream>
#include <string>
#include <sstream>



using namespace std;

struct EndOfInput {};



static string readLinePrompt(const string& prompt) {
    cout << prompt;
    cout.flush();

    string line;
    if (!getline(cin, line)) throw EndOfInput{};
    return line;

}

static int readIntPrompt(const string& prompt) {
    while (true) {
        string line = readLinePrompt(prompt);
        stringstream ss(line);
        int value;
        char extra;
        if ((ss >> value) && !(ss >> extra)) {
            return value;
        }
        cerr << "Invalid choice. Try again.\n";
    }
}

void sqlQueryMenu(Database& db) {
    cout << "Type EXIT to return to the menu.\n";
    while (true) {
        string query = readLinePrompt("SQL> ");
        if (query == "EXIT" || query == "EXIT;" || query == "exit") break;
        if (query.empty()) continue;
        try {
            SQLParser::executeQuery(db, query);
        } catch (const exception& e) {
            cerr << e.what() << endl;
        }
    }
}

void mainMenu() {
    string dbName;
    Database db;

    while (true) {
        cout << "\nMain Menu:\n";
        cout << "1. Create Database\n";
        cout << "2. Select Database\n";
        cout << "3. Show Databases\n";
        cout << "4. Exit\n";
        int choice = readIntPrompt("Enter your choice: ");

        switch (choice) {
        case 1:
            dbName = readLinePrompt("Enter database name: ");
            db = createDatabase(dbName);
            if (!db.isValid()) {
                cerr << "Failed to create database." << endl;
            }
            break;

        case 2:
            dbName = readLinePrompt("Enter database name: ");
            db = selectDatabase(dbName);
            if (db.isValid()) {
                sqlQueryMenu(db);
            } else {
                cerr << "Failed to select database '" << dbName << "'." << endl;
            }
            break;

        case 3:
            displayDatabases();
            break;

        case 4:
            cout << "Exiting...\n";
            return;

        default:
            cerr << "Invalid choice. Try again.\n";
        }
    }
}

int main() {
    cout.setf(ios::unitbuf);
    cerr.setf(ios::unitbuf);

    initializeDatabaseSystem();
    cout << "MiniRDBMS - C++17 SQL shell" << endl;
    try {
        mainMenu();
    } catch (const EndOfInput&) {
        cout << endl;
    }
    return 0;
}
