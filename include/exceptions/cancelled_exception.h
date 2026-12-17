#pragma once
#include "exceptions/barbershop_exception.h"

class CancelledException : public BarbershopException {
public:
    CancelledException() : BarbershopException("Действие отменено.") {}
};
