#pragma once
#include "exceptions/barbershop_exception.h"

class AuthenticationException : public BarbershopException {
public:
    AuthenticationException() : BarbershopException("Неверный логин или пароль.") {}
};
