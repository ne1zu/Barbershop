#pragma once
#include <memory>
#include <iostream>
#include "models/service.h"

class MasterService {
private:
    std::shared_ptr<Service> service;
    double customPrice = 0.0;
    int customDuration = 0;

public:
    explicit MasterService(std::shared_ptr<Service> serviceValue, double priceValue = 0.0, int durationValue = 0);

    std::shared_ptr<Service> getService() const;
    double getCustomPrice() const;
    int getCustomDuration() const;
    bool hasCustomPrice() const;
    bool hasCustomDuration() const;

    void setCustomPrice(double priceValue);
    void setCustomDuration(int durationValue);

    bool operator==(const MasterService& other) const;

    friend std::ostream& operator<<(std::ostream& os, const MasterService& offer) { return offer.writeTo(os); }
    std::ostream& writeTo(std::ostream& os) const;
};
