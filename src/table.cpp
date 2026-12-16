#include "table.h"
#include <cmath>
#include <iomanip>
#include "globals.h"
#include <unordered_set>
#include <stdexcept>

using Row = vector<string>;

Table selectTable(Database& db, const string& name) {
    if (!db.tableExists(name)) throw runtime_error("Unknown table: " + name);
    ifstream schema(fs::path("Databases") / db.getName() / name / "columns.csv");
    if (!schema) throw runtime_error("Cannot read schema for " + name);

    Table table(db, name);
    string line;
    int index = 0;
    while (getline(schema, line)) {
        istringstream input(line);
        string column, type;
        getline(input, column, ',');
        getline(input, type, ',');
        string constraint;
        if (getline(input, constraint) && constraint == "PK") table.primary = index;
        if (column.empty() || !datatype.count(type) || table.columns.count(column))
            throw runtime_error("Invalid schema for " + name);
        table.columns[column] = {index++, datatype.at(type)};
    }
    if (table.columns.empty()) throw runtime_error("Empty schema for " + name);
    return table;
}

vector<Row> Table::readRows() const {
    ifstream file(fs::path("Databases") / db.getName() / tableName / "data.csv");
    if (!file) throw runtime_error("Cannot read " + tableName);
    vector<Row> rows;
    string line;
    while (getline(file, line)) {
        istringstream input(line);
        Row row;
        string value;
        while (getline(input, value, ',')) row.push_back(value);
        if (line.empty() || line.back() == ',') row.emplace_back();
        if (row.size() != columns.size())
            throw runtime_error("Invalid row in " + tableName);
        rows.push_back(move(row));
    }
    return rows;
}

bool validValue(const string& value, int type) {
    if (value == "NULL") return true;
    size_t used = 0;
    try {
        switch (type) {
            case 0: stoi(value, &used); return used == value.size();
            case 1: return isfinite(stod(value, &used)) && used == value.size();
            case 2: return value == "TRUE" || value == "FALSE" || value == "1" || value == "0";
            case 3: return true;
            case 4: {
                if (value.size() != 10) return false;
                for (size_t i = 0; i < value.size(); ++i) {
                    if (i == 4 || i == 7) {
                        if (value[i] != '-') return false;
                    } else if (!isdigit(static_cast<unsigned char>(value[i]))) return false;
                }
                const int year = stoi(value.substr(0, 4));
                const int month = stoi(value.substr(5, 2));
                const int day = stoi(value.substr(8, 2));
                if (year == 0 || month < 1 || month > 12) return false;
                constexpr int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
                const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
                return day >= 1 && day <= days[month - 1] + (month == 2 && leap);
            }
        }
    } catch (const logic_error&) {
        return false;
    }
    return false;
}

void Table::insert(const Row& values, const Row& names) {
    Row row(columns.size(), "NULL");
    if (names.empty()) {
        if (values.size() != columns.size()) throw runtime_error("Wrong number of values");
        row = values;
    } else {
        if (names.size() != values.size()) throw runtime_error("Column and value counts differ");
        unordered_set<string> seen;
        for (size_t i = 0; i < names.size(); ++i) {
            if (!columns.count(names[i]) || !seen.insert(names[i]).second)
                throw runtime_error("Unknown or repeated column: " + names[i]);
            row[columns.at(names[i]).first] = values[i];
        }
    }

    validate(row);
    if (primary >= 0) {
        int type = 0;
        for (const auto& entry : columns)
            if (entry.second.first == primary) type = entry.second.second;
        const string key = keyValue(row[primary], type);
        for (const auto& old : readRows())
            if (keyValue(old[primary], type) == key) throw runtime_error("Duplicate primary key");
    }
    ofstream out(fs::path("Databases") / db.getName() / tableName / "data.csv", ios::app);
    for (size_t i = 0; i < row.size(); ++i) {
        if (i) out << ',';
        out << row[i];
    }
    out << endl;
    if (!out) throw runtime_error("Cannot write to " + tableName);
    cout << "Inserted one row into " << tableName << ".\n";
}

string keyValue(const string& value, int type) {
    if (type == 0) return to_string(stoi(value));
    if (type == 1) {
        double number = stod(value);
        ostringstream text;
        text << setprecision(17) << (number == 0 ? 0 : number);
        return text.str();
    }
    if (type == 2) return value == "TRUE" || value == "1" ? "1" : "0";
    return value;
}

void Table::validate(const Row& row) const {
    if (primary >= 0 && row[primary] == "NULL") throw runtime_error("Primary key cannot be NULL");
    for (const auto& [name, info] : columns) {
        const auto [position, type] = info;
        if (!validValue(row[position], type))
            throw runtime_error("Expected " + datatypeName.at(type) + " for " + name);
    }
}

// Validate the entire result before replacing the original file.
void Table::replaceRows(const vector<Row>& rows) const {
    unordered_set<string> keys;
    int type = 0;
    for (const auto& entry : columns)
        if (entry.second.first == primary) type = entry.second.second;
    for (const auto& row : rows) {
        validate(row);
        if (primary >= 0 && !keys.insert(keyValue(row[primary], type)).second)
            throw runtime_error("Duplicate primary key");
    }
    auto path = fs::path("Databases") / db.getName() / tableName / "data.csv";
    auto temp = path;
    temp += ".tmp";
    ofstream out(temp);
    for (const auto& row : rows) {
        for (size_t i = 0; i < row.size(); ++i) {
            if (i) out << ',';
            out << row[i];
        }
        out << '\n';
    }
    out.close();
    if (!out) throw runtime_error("Failed to save rows");
    fs::rename(temp, path);
}

void create(Database &db, const string &tableName, const vector<string> &columns, const vector<string> &datatypes, int primary)
{
    if (tableName.empty())
    {
        cerr << RED << "Table name cannot be empty" << RESET << endl;
        return;
    }

    if (db.tableExists(tableName))
    {
        cerr << ORANGE << "Table already exists!" << RESET << endl;
        return;
    }

    if (columns.empty() || columns.size() != datatypes.size() ||
        unordered_set<string>(columns.begin(), columns.end()).size() != columns.size())
    {
        cerr << RED << "Expected unique columns with types." << RESET << endl;
        return;
    }

    for (const auto &dt : datatypes)
    {
        if (datatype.find(dt) == datatype.end())
        {
            cerr << RED << "Invalid datatype: " << dt << RESET << endl;
            return;
        }
    }

    string tablePath = "./Databases/" + db.getName() + "/" + tableName;
    filesystem::create_directories(tablePath);

    ofstream columnFile(tablePath + "/columns.csv");
    for (size_t i = 0; i < columns.size(); i++)
    {
        columnFile << columns[i] << "," << datatypes[i] << (int(i) == primary ? ",PK" : "") << endl;
    }
    columnFile.close();

    ofstream("./Databases/" + db.getName() + "/" + tableName + "/data.csv").close();
    ofstream("./Databases/" + db.getName() + "/tables.csv", ios::app) << tableName << "," << currentDateTime() << endl;
    db.addTable(tableName);
    cout << GREEN << "Table " << tableName << " created successfully." << RESET << endl;
}

void rename(Database& db, const string& oldName, const string& newName) {
    if (oldName.empty() || newName.empty()) {
        cerr << RED << "Table names cannot be empty" << RESET << endl;
        return;
    }

    if (!db.tableExists(oldName)) {
        cerr << RED << "Table does not exist: " << oldName << RESET << endl;
        return;
    }

    if (db.tableExists(newName)) {
        cerr << RED << "Table already exists: " << newName << RESET << endl;
        return;
    }

    string oldPath = "./Databases/" + db.getName() + "/" + oldName;
    string newPath = "./Databases/" + db.getName() + "/" + newName;
    if(db.renameTable(oldName, newName)) {

        cout << GREEN << "Table " << oldName << " renamed to " << newName << RESET << endl;
    } else {
        cerr << RED << "Failed to rename table " << oldName << " to " << newName << RESET << endl;
    }
}

void drop(Database& db, const string& tableName) {
    if (!db.tableExists(tableName)) {
        cerr << RED << "Table does not exist" << RESET << endl;
        return;
    }

    string tablePath = "./Databases/" + db.getName() + "/" + tableName;
    if(filesystem::remove_all(tablePath)) {
        cout << GREEN << "Dropping table " << tableName << "..." << RESET << endl;
        db.drop(tableName);
        cout << GREEN << "Table " << tableName << " dropped successfully." << RESET << endl;
    } else {
        cerr << RED << "Failed to drop table " << tableName << RESET << endl;
    }
}

void truncate(Database& db, const string& tableName) {
    if (!db.tableExists(tableName)) {
        cerr << RED << "Table does not exist" << RESET << endl;
        return;
    }

    string tablePath = "./Databases/" + db.getName() + "/" + tableName + "/data.csv";
    ofstream dataFile(tablePath);
    dataFile.close();
    cout << GREEN << "Table " << tableName << " truncated successfully." << RESET << endl;
}