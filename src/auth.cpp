#include "auth.h"
#include "jwt.h"
#include "../third_party/json.hpp"
#include "../third_party/sha256.h"
#include <sqlite3.h>
#include <sstream>
#include <iomanip>
#include <cstdlib>

using json = nlohmann::json;

// salt:sha256(salt+password)
static std::string hash_password(const std::string& pw) {
    // 8-byte random hex salt
    std::ostringstream salt_ss;
    for (int i = 0; i < 8; ++i)
        salt_ss << std::hex << std::setw(2) << std::setfill('0') << (rand() & 0xff);
    std::string salt = salt_ss.str();
    return salt + ":" + sha256_hex(salt + pw);
}

static bool verify_password(const std::string& pw, const std::string& stored) {
    auto sep = stored.find(':');
    if (sep == std::string::npos) return false;
    std::string salt = stored.substr(0, sep);
    std::string expected = stored.substr(sep + 1);
    return sha256_hex(salt + pw) == expected;
}

static json bad(const std::string& msg) {
    return { {"error", msg} };
}

void register_auth_routes(httplib::Server& svr, Database& db) {

    // POST /api/auth/signup
    svr.Post("/api/auth/signup", [&db](const httplib::Request& req, httplib::Response& res) {
        res.set_header("Content-Type", "application/json");
        json body;
        try { body = json::parse(req.body); }
        catch (...) {
            res.status = 400;
            res.body = bad("Invalid JSON").dump();
            return;
        }
        if (!body.contains("username") || !body.contains("email") || !body.contains("password")) {
            res.status = 400;
            res.body = bad("username, email, password required").dump();
            return;
        }
        std::string username = body["username"];
        std::string email = body["email"];
        std::string password = body["password"];
        if (username.empty() || email.empty() || password.size() < 6) {
            res.status = 400;
            res.body = bad("password must be >= 6 chars").dump();
            return;
        }
        std::string hashed = hash_password(password);
        sqlite3_stmt* stmt;
        std::string sql = "INSERT INTO users(username,email,password) VALUES(?,?,?);";
        if (sqlite3_prepare_v2(db.get(), sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
            res.status = 500; res.body = bad("DB error").dump(); return;
        }
        sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, email.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, hashed.c_str(), -1, SQLITE_TRANSIENT);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        if (rc == SQLITE_CONSTRAINT) {
            res.status = 409;
            res.body = bad("username or email already taken").dump();
            return;
        }
        if (rc != SQLITE_DONE) {
            res.status = 500; res.body = bad("Insert failed").dump(); return;
        }
        int uid = (int)sqlite3_last_insert_rowid(db.get());
        std::string token = jwt::create(uid, username);
        res.status = 201;
        res.body = json{ {"message","User created"},{"token",token},{"user_id",uid},{"username",username} }.dump();
        });

    // POST /api/auth/login
    svr.Post("/api/auth/login", [&db](const httplib::Request& req, httplib::Response& res) {
        res.set_header("Content-Type", "application/json");
        json body;
        try { body = json::parse(req.body); }
        catch (...) {
            res.status = 400; res.body = bad("Invalid JSON").dump(); return;
        }
        if (!body.contains("username") || !body.contains("password")) {
            res.status = 400; res.body = bad("username and password required").dump(); return;
        }
        std::string username = body["username"];
        std::string password = body["password"];

        sqlite3_stmt* stmt;
        std::string sql = "SELECT id, password FROM users WHERE username=?;";
        sqlite3_prepare_v2(db.get(), sql.c_str(), -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
        int rc = sqlite3_step(stmt);
        if (rc != SQLITE_ROW) {
            sqlite3_finalize(stmt);
            res.status = 401; res.body = bad("Invalid credentials").dump(); return;
        }
        int uid = sqlite3_column_int(stmt, 0);
        std::string stored_hash = (const char*)sqlite3_column_text(stmt, 1);
        sqlite3_finalize(stmt);

        if (!verify_password(password, stored_hash)) {
            res.status = 401; res.body = bad("Invalid credentials").dump(); return;
        }
        std::string token = jwt::create(uid, username);
        res.body = json{ {"token",token},{"user_id",uid},{"username",username} }.dump();
        });
}