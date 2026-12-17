#pragma once
#include <compare>
#include <string>
#include <iostream>
#include <memory>
#include "models/client.h"
#include "models/master.h"
#include "models/service.h"
#include "models/datetime.h"

enum class AppointmentStatus { Pending, Confirmed, Arrived, NoShow, Cancelled };

std::string statusToString(AppointmentStatus status);
std::string statusTitle(AppointmentStatus status);
bool parseStatus(std::string_view text, AppointmentStatus& status);

class Appointment {
private:
    int id;
    std::shared_ptr<Client> client;
    std::shared_ptr<Master> master;
    std::shared_ptr<Service> service;
    double price;
    int duration;
    DateTime start;
    DateTime createdAt;
    AppointmentStatus status;
    bool firstVisit;
    bool paid;
    bool reviewed = false;
    static int counter;

    friend class Barbershop;
    void setStatus(AppointmentStatus statusValue);
    void setStart(const DateTime& startValue);
    void markPaid();
    void markReviewed(bool value);
    void setMaster(std::shared_ptr<Master> masterValue);
    void setPriceAndDuration(double priceValue, int durationValue);
    void assignId();

public:
    Appointment(std::shared_ptr<Client> clientValue, std::shared_ptr<Master> masterValue,
        std::shared_ptr<Service> serviceValue, const DateTime& startValue);
    Appointment(int idValue, std::shared_ptr<Client> clientValue, std::shared_ptr<Master> masterValue,
        std::shared_ptr<Service> serviceValue, double priceValue, int durationValue, const DateTime& startValue,
        AppointmentStatus statusValue, bool firstVisitValue, bool paidValue, const DateTime& createdValue);

    int getId() const;
    std::shared_ptr<Client> getClient() const;
    std::shared_ptr<Master> getMaster() const;
    std::shared_ptr<Service> getService() const;
    double getPrice() const;
    int getDuration() const;
    DateTime getStart() const;
    DateTime getEnd() const;
    DateTime getCreatedAt() const;
    void setCreatedAt(const DateTime& createdValue);
    AppointmentStatus getStatus() const;
    std::string getTimeRange() const;

    bool isActive() const;
    bool occupiesTime() const;
    bool isFirstVisit() const;
    bool isPaid() const;
    bool isReviewed() const;
    bool canTransitionTo(AppointmentStatus newStatus) const;
    bool overlapsInterval(const DateTime& otherStart, int otherDuration) const;

    bool operator==(const Appointment& other) const;
    std::strong_ordering operator<=>(const Appointment& other) const;

    std::string getEntityType() const;
    void printInfo(std::ostream& os) const;
    std::string classify() const;

    friend std::ostream& operator<<(std::ostream& os, const Appointment& appointment) { return appointment.writeTo(os); }
    std::ostream& writeTo(std::ostream& os) const;
};
