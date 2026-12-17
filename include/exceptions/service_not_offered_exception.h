#pragma once
#include <string>
#include "exceptions/barbershop_exception.h"

class ServiceNotOfferedException : public BarbershopException {
public:
    ServiceNotOfferedException(const std::string& masterName, const std::string& serviceName)
        : BarbershopException("Мастер «" + masterName + "» не оказывает услугу «" + serviceName + "».") {}
};
