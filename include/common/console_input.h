#pragma once
#include <functional>
#include <iostream>
#include <type_traits>
#include <string>
#include <string_view>
#include "models/datetime.h"
#include "exceptions/invalid_data_exception.h"

std::string readTextFrom(std::istream& is, const std::string& prompt);
std::string readLine(const std::string& prompt);

bool parseNumber(const std::string& text, int& value);
bool parseNumber(const std::string& text, double& value);

int readMenuChoice();
int readSubmenuChoice(int maxChoice);
int readInteger(const std::string& prompt);
int readIntValue(const std::string& prompt, int minValue, int maxValue);
double readDouble(const std::string& prompt);
DateTime readDate(const std::string& prompt);
DateTime readDateTime(const std::string& prompt);
int readClock(const std::string& prompt);

template <typename T, typename Setter>
std::string askText(std::istream& is, const std::string& prompt, T& probe, Setter setter) {
    while (true) {
        std::string text = readTextFrom(is, prompt);
        try {
            std::invoke(setter, probe, std::string_view(text));
            return text;
        }
        catch (const InvalidDataException& error) {
            std::cout << "[ERROR] " << error.what() << " Try again or press Enter to cancel.\n";
        }
    }
}

template <typename Setter>
struct SetterArgument;

template <typename Owner, typename Argument>
struct SetterArgument<void (Owner::*)(Argument)> {
    using type = std::remove_cv_t<std::remove_reference_t<Argument>>;
};

template <typename T, typename Setter>
auto askNumber(std::istream& is, const std::string& prompt, T& probe, Setter setter) {
    using Value = typename SetterArgument<Setter>::type;
    while (true) {
        std::string text = readTextFrom(is, prompt);
        Value value{};
        if (!parseNumber(text, value)) {
            std::cout << "[ERROR] A number was expected. Try again or press Enter to cancel.\n";
            continue;
        }
        try {
            std::invoke(setter, probe, value);
            return value;
        }
        catch (const InvalidDataException& error) {
            std::cout << "[ERROR] " << error.what() << " Try again or press Enter to cancel.\n";
        }
    }
}

template <typename T>
T readEntity() {
    T entity;
    std::cout << "(press Enter on an empty line to cancel)\n";
    std::cin >> entity;
    return entity;
}
