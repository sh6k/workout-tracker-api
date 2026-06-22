#include <cassert>
#include <iostream>
#include <string>
#include "../src/jwt.h"
#include "../third_party/sha256.h"

void test_sha256_deterministic() {
    // Same input always produces same output
    std::string a = sha256_hex("hello world");
    std::string b = sha256_hex("hello world");
    assert(a == b);
    assert(a.size() == 64); // SHA-256 = 64 hex chars
    // Different input produces different output
    std::string c = sha256_hex("hello world!");
    assert(a != c);
    std::cout << "[PASS] SHA-256 deterministic, correct length, unique per input\n";
}

void test_sha256_empty() {
    std::string result = sha256_hex("");
    assert(result.size() == 64);
    std::cout << "[PASS] SHA-256 empty string\n";
}

void test_jwt_create_verify() {
    std::string token = jwt::create(42, "shak", 1);
    assert(!token.empty());
    // Token must have 2 dots (3 parts)
    int dots = 0;
    for (char c : token) if (c == '.') dots++;
    assert(dots == 2);
    auto payload = jwt::verify(token);
    assert(!payload.empty());
    assert(payload["sub"].get<int>() == 42);
    assert(payload["username"].get<std::string>() == "shak");
    std::cout << "[PASS] JWT create + verify\n";
}

void test_jwt_tampered_signature() {
    std::string token = jwt::create(1, "shak", 1);
    // Flip last char of signature
    token.back() = (token.back() == 'A') ? 'B' : 'A';
    auto payload = jwt::verify(token);
    assert(payload.empty());
    std::cout << "[PASS] JWT tampered signature rejected\n";
}

void test_jwt_wrong_user() {
    // Two different users get different tokens
    std::string t1 = jwt::create(1, "shak", 1);
    std::string t2 = jwt::create(2, "other", 1);
    assert(t1 != t2);
    auto p1 = jwt::verify(t1);
    auto p2 = jwt::verify(t2);
    assert(p1["sub"].get<int>() == 1);
    assert(p2["sub"].get<int>() == 2);
    std::cout << "[PASS] JWT different users produce different tokens\n";
}

void test_jwt_garbage_input() {
    auto p1 = jwt::verify("");
    auto p2 = jwt::verify("not.a.token");
    auto p3 = jwt::verify("aaa");
    assert(p1.empty());
    assert(p2.empty());
    assert(p3.empty());
    std::cout << "[PASS] JWT garbage inputs rejected\n";
}

void test_base64url_roundtrip() {
    std::string original = R"({"sub":1,"username":"shak"})";
    std::vector<uint8_t> bytes(original.begin(), original.end());
    std::string encoded = jwt::base64url_encode(bytes);
    auto decoded_bytes = jwt::base64url_decode(encoded);
    std::string decoded(decoded_bytes.begin(), decoded_bytes.end());
    assert(decoded == original);
    // No padding chars in base64url
    assert(encoded.find('=') == std::string::npos);
    std::cout << "[PASS] Base64url roundtrip, no padding\n";
}

int main() {
    std::cout << "=== Running unit tests ===\n";
    test_sha256_deterministic();
    test_sha256_empty();
    test_jwt_create_verify();
    test_jwt_tampered_signature();
    test_jwt_wrong_user();
    test_jwt_garbage_input();
    test_base64url_roundtrip();
    std::cout << "=== All " << 7 << " tests passed ===\n";
    return 0;
}