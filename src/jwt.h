#pragma once
#include <string>
#include <vector>
#include <ctime>
#include "../third_party/sha256.h"
#include "../third_party/json.hpp"

namespace jwt {
    inline std::string base64url_encode(const std::vector<uint8_t>& in) {
        static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string out;
        int val = 0, valb = -6;
        for (uint8_t c : in) { val = (val << 8) + c; valb += 8; while (valb >= 0) { out.push_back(T[(val >> valb) & 0x3F]); valb -= 6; } }
        if (valb > -6)out.push_back(T[((val << 8) >> (valb + 8)) & 0x3F]);
        while (out.size() % 4)out.push_back('=');
        for (auto& c : out) { if (c == '+')c = '-'; else if (c == '/')c = '_'; }
        out.erase(std::remove(out.begin(), out.end(), '='), out.end());
        return out;
    }

    inline std::string base64url_encode_str(const std::string& s) {
        return base64url_encode(std::vector<uint8_t>(s.begin(), s.end()));
    }

    inline std::vector<uint8_t> base64url_decode(std::string s) {
        for (auto& c : s) { if (c == '-')c = '+'; else if (c == '_')c = '/'; }
        while (s.size() % 4) s += '=';
        std::vector<uint8_t> out;
        int val = 0, valb = -8;
        for (char c : s) {
            if (c == '=')break;
            static const std::string T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            auto p = T.find(c); if (p == std::string::npos)break;
            val = (val << 6) + (int)p; valb += 6;
            if (valb >= 0) { out.push_back((val >> valb) & 0xFF); valb -= 8; }
        }
        return out;
    }

    const std::string SECRET = "wt_super_secret_key_change_in_prod_2024";

    inline std::string create(int user_id, const std::string& username, int exp_hours = 24) {
        nlohmann::json header = { {"alg","HS256"},{"typ","JWT"} };
        nlohmann::json payload = {
            {"sub", user_id},
            {"username", username},
            {"iat", (long long)std::time(nullptr)},
            {"exp", (long long)std::time(nullptr) + exp_hours * 3600}
        };
        std::string h = base64url_encode_str(header.dump());
        std::string p = base64url_encode_str(payload.dump());
        std::string signing_input = h + "." + p;
        auto sig = hmac_sha256_bytes(SECRET, signing_input);
        return signing_input + "." + base64url_encode(sig);
    }

    // Returns payload json on success, empty json on failure
    inline nlohmann::json verify(const std::string& token) {
        auto d1 = token.find('.');
        auto d2 = token.find('.', d1 + 1);
        if (d1 == std::string::npos || d2 == std::string::npos) return {};
        std::string signing_input = token.substr(0, d2);
        std::string sig_b64 = token.substr(d2 + 1);
        auto expected = hmac_sha256_bytes(SECRET, signing_input);
        auto actual = base64url_decode(sig_b64);
        if (expected != actual) return {};
        auto payload_bytes = base64url_decode(token.substr(d1 + 1, d2 - d1 - 1));
        std::string payload_str(payload_bytes.begin(), payload_bytes.end());
        auto payload = nlohmann::json::parse(payload_str, nullptr, false);
        if (payload.is_discarded()) return {};
        // Check expiry
        if (payload.contains("exp") && (long long)std::time(nullptr) > payload["exp"].get<long long>())
            return {};
        return payload;
    }
}