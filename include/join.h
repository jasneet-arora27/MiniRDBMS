#pragma once
#include "table.h"

void executeJoin(const Table& left, const Table& right,
                 const string& type, const string& leftKey, const string& rightKey,
                 const vector<string>& projection);
