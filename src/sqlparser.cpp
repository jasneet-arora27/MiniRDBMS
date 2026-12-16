#include "sqlparser.h"
#include "result_format.h"
#include "join.h"
#include "globals.h"
#include <functional>
#include <iomanip>
#include <stdexcept>

namespace {
using Row = vector<string>;
using Column = pair<int, int>;

string upper(string s) {
    for (char& c : s) c = toupper((unsigned char)c);
    return s;
}

// Keep quoted strings intact, even when they contain spaces or keywords.
class Tokens {
    Row words;
    size_t pos = 0;
public:
    explicit Tokens(const string& sql) {
        const string symbols = "(),;*=<>!";
        for (size_t i = 0; i < sql.size();) {
            char c = sql[i];
            if (isspace((unsigned char)c)) { ++i; continue; }
            size_t start = i++;
            if (c == '\'') {
                i = sql.find(c, i);
                if (i == string::npos) throw runtime_error("Unclosed string");
                ++i;
            } else if (symbols.find(c) != string::npos) {
                if (i < sql.size() && ((string("<>!").find(c) != string::npos && sql[i] == '=')
                    || (c == '<' && sql[i] == '>'))) ++i;
            } else {
                while (i < sql.size() && !isspace((unsigned char)sql[i]) &&
                       symbols.find(sql[i]) == string::npos && sql[i] != '\'') ++i;
            }
            words.push_back(sql.substr(start, i - start));
        }
        if (!words.empty() && words.back() == ";") words.pop_back();
    }
    string take() {
        if (pos == words.size()) throw runtime_error("Incomplete statement");
        return words[pos++];
    }
    bool eat(const string& s) {
        if (pos == words.size() || upper(words[pos]) != s) return false;
        ++pos;
        return true;
    }
    void need(const string& s) {
        if (!eat(s)) throw runtime_error("Expected " + s);
    }
    void finish() const {
        if (pos != words.size()) throw runtime_error("Unexpected token: " + words[pos]);
    }
    string name(bool qualified = false) {
        string s = take();
        for (char& c : s) {
            if (!isalnum((unsigned char)c) && c != '_' && !(qualified && c == '.'))
                throw runtime_error("Invalid identifier: " + s);
            c = tolower((unsigned char)c);
        }
        return s;
    }
    string value() {
        string s = take();
        if (s.front() == '\'') s = s.substr(1, s.size()-2);
        else {
            if (s.find_first_of("();*=<>!") != string::npos) throw runtime_error("Expected literal");
            if (upper(s) == "NULL" || upper(s) == "TRUE" || upper(s) == "FALSE") s = upper(s);
        }
        if (s.find(',') != string::npos) throw runtime_error("CSV fields cannot contain commas");
        return s;
    }
};

Column column(const Table& t, const string& name) {
    if (!t.columns.count(name)) throw runtime_error("Unknown column: " + name);
    return t.columns.at(name);
}

int compareValues(const string& a, const string& b, int type) {
    if (a == b) return 0;
    if (a == "NULL") return -1;
    if (b == "NULL") return 1;
    if (type == 0 || type == 1) {
        double x = stod(a), y = stod(b);
        return (x > y) - (x < y);
    }
    if (type == 2) return keyValue(a,type).compare(keyValue(b,type));
    return a.compare(b);
}

function<bool(const Row&)> condition(Tokens& q, const Table& t) {
    if (!q.eat("WHERE")) return [](const Row&) { return true; };
    Column col = column(t, q.name());
    if (q.eat("IS")) {
        bool negate = q.eat("NOT");
        q.need("NULL");
        return [=](const Row& r) { return (r[col.first] == "NULL") != negate; };
    }
    string op = q.take(), value = q.value();
    if (op != "=" && op != "!=" && op != "<>" && op != "<" && op != ">" && op != "<=" && op != ">=")
        throw runtime_error("Invalid comparison");
    if (!validValue(value, col.second)) throw runtime_error("Wrong type in WHERE");
    return [=](const Row& r) {
        if (r[col.first] == "NULL" || value == "NULL") return false;
        int c = compareValues(r[col.first], value, col.second);
        if (op == "=") return c == 0;
        if (op == "!=" || op == "<>") return c != 0;
        if (op == "<") return c < 0;
        if (op == ">") return c > 0;
        return op == "<=" ? c <= 0 : c >= 0;
    };
}

string aggregate(const string& fn, const string& field, const Table& t, const vector<Row>& rows) {
    if (fn == "COUNT" && field == "*") return to_string(rows.size());
    auto [i,type] = column(t, field);
    if ((fn == "SUM" || fn == "AVG") && type > 1) throw runtime_error("Expected numeric column");
    size_t count = 0;
    long double sum = 0;
    string best;
    for (const auto& row : rows) {
        const auto& v = row[i];
        if (v == "NULL") continue;
        if (fn == "SUM" || fn == "AVG") sum += stold(v);
        if (!count || (fn == "MIN" && compareValues(v,best,type) < 0)
                   || (fn == "MAX" && compareValues(v,best,type) > 0)) best = v;
        ++count;
    }
    if (fn == "COUNT") return to_string(count);
    if (!count) return "NULL";
    if (fn == "MAX" || fn == "MIN") return best;
    ostringstream result;
    result << setprecision(15) << (fn == "AVG" ? sum/count : sum);
    return result.str();
}

void selectRows(Database& db, Tokens& q) {
    Row fields, functions;
    if (!q.eat("*")) {
        do {
            string name = q.name(true);
            if (q.eat("(")) {
                string fn = upper(name);
                if (fn != "COUNT" && fn != "SUM" && fn != "AVG" && fn != "MIN" && fn != "MAX")
                    throw runtime_error("Unknown aggregate");
                functions.push_back(fn);
                name = q.eat("*") ? "*" : q.name();
                q.need(")");
            }
            fields.push_back(name);
        } while (q.eat(","));
    }
    if (!functions.empty() && functions.size() != fields.size())
        throw runtime_error("Cannot mix aggregates and plain columns");
    q.need("FROM");
    Table t = selectTable(db,q.name());
    for (string kind : {"INNER","LEFT","RIGHT","FULL"}) {
        if (!q.eat(kind)) continue;
        if (!functions.empty()) throw runtime_error("Aggregates require a single table");
        q.need("JOIN");
        Table right = selectTable(db,q.name());
        q.need("ON");
        string a = q.name();
        q.need("=");
        string b = q.name();
        q.finish();
        return executeJoin(t,right,kind,a,b,fields);
    }

    auto matches = condition(q,t);
    auto rows = t.readRows();
    rows.erase(remove_if(rows.begin(),rows.end(),not_fn(matches)),rows.end());
    if (q.eat("ORDER")) {
        q.need("BY");
        auto col = column(t,q.name());
        bool desc = q.eat("DESC");
        if (!desc) q.eat("ASC");
        stable_sort(rows.begin(),rows.end(),[=](const Row& a,const Row& b) {
            int cmp = compareValues(a[col.first],b[col.first],col.second);
            return desc ? cmp > 0 : cmp < 0;
        });
    }
    q.finish();
    if (!functions.empty()) {
        Row header, result;
        for (size_t i = 0; i < fields.size(); ++i) {
            header.push_back(functions[i] + "(" + fields[i] + ")");
            result.push_back(aggregate(functions[i], fields[i], t, rows));
        }
        ResultFormat format(header);
        format.measure(result);
        format.print(header);
        format.print(result);
        return;
    }
    if (fields.empty()) {
        fields.resize(t.columns.size());
        for (auto& [name,col] : t.columns) fields[col.first] = name;
    }
    vector<int> indices;
    for (auto& name : fields) indices.push_back(column(t,name).first);
    ResultFormat format(fields);
    for (auto& row : rows) {
        Row output;
        for (int i : indices) output.push_back(row[i]);
        format.measure(output);
        row = move(output);
    }
    format.print(fields);
    for (const auto& row : rows) format.print(row);
    if (rows.empty()) cout << "0 rows returned\n";
}

void changeRows(Database& db, Tokens& q, bool deleting) {
    if (deleting) q.need("FROM");
    Table t = selectTable(db,q.name());
    vector<pair<int,string>> changes;
    if (!deleting) {
        q.need("SET");
        do {
            auto [i,type] = column(t,q.name());
            q.need("=");
            string v = q.value();
            if (!validValue(v,type)) throw runtime_error("Wrong type in SET");
            changes.emplace_back(i,v);
        } while (q.eat(","));
    }
    auto matches = condition(q,t);
    q.finish();
    auto rows = t.readRows();
    size_t affected = 0;
    if (deleting) {
        size_t before = rows.size();
        rows.erase(remove_if(rows.begin(),rows.end(),matches),rows.end());
        affected = before - rows.size();
    } else {
        for (auto& row : rows) {
            if (!matches(row)) continue;
            for (auto& [i,v] : changes) row[i] = v;
            ++affected;
        }
    }
    if (affected) t.replaceRows(rows);
    cout << affected << (affected == 1 ? " row " : " rows ")
         << (deleting ? "deleted" : "updated") << endl;
}
}

void SQLParser::executeQuery(Database& db, const string& query) {
    Tokens q(query);
    string command = upper(q.take());
    if (command == "SELECT") return selectRows(db,q);
    if (command == "UPDATE" || command == "DELETE") return changeRows(db,q,command == "DELETE");
    if (command == "INSERT") {
        q.need("INTO");
        Table t = selectTable(db,q.name());
        Row names, values;
        if (q.eat("(")) {
            if (q.eat(")")) throw runtime_error("Empty insert list");
            do { values.push_back(q.value()); } while (q.eat(","));
            q.need(")");
            if (q.eat("VALUES")) {
                names.swap(values);
                for (auto& name : names)
                    for (char& c : name) c = tolower((unsigned char)c);
            }
        } else q.need("VALUES");
        if (values.empty()) {
            q.need("(");
            do { values.push_back(q.value()); } while (q.eat(","));
            q.need(")");
        }
        q.finish();
        return t.insert(values,names);
    }
    if (command == "SHOW") {
        bool tables = q.eat("TABLES");
        if (!tables) q.need("DATABASES");
        q.finish();
        return tables ? db.displayTables() : displayDatabases();
    }
    if (command != "CREATE" && command != "RENAME" && command != "DROP" && command != "TRUNCATE")
        throw runtime_error("Unknown SQL command: " + command);
    q.need("TABLE");
    string name = q.name();
    if (command == "CREATE") {
        Row names, types;
        int primary = -1;
        q.need("(");
        do {
            names.push_back(q.name());
            types.push_back(upper(q.name()));
            if (q.eat("PRIMARY")) {
                q.need("KEY");
                if (primary >= 0) throw runtime_error("Only one primary key allowed");
                primary = int(names.size())-1;
            }
        } while (q.eat(","));
        q.need(")");
        q.finish();
        return create(db,name,names,types,primary);
    }
    if (command == "RENAME") {
        q.need("TO");
        string next = q.name();
        q.finish();
        return rename(db,name,next);
    }
    q.finish();
    if (command == "DROP") return drop(db,name);
    return truncate(db,name);
}
