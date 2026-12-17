#pragma once
#include <format>
#include <string>
#include "exceptions/barbershop_exception.h"

class FileFormatException : public BarbershopException {
private:
    int line;

public:
    FileFormatException(int lineNumber,
        const std::string& message) : BarbershopException(std::format("Ошибка данных в строке {}: {}", lineNumber,
        message)), line(lineNumber) {} int getLine() const { return line; }
};
