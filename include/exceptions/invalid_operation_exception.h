#pragma once
#include <string>
#include "exceptions/barbershop_exception.h"

class InvalidOperationException : public BarbershopException {
public:
    InvalidOperationException(const std::string& operation, const std::string& reason)
        : BarbershopException("Действие «" + operation + "» невозможно: " + reason + ".") {}
};
