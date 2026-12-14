#pragma once
#include <string>
#include <string_view>

namespace passwords {
    std::string sha256Hex(std::string_view data);
    std::string pbkdf2Hex(std::string_view password, std::string_view salt, int iterations);
}

std::string hashPassword(std::string_view password);
bool verifyPassword(std::string_view password, std::string_view stored);
bool isValidPasswordHash(std::string_view stored);
const std::string& defaultClientPasswordHash();
