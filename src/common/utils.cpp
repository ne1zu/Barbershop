#include "common/utils.h"
#include <algorithm>
#include <format>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>
#include "common/config.h"
#include "exceptions/invalid_data_exception.h"

bool isBlank(std::string_view text) {
    return text.find_first_not_of(" \t\r\n") == std::string_view::npos;
}

bool isStorableText(std::string_view text) {
    return text.find_first_of("|\r\n") == std::string_view::npos;
}

bool isDigits(std::string_view text) {
    if (text.empty()) return false;
    return std::ranges::all_of(text, [](char symbol) { return std::isdigit(static_cast<unsigned char>(symbol)) != 0; });
}

bool isValidPhone(std::string_view phone) {
    if (phone.size() != 13 || !phone.starts_with("+375")) return false;
    for (std::size_t i = 4; i < phone.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(phone[i]))) return false;
    }
    return true;
}

bool isValidLogin(std::string_view login) {
    if (login.size() < 3 || login.size() > 20) return false;
    return std::ranges::all_of(login, [](char symbol) {
        return std::isalnum(static_cast<unsigned char>(symbol)) != 0 || symbol == '_';
    });
}

double roundMoney(double value) {
    return std::round(value * 100.0) / 100.0;
}

std::string formatMoney(double value) {
    return std::format("{:.2f}", value);
}

std::string formatMinutes(int minutes) {
    return std::format("{:02}:{:02}", minutes / 60, minutes % 60);
}

std::string makePasswordHash(std::string_view password) {
    if (static_cast<int>(password.size()) < MIN_PASSWORD_LENGTH) {
        throw InvalidDataException("пароль", std::format("не короче {} символов", MIN_PASSWORD_LENGTH));
    }
    return hashPassword(password);
}
