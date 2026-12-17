#pragma once
#include <compare>
#include <string>
#include <string_view>
#include <memory>
#include <iostream>
#include "models/person.h"
#include "models/service.h"
#include "models/master_service.h"
#include "common/collection.h"
#include "models/datetime.h"

class Master : public Person {
private:
    std::string login;
    std::string passwordHash;
    int experience;
    double rating;
    int workStart;
    int workEnd;
    int dayOff;
    Collection<MasterService> offers;
    static int counter;

    friend class Barbershop;
    void setRating(double ratingValue);

public:
    Master();
    Master(std::string_view name, std::string_view phone, std::string_view login,
        std::string_view password, int experience, double rating);
    Master(int idValue, std::string_view name, std::string_view phone, std::string_view login,
        std::string_view hash, int experience, double rating, int startMinute, int endMinute, int dayOffValue);

    std::string getLogin() const;
    std::string getPasswordHash() const;
    int getExperience() const;
    double getRating() const;
    int getWorkStart() const;
    int getWorkEnd() const;
    int getDayOff() const;
    const Collection<MasterService>& getOffers() const;

    void setLogin(std::string_view loginValue);
    void setPassword(std::string_view password);
    void setExperience(int experienceValue);
    void setWorkHours(int startMinute, int endMinute);
    void setDayOff(int dayValue);

    bool checkPassword(std::string_view password) const;
    bool worksAt(const DateTime& start, int duration) const;

    void setOffer(std::shared_ptr<Service> service, double customPrice, int customDuration);
    bool removeOffer(int serviceId);
    std::shared_ptr<MasterService> findOffer(int serviceId) const;
    bool canPerform(const Service& service) const;
    double calculatePrice(const Service& service) const;
    int calculateDuration(const Service& service) const;

    bool operator==(const Master& other) const;
    std::partial_ordering operator<=>(const Master& other) const;

    std::string getEntityType() const override;
    std::string classify() const override;
    double getPriceFactor() const override;
    void printInfo(std::ostream& os) const override;

    friend std::istream& operator>>(std::istream& is, Master& master) { return master.readFrom(is); }
    std::istream& readFrom(std::istream& is);
};
