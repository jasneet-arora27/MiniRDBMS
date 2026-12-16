#ifndef TABLE_H
#define TABLE_H

#include "database.h"
#include <unordered_map>
#include <vector>
#include <string>

using namespace std;

class Table
{
private:
    Database &db;
    string tableName; // Table name

public:
    unordered_map<string, pair<int, int>> columns; // column name -> (index, datatype ID)
    explicit Table(Database& db, const string& name = "") : db(db), tableName(name) {}
    string getName() const { return tableName; }
    vector<vector<string>> readRows() const;
    void insert(const vector<string>& values, const vector<string>& names);
    int primary = -1;
    void replaceRows(const vector<vector<string>>& rows) const;
    void validate(const vector<string>& row) const;
};

void create(Database &db, const string &tableName, const vector<string> &columns, const vector<string> &types, int primary);
Table selectTable(Database &db, const string &tableName);

void rename(Database &db, const string &oldName, const string &newName);
void drop(Database &db, const string &tableName);
void truncate(Database &db, const string &tableName);



bool validValue(const string& value, int type);
string keyValue(const string& value, int type);

#endif // TABLE_H
