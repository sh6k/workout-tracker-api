#pragma once
#include <string>
#include "../third_party/sqlite/sqlite3.h"

class Database {
public:
    explicit Database(const std::string& path);
    ~Database();
    sqlite3* get() const { return db_; }
    void initSchema();
    void seedExercises();

private:
    sqlite3* db_ = nullptr;
    void exec(const std::string& sql);
};