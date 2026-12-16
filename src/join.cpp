#include "join.h"
#include "result_format.h"
#include <stdexcept>

namespace {
using Row = vector<string>;

// Schema maps are unordered. Use stored offsets to restore the CSV order.
Row headers(const Table& table, const Table& other) {
    Row names(table.columns.size());
    for (const auto& [name, info] : table.columns)
        names.at(info.first) = other.columns.count(name) ? table.getName() + "." + name : name;
    return names;
}
}

void executeJoin(const Table& left, const Table& right,
                 const string& type, const string& leftKey, const string& rightKey,
                 const vector<string>& projection) {
    if (!left.columns.count(leftKey) || !right.columns.count(rightKey)) {
        cerr << "Unknown join column\n";
        return;
    }
    const auto li = left.columns.at(leftKey).first;
    const auto ri = right.columns.at(rightKey).first;
    Row names = headers(left, right);
    const auto rightNames = headers(right, left);
    names.insert(names.end(), rightNames.begin(), rightNames.end());

    vector<size_t> indices;
    for (const auto& name : projection) {
        auto it = find(names.begin(), names.end(), name);
        if (it == names.end()) {
            cerr << "Unknown or ambiguous column: " << name << '\n';
            return;
        }
        indices.push_back(it - names.begin());
    }
    if (projection.empty())
        for (size_t i = 0; i < names.size(); ++i) indices.push_back(i);

    const size_t width = left.columns.size();
    auto project = [&](const Row* a, const Row* b) {
        Row output;
        output.reserve(indices.size());
        for (size_t i : indices) {
            const Row* row = i < width ? a : b;
            output.push_back(row ? row->at(i < width ? i : i - width) : "NULL");
        }
        return output;
    };

    try {
        const auto a = left.readRows();
        const auto b = right.readRows();
        // Preserve every matching row, including duplicate keys.
        unordered_map<string, vector<size_t>> index;
        for (size_t j = 0; j < b.size(); ++j)
            if (b[j][ri] != "NULL") index[b[j][ri]].push_back(j);
        vector<bool> matched(b.size());
        const auto header = project(&names, &rightNames);
        ResultFormat format(header);
        for (const auto& row : a) format.measure(project(&row, nullptr));
        for (const auto& row : b) format.measure(project(nullptr, &row));
        format.print(header);
        bool any = false;
        auto print = [&](const Row* lhs, const Row* rhs) {
            format.print(project(lhs, rhs));
            any = true;
        };
        for (const auto& row : a) {
            auto hit = index.find(row[li]);
            if (hit == index.end()) {
                if (type == "LEFT" || type == "FULL") print(&row, nullptr);
                continue;
            }
            for (size_t j : hit->second) {
                print(&row, &b[j]);
                matched[j] = true;
            }
        }
        if (type == "RIGHT" || type == "FULL")
            for (size_t j = 0; j < b.size(); ++j)
                if (!matched[j]) print(nullptr, &b[j]);
        if (!any) cout << "0 rows returned\n";
    } catch (const runtime_error& error) {
        cerr << error.what() << '\n';
    }
}
