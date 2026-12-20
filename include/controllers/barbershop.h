#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <deque>
#include <memory>
#include <iostream>
#include "models/person.h"
#include "models/client.h"
#include "models/master.h"
#include "models/administrator.h"
#include "models/service.h"
#include "models/appointment.h"
#include "models/payment.h"
#include "models/review.h"
#include "models/datetime.h"
#include "common/collection.h"
#include "storage/logger.h"

class Barbershop { // NOSONAR: cohesive domain/UI class, splitting adds no value
private:
    std::string name;
    std::string address;

    Collection<Client> clients;
    Collection<Master> masters;
    Collection<Administrator> administrators;
    Collection<Service> services;
    Collection<Appointment> appointments;
    Collection<Payment> payments;
    Collection<Review> reviews;

    std::shared_ptr<Logger> journal;
    mutable std::deque<std::string> recentEvents;

    bool isLoginTaken(std::string_view login) const;
    std::shared_ptr<Appointment> findConflict(const Master* master, const Client* client,
        const DateTime& start, int duration, const Appointment* ignored) const;
    void updateRating(const std::shared_ptr<Master>& master);
    void checkAvailability(const Master& master, const Client& client, const DateTime& start,
        int duration, const Appointment* ignored) const;

public:
    Barbershop(std::string_view nameValue, std::string_view addressValue);

    std::string getName() const;
    std::string getAddress() const;
    void setName(std::string_view nameValue);
    void setAddress(std::string_view addressValue);

    const Collection<Client>& getClients() const;
    const Collection<Master>& getMasters() const;
    const Collection<Administrator>& getAdministrators() const;
    const Collection<Service>& getServices() const;
    const Collection<Appointment>& getAppointments() const;
    const Collection<Payment>& getPayments() const;
    const Collection<Review>& getReviews() const;
    std::vector<std::shared_ptr<Review>> getMasterReviews(const Master& master) const;
    std::vector<std::shared_ptr<Person>> getAllPeople() const;

    void setJournal(const std::string& filename);
    void log(const std::string& event, const std::string& details = "") const;
    const std::deque<std::string>& getRecentEvents() const;
    void replaceContent(Barbershop&& other);
    void restoreAppointment(std::shared_ptr<Appointment> appointment);
    void restorePayment(std::shared_ptr<Payment> payment);
    void restoreReview(std::shared_ptr<Review> review);
    void recalculateRatings();

    Barbershop& operator+=(std::shared_ptr<Client> client);
    Barbershop& operator+=(std::shared_ptr<Master> master);
    Barbershop& operator+=(std::shared_ptr<Administrator> administrator);
    Barbershop& operator+=(std::shared_ptr<Service> service);
    Barbershop& operator+=(std::shared_ptr<Appointment> appointment);

    Barbershop& operator-=(std::shared_ptr<Client> client);
    Barbershop& operator-=(std::shared_ptr<Master> master);
    Barbershop& operator-=(std::shared_ptr<Administrator> administrator);
    Barbershop& operator-=(std::shared_ptr<Service> service);
    Barbershop& operator-=(std::shared_ptr<Appointment> appointment);

    std::shared_ptr<Client> loginClient(std::string_view phone) const;
    std::shared_ptr<Person> loginStaff(std::string_view login, std::string_view password) const;
    std::shared_ptr<Person> loginUser(std::string_view identifier, std::string_view password) const;

    bool isSlotFree(const Master& master, const Client* client, const DateTime& start, int duration) const;

    std::shared_ptr<Appointment> book(std::shared_ptr<Client> client, std::shared_ptr<Master> master,
        std::shared_ptr<Service> service, const DateTime& start, std::shared_ptr<Person> actor);
    void moveAppointment(std::shared_ptr<Appointment> appointment, std::shared_ptr<Master> newMaster,
        const DateTime& newStart, std::shared_ptr<Person> actor, bool apply = true);
    void reschedule(std::shared_ptr<Appointment> appointment, const DateTime& newStart,
        std::shared_ptr<Person> actor, bool apply = true);
    void changeStatus(std::shared_ptr<Appointment> appointment, AppointmentStatus newStatus,
        std::shared_ptr<Person> actor);
    std::shared_ptr<Payment> pay(std::shared_ptr<Appointment> appointment, PaymentMethod method,
        std::shared_ptr<Person> actor, const DateTime& paidAt = DateTime::now());

    void changeSchedule(std::shared_ptr<Master> master, int startMinute, int endMinute, int dayOff,
        std::shared_ptr<Person> actor);
    void setOffer(std::shared_ptr<Master> master, std::shared_ptr<Service> service, double customPrice,
        int customDuration, std::shared_ptr<Person> actor);
    void removeOffer(std::shared_ptr<Master> master, std::shared_ptr<Service> service,
        std::shared_ptr<Person> actor);

    std::shared_ptr<Review> addReview(std::shared_ptr<Appointment> appointment, int rating,
        std::string_view comment, std::shared_ptr<Person> actor);
    void removeReview(std::shared_ptr<Review> review, std::shared_ptr<Person> actor);

    void banClient(std::shared_ptr<Client> client, std::string_view reason, std::shared_ptr<Person> actor);
    void unbanClient(std::shared_ptr<Client> client, std::shared_ptr<Person> actor);
    void addClientNote(std::shared_ptr<Client> client, std::string_view text, std::shared_ptr<Person> actor);
    // Ручная правка числа визитов: только владелец, обязательная причина, след остаётся в заметках и журнале.
    // Сколько предстоящих активных записей на услугу сохранят прежние длительность или цену после её изменения.
    int countUpcomingWithOldTerms(const Service& changed) const;
    // То же для личных цены и длительности мастера (0 в качестве значения означает «авто»).
    int countUpcomingWithOldTerms(const Master& master, const Service& service, double customPrice,
        int customDuration) const;
    void changeClientVisits(std::shared_ptr<Client> client, int visits, std::string_view reason,
        std::shared_ptr<Person> actor);

    friend std::ostream& operator<<(std::ostream& os, const Barbershop& barbershop) { return barbershop.writeTo(os); }
    std::ostream& writeTo(std::ostream& os) const;
};