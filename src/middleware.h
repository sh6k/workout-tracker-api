#pragma once
#include "../third_party/httplib.h"
#include "../third_party/json.hpp"
#include "jwt.h"

// Call at the top of any protected handler.
// Returns parsed payload if valid, empty json if not (and sets 401).
inline nlohmann::json require_auth(const httplib::Request& req, httplib::Response& res) {
    auto auth = req.get_header_value("Authorization");
    if (auth.substr(0, 7) != "Bearer ") {
        res.status = 401;
        res.set_header("Content-Type", "application/json");
        res.body = R"({"error":"Missing or invalid Authorization header"})";
        return {};
    }
    auto token = auth.substr(7);
    auto payload = jwt::verify(token);
    if (payload.empty()) {
        res.status = 401;
        res.set_header("Content-Type", "application/json");
        res.body = R"({"error":"Invalid or expired token"})";
        return {};
    }
    return payload;
}