#pragma once
#include <compare>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include "models/appointment.h"
#include "models/datetime.h"

class Review {
private:
    int id;
    std::shared_ptr<Appointment> appointment;
    int rating;
    std::string comment;
    DateTime createdAt;
    static int counter;

public:
    Review(std::shared_ptr<Appointment> appointmentValue, int ratingValue, std::string_view commentValue,
        const DateTime& createdValue);
    Review(int idValue, std::shared_ptr<Appointment> appointmentValue, int ratingValue,
        std::string_view commentValue, const DateTime& createdValue);

    int getId() const;
    std::shared_ptr<Appointment> getAppointment() const;
    std::shared_ptr<Client> getClient() const;
    std::shared_ptr<Master> getMaster() const;
    int getRating() const;
    std::string getComment() const;
    DateTime getCreatedAt() const;

    bool operator==(const Review& other) const;
    std::strong_ordering operator<=>(const Review& other) const;

    void printInfo(std::ostream& os) const;

    friend std::ostream& operator<<(std::ostream& os, const Review& review) { return review.writeTo(os); }
    std::ostream& writeTo(std::ostream& os) const;
};
