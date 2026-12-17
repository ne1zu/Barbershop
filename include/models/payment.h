#pragma once
#include <compare>
#include <string>
#include <iostream>
#include <memory>
#include "models/appointment.h"
#include "models/datetime.h"

enum class PaymentMethod { Cash, Card };

std::string paymentMethodToString(PaymentMethod method);
bool parsePaymentMethod(std::string_view text, PaymentMethod& method);

class Payment {
private:
    int id;
    std::shared_ptr<Appointment> appointment;
    double amount;
    int discountPercent;
    PaymentMethod method;
    DateTime paidAt;
    static int counter;

public:
    Payment(std::shared_ptr<Appointment> appointmentValue, double amountValue, int discountValue,
        PaymentMethod methodValue, const DateTime& paidAtValue);
    Payment(int idValue, std::shared_ptr<Appointment> appointmentValue, double amountValue, int discountValue,
        PaymentMethod methodValue, const DateTime& paidAtValue);

    int getId() const;
    std::shared_ptr<Appointment> getAppointment() const;
    double getAmount() const;
    int getDiscountPercent() const;
    PaymentMethod getMethod() const;
    DateTime getPaidAt() const;

    bool operator==(const Payment& other) const;
    std::partial_ordering operator<=>(const Payment& other) const;

    void printInfo(std::ostream& os) const;

    friend std::ostream& operator<<(std::ostream& os, const Payment& payment) { return payment.writeTo(os); }
    std::ostream& writeTo(std::ostream& os) const;
};
