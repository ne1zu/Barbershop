#include "controllers/barbershop.h"
#include "common/config.h"
#include "common/utils.h"
#include "controllers/predicates.h"
#include "exceptions/exceptions.h"
#include <format>
#include <algorithm>
#include <cstddef>
#include <cmath>

namespace {
    bool isStaff(const std::shared_ptr<Person>& actor) {
        return dynamic_cast<const Master*>(actor.get()) != nullptr
            || dynamic_cast<const Administrator*>(actor.get()) != nullptr;
    }

    bool isAdministrator(const std::shared_ptr<Person>& actor) {
        return dynamic_cast<const Administrator*>(actor.get()) != nullptr;
    }

    bool isShopOwner(const std::shared_ptr<Person>& actor) {
        const auto* administrator = dynamic_cast<const Administrator*>(actor.get());
        return administrator != nullptr && administrator->isOwner();
    }

    std::string trimmed(std::string_view text) {
        constexpr std::string_view spaces = " \t";
        const std::size_t first = text.find_first_not_of(spaces);
        if (first == std::string_view::npos) return {};
        return std::string(text.substr(first, text.find_last_not_of(spaces) - first + 1));
    }

    // Длина в символах, а не в байтах: кириллица в UTF-8 занимает по два байта.
    int symbolCount(const std::string& text) {
        return static_cast<int>(std::ranges::count_if(text, [](char symbol) {
            return (static_cast<std::byte>(symbol) & std::byte{ 0xC0 }) != std::byte{ 0x80 };
        }));
    }

    std::string requireVisitsReason(std::string_view reason) {
        std::string result = trimmed(reason);
        if (!isStorableText(result)) {
            throw InvalidDataException("причина", "не должна содержать «|» и переводов строки");
        }
        if (symbolCount(result) < MIN_VISITS_REASON_LENGTH) {
            throw InvalidDataException("причина", std::format("не короче {} символов", MIN_VISITS_REASON_LENGTH));
        }
        return result;
    }

    bool isUpcomingFor(const Appointment& item, const DateTime& now, int serviceId) {
        return item.isActive() && item.getStart() > now && item.getService()->getId() == serviceId;
    }

    bool termsDiffer(const Appointment& item, int duration, double price) {
        constexpr double priceTolerance = 0.005;
        return duration != item.getDuration() || std::abs(price - item.getPrice()) > priceTolerance;
    }

    bool isOwnerOf(const std::shared_ptr<Person>& actor, const Appointment& appointment) {
        const Person* owner = appointment.getClient().get();
        return actor.get() == owner;
    }

    void requireActor(const std::shared_ptr<Person>& actor) {
        if (!actor) throw NullObjectException("Barbershop", "actor");
    }

    void requireMovable(const Appointment& appointment) {
        if (appointment.isPaid()) {
            throw InvalidOperationException("перенос", "оплаченную запись перенести нельзя");
        }
        if (!appointment.isActive()) {
            throw InvalidOperationException("перенос", std::format("запись в статусе «{}» уже нельзя перенести",
                statusTitle(appointment.getStatus())));
        }
        if (appointment.getClient()->isBanned()) {
            throw ClientBannedException(appointment.getClient()->getName());
        }
    }

    void requireValidNewStart(const DateTime& newStart) {
        if (newStart < DateTime::now()) {
            throw InvalidDataException("дата и время", "нельзя записать на прошедшее время");
        }
        if (newStart.getMinute() % GRID_STEP_MINUTES != 0) {
            throw InvalidDataException("время", std::format("кратно {} минутам", GRID_STEP_MINUTES));
        }
    }

    void requireStaff(const std::shared_ptr<Person>& actor, const std::string& action) {
        requireActor(actor);
        if (!isStaff(actor)) throw AccessDeniedException(action);
    }

    void requireCanManage(const std::shared_ptr<Person>& actor, const std::shared_ptr<Master>& master,
        const std::string& action) {
        requireStaff(actor, action);
        if (!master) throw NullObjectException("Barbershop", "master");
        if (!isAdministrator(actor) && actor.get() != master.get()) {
            throw AccessDeniedException(action + " другого мастера");
        }
    }

    void checkClientTimeLimit(const std::shared_ptr<Person>& actor, const Appointment& appointment,
        const std::string& operation) {
        if (isStaff(actor)) return;
        long long minutesLeft = appointment.getStart().toMinutes() - DateTime::now().toMinutes();
        if (minutesLeft < CANCEL_LIMIT_HOURS * 60) {
            throw InvalidOperationException(operation,
                std::format("клиент может сделать это не позже чем за {} ч до начала, позвоните в барбершоп", CANCEL_LIMIT_HOURS));
        }
    }
}

Barbershop::Barbershop(std::string_view nameValue, std::string_view addressValue) {
    setName(nameValue);
    setAddress(addressValue);
}

std::string Barbershop::getName() const { return name; }
std::string Barbershop::getAddress() const { return address; }

void Barbershop::setName(std::string_view nameValue) {
    if (isBlank(nameValue)) throw InvalidDataException("название барбершопа", "не может быть пустым");
    if (!isStorableText(nameValue)) {
        throw InvalidDataException("название барбершопа", "не должно содержать «|» и переводов строки");
    }
    name = nameValue;
}

void Barbershop::setAddress(std::string_view addressValue) {
    if (isBlank(addressValue)) throw InvalidDataException("адрес", "не может быть пустым");
    if (!isStorableText(addressValue)) throw InvalidDataException("адрес", "не должно содержать «|» и переводов строки");
    address = addressValue;
}

const Collection<Client>& Barbershop::getClients() const { return clients; }
const Collection<Master>& Barbershop::getMasters() const { return masters; }
const Collection<Administrator>& Barbershop::getAdministrators() const { return administrators; }
const Collection<Service>& Barbershop::getServices() const { return services; }
const Collection<Appointment>& Barbershop::getAppointments() const { return appointments; }
const Collection<Payment>& Barbershop::getPayments() const { return payments; }
const Collection<Review>& Barbershop::getReviews() const { return reviews; }

std::vector<std::shared_ptr<Review>> Barbershop::getMasterReviews(const Master& master) const {
    std::vector<std::shared_ptr<Review>> result;
    for (const auto& review : reviews) {
        if (*review->getMaster() == master) result.push_back(review);
    }
    std::ranges::stable_sort(result,
        [](const std::shared_ptr<Review>& first, const std::shared_ptr<Review>& second) {
            return *second < *first;
        });
    return result;
}

void Barbershop::updateRating(const std::shared_ptr<Master>& master) { // NOSONAR: changes shared objects, const would be misleading
    int count = 0;
    double sum = 0.0;
    for (const auto& review : reviews) {
        if (!(*review->getMaster() == *master)) continue;
        sum += review->getRating();
        count++;
    }
    master->setRating(count == 0 ? 0.0 : std::round(sum / count * 10.0) / 10.0);
}

void Barbershop::recalculateRatings() {
    for (const auto& master : masters) updateRating(master);
}

void Barbershop::setJournal(const std::string& filename) {
    journal = std::make_shared<Logger>(filename);
}

void Barbershop::log(const std::string& event, const std::string& details) const {
    if (!journal) return;
    recentEvents.push_back(Logger::makeLine(event, details));
    if (static_cast<int>(recentEvents.size()) > RECENT_EVENTS_LIMIT) recentEvents.pop_front();
    journal->log(event, details);
}

const std::deque<std::string>& Barbershop::getRecentEvents() const { return recentEvents; }

void Barbershop::replaceContent(Barbershop&& other) {
    name = std::move(other.name);
    address = std::move(other.address);
    clients = std::move(other.clients);
    masters = std::move(other.masters);
    administrators = std::move(other.administrators);
    services = std::move(other.services);
    appointments = std::move(other.appointments);
    payments = std::move(other.payments);
    reviews = std::move(other.reviews);
}

bool Barbershop::isLoginTaken(std::string_view login) const {
    for (const auto& other : clients) {
        if (other->getLogin() == login) return true;
    }
    for (const auto& master : masters) {
        if (master->getLogin() == login) return true;
    }
    if (std::ranges::any_of(administrators, [&login](const auto& administrator) {
        return administrator->getLogin() == login;
    })) {
        return true;
    }
    return false;
}

void Barbershop::restoreAppointment(std::shared_ptr<Appointment> appointment) {
    if (!appointment) throw NullObjectException("Barbershop::restoreAppointment", "appointment");
    if (!clients.contains(*appointment->getClient()) || !masters.contains(*appointment->getMaster())
        || !services.contains(*appointment->getService())) {
        throw LinkViolationException(std::format("записи №{}", appointment->getId()),
            "клиент, мастер и услуга должны быть зарегистрированы в барбершопе");
    }
    if (appointments.contains(*appointment)) {
        throw DuplicateObjectException("Запись №", std::to_string(appointment->getId()));
    }
    if (appointment->occupiesTime()) {
        if (std::shared_ptr<Appointment> masterConflict = findConflict(appointment->getMaster().get(), nullptr,
            appointment->getStart(), appointment->getDuration(), nullptr);
            masterConflict) {
            throw TimeAlreadyBookedException("Мастер", appointment->getMaster()->getName(),
                masterConflict->getTimeRange());
        }
        std::shared_ptr<Appointment> clientConflict = findConflict(nullptr, appointment->getClient().get(),
            appointment->getStart(), appointment->getDuration(), nullptr);
        if (clientConflict) {
            throw TimeAlreadyBookedException("Клиент", appointment->getClient()->getName(),
                clientConflict->getTimeRange());
        }
    }
    appointments.add(appointment);
}

void Barbershop::restorePayment(std::shared_ptr<Payment> payment) {
    if (!payment) throw NullObjectException("Barbershop::restorePayment", "payment");
    if (!appointments.contains(*payment->getAppointment())) {
        throw LinkViolationException(std::format("платежа №{}", payment->getId()),
            "запись не зарегистрирована в барбершопе");
    }
    if (payments.contains(*payment)) {
        throw DuplicateObjectException("Платёж №", std::to_string(payment->getId()));
    }
    if (!payment->getAppointment()->isPaid()) {
        throw InvalidOperationException("восстановление платежа",
            std::format("запись №{} не отмечена как оплаченная", payment->getAppointment()->getId()));
    }
    for (const auto& other : payments) {
        if (other->getAppointment() == payment->getAppointment()) {
            throw DuplicateObjectException("Платёж по записи №", std::to_string(payment->getAppointment()->getId()));
        }
    }
    payments.add(payment);
}

void Barbershop::restoreReview(std::shared_ptr<Review> review) {
    if (!review) throw NullObjectException("Barbershop::restoreReview", "review");
    std::shared_ptr<Appointment> appointment = review->getAppointment();
    if (!appointments.contains(*appointment)) {
        throw LinkViolationException(std::format("отзыва №{}", review->getId()),
            "запись не зарегистрирована в барбершопе");
    }
    if (reviews.contains(*review)) {
        throw DuplicateObjectException("Отзыв №", std::to_string(review->getId()));
    }
    if (!appointment->isPaid() || appointment->getStatus() != AppointmentStatus::Arrived) {
        throw InvalidOperationException("восстановление отзыва", std::format("визит №{} не оплачен или не завершён",
            appointment->getId()));
    }
    if (appointment->isReviewed()) {
        throw DuplicateObjectException("Отзыв на визит №", std::to_string(appointment->getId()));
    }
    reviews.add(review);
    appointment->markReviewed(true);
    updateRating(appointment->getMaster());
}

std::vector<std::shared_ptr<Person>> Barbershop::getAllPeople() const {
    std::vector<std::shared_ptr<Person>> result;
    for (const auto& administrator : administrators) result.push_back(administrator);
    for (const auto& master : masters) result.push_back(master);
    for (const auto& client : clients) result.push_back(client);
    return result;
}

Barbershop& Barbershop::operator+=(std::shared_ptr<Client> client) {
    if (!client) throw NullObjectException("Barbershop::operator+=", "client");
    if (isBlank(client->getName())) throw InvalidDataException("клиент", "у клиента нет имени или телефона");
    if (clients.contains(*client)) throw DuplicateObjectException("Клиент с телефоном", client->getPhone());
    if (isLoginTaken(client->getLogin())) throw DuplicateObjectException("Пользователь с логином", client->getLogin());
    clients.add(client);
    log("ADD", "Client '" + client->getName() + "'");
    return *this;
}

Barbershop& Barbershop::operator+=(std::shared_ptr<Master> master) {
    if (!master) throw NullObjectException("Barbershop::operator+=", "master");
    if (isBlank(master->getName())) throw InvalidDataException("мастер", "у мастера нет имени или логина");
    if (masters.contains(*master)) throw DuplicateObjectException("Мастер с логином", master->getLogin());
    if (isLoginTaken(master->getLogin())) throw DuplicateObjectException("Пользователь с логином", master->getLogin());
    masters.add(master);
    log("ADD", "Master '" + master->getName() + "'");
    return *this;
}

Barbershop& Barbershop::operator+=(std::shared_ptr<Administrator> administrator) {
    if (!administrator) throw NullObjectException("Barbershop::operator+=", "administrator");
    if (isBlank(administrator->getName())) {
        throw InvalidDataException("администратор", "у администратора нет имени или логина");
    }
    if (administrators.contains(*administrator)) {
        throw DuplicateObjectException("Администратор с логином", administrator->getLogin());
    }
    if (isLoginTaken(administrator->getLogin())) {
        throw DuplicateObjectException("Пользователь с логином", administrator->getLogin());
    }
    administrators.add(administrator);
    log("ADD", "Administrator '" + administrator->getName() + "'");
    return *this;
}

Barbershop& Barbershop::operator+=(std::shared_ptr<Service> service) {
    if (!service) throw NullObjectException("Barbershop::operator+=", "service");
    if (isBlank(service->getName())) throw InvalidDataException("услуга", "у услуги нет названия");
    if (services.contains(*service)) throw DuplicateObjectException("Услуга", service->getName());
    services.add(service);
    log("ADD", "Service '" + service->getName() + "'");
    return *this;
}

Barbershop& Barbershop::operator+=(std::shared_ptr<Appointment> appointment) {
    if (!appointment) throw NullObjectException("Barbershop::operator+=", "appointment");
    if (!clients.contains(*appointment->getClient()) || !masters.contains(*appointment->getMaster())
        || !services.contains(*appointment->getService())) {
        throw LinkViolationException("записи клиента «" + appointment->getClient()->getName() + "»",
            "клиент, мастер и услуга должны быть зарегистрированы в барбершопе");
    }
    if (appointment->getClient()->isBanned()) {
        throw ClientBannedException(appointment->getClient()->getName());
    }
    checkAvailability(*appointment->getMaster(), *appointment->getClient(), appointment->getStart(),
        appointment->getDuration(), nullptr);
    appointment->assignId();
    appointments.add(appointment);
    return *this;
}

Barbershop& Barbershop::operator-=(std::shared_ptr<Client> client) {
    if (!client) throw NullObjectException("Barbershop::operator-=", "client");
    int index = clients.indexOf(*client);
    if (index < 0) throw ObjectNotFoundException("Клиент", client->getPhone());
    if (int used = countIf(appointments, isOfClient, *client); used > 0) {
        throw LinkViolationException(std::format("клиента «{}»", client->getName()),
            std::format("{} записей в истории связаны с этим клиентом", used));
    }
    clients.removeAt(index);
    log("REMOVE", "Client '" + client->getName() + "'");
    return *this;
}

Barbershop& Barbershop::operator-=(std::shared_ptr<Master> master) {
    if (!master) throw NullObjectException("Barbershop::operator-=", "master");
    int index = masters.indexOf(*master);
    if (index < 0) throw ObjectNotFoundException("Мастер", master->getLogin());
    if (int used = countIf(appointments, isOfMaster, *master); used > 0) {
        throw LinkViolationException(std::format("мастера «{}»", master->getName()),
            std::format("{} записей в истории связаны с этим мастером", used));
    }
    masters.removeAt(index);
    log("REMOVE", "Master '" + master->getName() + "'");
    return *this;
}

Barbershop& Barbershop::operator-=(std::shared_ptr<Administrator> administrator) {
    if (!administrator) throw NullObjectException("Barbershop::operator-=", "administrator");
    int index = administrators.indexOf(*administrator);
    if (index < 0) throw ObjectNotFoundException("Администратор", administrator->getLogin());
    if (administrators.getCount() == 1) {
        throw InvalidOperationException("удаление администратора", "нельзя удалить последнего администратора");
    }
    administrators.removeAt(index);
    log("REMOVE", "Administrator '" + administrator->getName() + "'");
    return *this;
}

Barbershop& Barbershop::operator-=(std::shared_ptr<Service> service) {
    if (!service) throw NullObjectException("Barbershop::operator-=", "service");
    int index = services.indexOf(*service);
    if (index < 0) throw ObjectNotFoundException("Услуга", service->getName());
    if (int used = countIf(appointments, isOfService, *service); used > 0) {
        throw LinkViolationException(std::format("услуги «{}»", service->getName()),
            std::format("{} записей в истории используют эту услугу", used));
    }
    for (const auto& master : masters) master->removeOffer(service->getId());
    services.removeAt(index);
    log("REMOVE", "Service '" + service->getName() + "'");
    return *this;
}

Barbershop& Barbershop::operator-=(std::shared_ptr<Appointment> appointment) {
    if (!appointment) throw NullObjectException("Barbershop::operator-=", "appointment");
    int index = appointments.indexOf(*appointment);
    if (index < 0) throw ObjectNotFoundException("Запись №", std::to_string(appointment->getId()));
    if (appointment->isPaid()) {
        throw LinkViolationException(std::format("записи №{}", appointment->getId()), "к ней привязан платёж");
    }
    appointments.removeAt(index);
    log("DELETE", std::format("Appointment #{}", appointment->getId()));
    return *this;
}

std::shared_ptr<Client> Barbershop::loginClient(std::string_view phone) const {
    for (const auto& client : clients) {
        if (client->getPhone() == phone) return client;
    }
    throw ObjectNotFoundException("Клиент с телефоном", std::string(phone));
}

std::shared_ptr<Person> Barbershop::loginStaff(std::string_view login, std::string_view password) const {
    for (const auto& master : masters) {
        if (master->getLogin() == login && master->checkPassword(password)) return master;
    }
    for (const auto& administrator : administrators) {
        if (administrator->getLogin() == login && administrator->checkPassword(password)) return administrator;
    }
    throw AuthenticationException();
}

std::shared_ptr<Person> Barbershop::loginUser(std::string_view identifier, std::string_view password) const {
    for (const auto& master : masters) {
        if (master->getLogin() != identifier || !master->checkPassword(password)) continue;
        return master;
    }
    for (const auto& administrator : administrators) {
        if (administrator->getLogin() != identifier || !administrator->checkPassword(password)) continue;
        return administrator;
    }
    for (const auto& client : clients) {
        if (client->getLogin() != identifier || !client->checkPassword(password)) continue;
        return client;
    }
    throw AuthenticationException();
}

std::shared_ptr<Appointment> Barbershop::findConflict(const Master* master, const Client* client,
    const DateTime& start, int duration, const Appointment* ignored) const {
    for (const auto& item : appointments) {
        if (item.get() == ignored || !item->occupiesTime()) continue;
        bool sameSide = (master && *item->getMaster() == *master) || (client && *item->getClient() == *client);
        if (sameSide && item->overlapsInterval(start, duration)) return item;
    }
    return nullptr;
}

void Barbershop::checkAvailability(const Master& master, const Client& client, const DateTime& start,
    int duration, const Appointment* ignored) const {
    if (!master.worksAt(start, duration)) {
        throw OutsideWorkingHoursException(master.getName(), start.toString());
    }
    if (std::shared_ptr<Appointment> masterConflict = findConflict(&master, nullptr, start, duration, ignored);
        masterConflict) {
        throw TimeAlreadyBookedException("Мастер", master.getName(), masterConflict->getTimeRange());
    }
    std::shared_ptr<Appointment> clientConflict = findConflict(nullptr, &client, start, duration, ignored);
    if (clientConflict) {
        throw TimeAlreadyBookedException("Клиент", client.getName(), clientConflict->getTimeRange());
    }
}

bool Barbershop::isSlotFree(const Master& master, const Client* client, const DateTime& start,
    int duration) const {
    if (!master.worksAt(start, duration)) return false;
    return findConflict(&master, client, start, duration, nullptr) == nullptr;
}

std::shared_ptr<Appointment> Barbershop::book(std::shared_ptr<Client> client, std::shared_ptr<Master> master,
    std::shared_ptr<Service> service, const DateTime& start, std::shared_ptr<Person> actor) {
    requireActor(actor);
    if (!client) throw NullObjectException("Barbershop::book", "client");
    if (!master) throw NullObjectException("Barbershop::book", "master");
    if (!isStaff(actor) && actor.get() != client.get()) {
        throw AccessDeniedException("записывать другого клиента");
    }
    if (dynamic_cast<const Master*>(actor.get()) != nullptr && actor.get() != master.get()) {
        throw AccessDeniedException("записываться к мастеру от имени другого мастера");
    }
    if (start < DateTime::now()) {
        throw InvalidDataException("дата и время", "нельзя записать на прошедшее время");
    }
    if (start.getMinute() % GRID_STEP_MINUTES != 0) {
        throw InvalidDataException("время", std::format("кратно {} минутам", GRID_STEP_MINUTES));
    }
    auto appointment = std::make_shared<Appointment>(client, master, service, start);
    *this += appointment;
    log("BOOK", std::format("Appointment #{} {}, client '{}', master '{}', by {}", appointment->getId(),
        appointment->getTimeRange(), client->getName(), master->getName(), actor->getName()));
    return appointment;
}

void Barbershop::moveAppointment(std::shared_ptr<Appointment> appointment, std::shared_ptr<Master> newMaster,
    const DateTime& newStart, std::shared_ptr<Person> actor, bool apply) {
    requireActor(actor);
    if (!appointment) throw NullObjectException("Barbershop::moveAppointment", "appointment");
    if (!newMaster) throw NullObjectException("Barbershop::moveAppointment", "master");
    if (newMaster.get() == appointment->getMaster().get()) {
        reschedule(appointment, newStart, actor, apply);
        return;
    }
    if (!isAdministrator(actor)) throw AccessDeniedException("передавать запись другому мастеру");
    if (!masters.contains(*newMaster)) throw ObjectNotFoundException("Мастер", newMaster->getName());
    requireMovable(*appointment);
    std::shared_ptr<Service> service = appointment->getService();
    if (!newMaster->canPerform(*service)) throw ServiceNotOfferedException(newMaster->getName(), service->getName());
    requireValidNewStart(newStart);
    const int newDuration = newMaster->calculateDuration(*service);
    const double newPrice = newMaster->calculatePrice(*service);
    checkAvailability(*newMaster, *appointment->getClient(), newStart, newDuration, appointment.get());
    if (!apply) return;
    const std::string oldMaster = appointment->getMaster()->getName();
    const DateTime oldStart = appointment->getStart();
    appointment->setMaster(newMaster);
    appointment->setPriceAndDuration(newPrice, newDuration);
    appointment->setStart(newStart);
    log("MOVE", std::format("Appointment #{} from {} {} to {} {} by {}", appointment->getId(), oldMaster,
        oldStart.toString(), newMaster->getName(), newStart.toString(), actor->getName()));
}

void Barbershop::reschedule(std::shared_ptr<Appointment> appointment, const DateTime& newStart, // NOSONAR: changes shared objects, const would be misleading
    std::shared_ptr<Person> actor, bool apply) {
    requireActor(actor);
    if (!appointment) throw NullObjectException("Barbershop::reschedule", "appointment");
    if (!isStaff(actor) && !isOwnerOf(actor, *appointment)) {
        throw AccessDeniedException("переносить запись другого клиента");
    }
    if (dynamic_cast<const Master*>(actor.get()) != nullptr
        && actor.get() != appointment->getMaster().get()) {
        throw AccessDeniedException("переносить запись другого мастера");
    }
    requireMovable(*appointment);
    if (!appointment->getMaster()->canPerform(*appointment->getService())) {
        throw ServiceNotOfferedException(appointment->getMaster()->getName(), appointment->getService()->getName());
    }
    checkClientTimeLimit(actor, *appointment, "перенос");
    requireValidNewStart(newStart);
    checkAvailability(*appointment->getMaster(), *appointment->getClient(), newStart,
        appointment->getDuration(), appointment.get());
    if (!apply) return;
    DateTime oldStart = appointment->getStart();
    appointment->setStart(newStart);
    log("RESCHEDULE", std::format("Appointment #{} from {} to {} by {}", appointment->getId(), oldStart.toString(),
        newStart.toString(), actor->getName()));
}

void Barbershop::changeStatus(std::shared_ptr<Appointment> appointment, AppointmentStatus newStatus, // NOSONAR: changes shared objects, const would be misleading
    std::shared_ptr<Person> actor) {
    requireActor(actor);
    if (!appointment) throw NullObjectException("Barbershop::changeStatus", "appointment");

    if (bool isCancel = newStatus == AppointmentStatus::Cancelled;
        !isStaff(actor) && !(isCancel && isOwnerOf(actor, *appointment))) {
        throw AccessDeniedException("ставить статус «" + statusTitle(newStatus) + "»");
    }
    if (dynamic_cast<const Master*>(actor.get()) != nullptr
        && actor.get() != appointment->getMaster().get()) {
        throw AccessDeniedException("менять статус записи другого мастера");
    }
    if (!appointment->canTransitionTo(newStatus)) {
        throw InvalidStatusTransitionException(statusTitle(appointment->getStatus()), statusTitle(newStatus));
    }

    DateTime now = DateTime::now();
    if (newStatus == AppointmentStatus::Cancelled) {
        checkClientTimeLimit(actor, *appointment, "отмена");
        appointment->getClient()->registerCancel();
    }
    else if (newStatus == AppointmentStatus::Arrived) {
        if (appointment->getStart().toMinutes() - now.toMinutes() > ARRIVAL_EARLY_MINUTES) {
            throw InvalidOperationException("отметка «Пришёл»",
                std::format("это можно сделать не раньше чем за {} минут до начала", ARRIVAL_EARLY_MINUTES));
        }
    }
    else if (newStatus == AppointmentStatus::NoShow) {
        if (appointment->getStart() > now) {
            throw InvalidOperationException("отметка «Неявка»", "время записи ещё не наступило");
        }
        appointment->getClient()->registerNoShow();
    }
    std::string oldStatus = statusToString(appointment->getStatus());
    appointment->setStatus(newStatus);
    log("STATUS", std::format("Appointment #{}: {} -> {} by {}", appointment->getId(), oldStatus,
        statusToString(newStatus), actor->getName()));
}

std::shared_ptr<Payment> Barbershop::pay(std::shared_ptr<Appointment> appointment, PaymentMethod method,
    std::shared_ptr<Person> actor, const DateTime& paidAt) {
    requireActor(actor);
    if (!appointment) throw NullObjectException("Barbershop::pay", "appointment");
    if (!isAdministrator(actor)) throw AccessDeniedException("принимать оплату");
    if (appointment->getStatus() != AppointmentStatus::Arrived) {
        throw InvalidOperationException("оплата", "сначала отметьте, что клиент пришёл");
    }
    if (appointment->isPaid()) throw InvalidOperationException("оплата", "запись уже оплачена");
    if (paidAt.toMinutes() > DateTime::now().toMinutes()) {
        throw InvalidDataException("время оплаты", "не может быть в будущем");
    }

    std::shared_ptr<Client> client = appointment->getClient();
    int discount = client->getDiscountPercent();
    double amount = roundMoney(appointment->getPrice() * client->getPriceFactor());
    auto payment = std::make_shared<Payment>(appointment, amount, discount, method, paidAt);
    payments.add(payment);
    appointment->markPaid();
    client->registerVisit(amount);
    log("PAY", std::format("Payment #{} for appointment #{}, {} ({})", payment->getId(), appointment->getId(),
        formatMoney(amount), paymentMethodToString(method)));
    return payment;
}

std::shared_ptr<Review> Barbershop::addReview(std::shared_ptr<Appointment> appointment, int rating,
    std::string_view comment, std::shared_ptr<Person> actor) {
    requireActor(actor);
    if (!appointment) throw NullObjectException("Barbershop::addReview", "appointment");
    if (!isOwnerOf(actor, *appointment)) throw AccessDeniedException("оставлять отзыв о чужом визите");
    if (!appointments.contains(*appointment)) {
        throw ObjectNotFoundException("Запись №", std::to_string(appointment->getId()));
    }
    if (!appointment->isPaid() || appointment->getStatus() != AppointmentStatus::Arrived) {
        throw InvalidOperationException("отзыв", "оценить можно только оплаченный визит со статусом «Пришёл»");
    }
    if (appointment->isReviewed()) {
        throw InvalidOperationException("отзыв", "на этот визит отзыв уже оставлен");
    }
    auto review = std::make_shared<Review>(appointment, rating, comment, DateTime::now());
    reviews.add(review);
    appointment->markReviewed(true);
    updateRating(appointment->getMaster());
    log("REVIEW", std::format("Review #{} {}/{} for {} by {}", review->getId(), rating, MAX_REVIEW_RATING,
        appointment->getMaster()->getName(), actor->getName()));
    return review;
}

void Barbershop::removeReview(std::shared_ptr<Review> review, std::shared_ptr<Person> actor) {
    requireActor(actor);
    if (!review) throw NullObjectException("Barbershop::removeReview", "review");
    if (!isAdministrator(actor)) throw AccessDeniedException("удалять отзывы");
    int index = reviews.indexOf(*review);
    if (index < 0) throw ObjectNotFoundException("Отзыв №", std::to_string(review->getId()));
    std::shared_ptr<Appointment> appointment = review->getAppointment();
    reviews.removeAt(index);
    appointment->markReviewed(false);
    updateRating(appointment->getMaster());
    log("DELETE", std::format("Review #{} by {}", review->getId(), actor->getName()));
}

void Barbershop::banClient(std::shared_ptr<Client> client, std::string_view reason, std::shared_ptr<Person> actor) { // NOSONAR: changes shared objects, const would be misleading
    requireStaff(actor, "блокировать клиентов");
    if (!client) throw NullObjectException("Barbershop::banClient", "client");
    if (client->isBanned()) throw InvalidOperationException("блокировка", "клиент уже заблокирован");
    client->ban(reason);
    log("BAN", "Client '" + client->getName() + "' by " + actor->getName());
}

void Barbershop::unbanClient(std::shared_ptr<Client> client, std::shared_ptr<Person> actor) { // NOSONAR: changes shared objects, const would be misleading
    requireActor(actor);
    if (!isAdministrator(actor)) throw AccessDeniedException("разблокировать клиентов (только администратор)");
    if (!client) throw NullObjectException("Barbershop::unbanClient", "client");
    if (!client->isBanned()) throw InvalidOperationException("разблокировка", "клиент не заблокирован");
    client->unban();
    log("UNBAN", "Client '" + client->getName() + "' by " + actor->getName());
}

void Barbershop::addClientNote(std::shared_ptr<Client> client, std::string_view text, std::shared_ptr<Person> actor) { // NOSONAR: changes shared objects, const would be misleading
    requireStaff(actor, "писать приватные заметки");
    if (!client) throw NullObjectException("Barbershop::addClientNote", "client");
    if (isBlank(text)) throw InvalidDataException("заметка", "не может быть пустым");
    client->addNote("[" + DateTime::now().dateString() + "] " + actor->getName() + ": " + std::string(text));
    log("NOTE", "Private note added to client '" + client->getName() + "' by " + actor->getName());
}

int Barbershop::countUpcomingWithOldTerms(const Service& changed) const {
    const DateTime now = DateTime::now();
    return static_cast<int>(std::ranges::count_if(appointments, [&](const std::shared_ptr<Appointment>& item) {
        if (!isUpcomingFor(*item, now, changed.getId())) return false;
        const std::shared_ptr<Master>& master = item->getMaster();
        if (!master->findOffer(changed.getId())) return false;
        return termsDiffer(*item, master->calculateDuration(changed), master->calculatePrice(changed));
    }));
}

int Barbershop::countUpcomingWithOldTerms(const Master& master, const Service& service, double customPrice,
    int customDuration) const {
    const int newDuration = customDuration > 0 ? customDuration : service.getLength();
    const double newPrice = customPrice > 0.0 ? customPrice : roundMoney(service.getPrice() * master.getPriceFactor());
    const DateTime now = DateTime::now();
    return static_cast<int>(std::ranges::count_if(appointments, [&](const std::shared_ptr<Appointment>& item) {
        return item->getMaster()->getId() == master.getId() && isUpcomingFor(*item, now, service.getId())
            && termsDiffer(*item, newDuration, newPrice);
    }));
}

void Barbershop::changeClientVisits(std::shared_ptr<Client> client, int visits, std::string_view reason, // NOSONAR: changes shared objects, const would be misleading
    std::shared_ptr<Person> actor) {
    requireActor(actor);
    if (!isShopOwner(actor)) throw AccessDeniedException("менять число визитов клиента (только владелец)");
    if (!client) throw NullObjectException("Barbershop::changeClientVisits", "client");
    if (visits < 0 || visits > MAX_MANUAL_VISITS) {
        throw InvalidDataException("число визитов", std::format("от 0 до {}", MAX_MANUAL_VISITS));
    }
    const int previous = client->getVisitsCount();
    if (visits == previous) {
        throw InvalidOperationException("изменение визитов", std::format("число визитов уже равно {}", visits));
    }
    const std::string cleanReason = requireVisitsReason(reason);

    client->setVisitsCount(visits);
    const std::string record = std::format("число визитов изменено {} → {}. Причина: {}", previous, visits, cleanReason);
    client->addNote("[" + DateTime::now().dateString() + "] " + actor->getName() + ": " + record);
    log("VISITS", std::format("Client '{}': {} -> {} by {}, reason: {}", client->getName(), previous, visits,
        actor->getName(), cleanReason));
}

void Barbershop::changeSchedule(std::shared_ptr<Master> master, int startMinute, int endMinute, int dayOff, // NOSONAR: changes shared objects, const would be misleading
    std::shared_ptr<Person> actor) {
    requireCanManage(actor, master, "менять рабочий график");
    Master trial(*master);
    trial.setWorkHours(startMinute, endMinute);
    trial.setDayOff(dayOff);

    DateTime now = DateTime::now();
    if (auto outside = static_cast<int>(std::ranges::count_if(appointments,
        [&](const std::shared_ptr<Appointment>& item) {
            return item->isActive() && *item->getMaster() == *master
                && item->getStart().toMinutes() + item->getDuration() > now.toMinutes()
                && !trial.worksAt(item->getStart(), item->getDuration());
        })); outside > 0) {
        throw LinkViolationException(std::format("мастера «{}»", master->getName()),
            std::format("{} текущих и будущих записей выходят за новый график, сначала перенесите или отмените их", outside));
    }
    master->setWorkHours(startMinute, endMinute);
    master->setDayOff(dayOff);
    log("SCHEDULE", std::format("Master '{}' now works {}-{}, day off {}", master->getName(),
        formatMinutes(startMinute), formatMinutes(endMinute), dayOff));
}

void Barbershop::setOffer(std::shared_ptr<Master> master, std::shared_ptr<Service> service, double customPrice, // NOSONAR: changes shared objects, const would be misleading
    int customDuration, std::shared_ptr<Person> actor) {
    requireCanManage(actor, master, "менять услуги");
    if (!service) throw NullObjectException("Barbershop::setOffer", "service");
    if (!services.contains(*service)) {
        throw LinkViolationException("услуги «" + service->getName() + "»", "её нет в каталоге");
    }
    master->setOffer(service, customPrice, customDuration);
    log("OFFER", "Master '" + master->getName() + "' offers '" + service->getName() + "'");
}

void Barbershop::removeOffer(std::shared_ptr<Master> master, std::shared_ptr<Service> service, // NOSONAR: changes shared objects, const would be misleading
    std::shared_ptr<Person> actor) {
    requireCanManage(actor, master, "менять услуги");
    if (!service) throw NullObjectException("Barbershop::removeOffer", "service");
    const DateTime now = DateTime::now();
    int upcoming = 0;
    for (const auto& appointment : appointments) {
        if (appointment->occupiesTime() && appointment->getMaster().get() == master.get()
            && appointment->getService().get() == service.get() && appointment->getStart() > now) {
            upcoming++;
        }
    }
    if (upcoming > 0) {
        throw LinkViolationException(std::format("услуги «{}» мастера «{}»", service->getName(), master->getName()),
            std::format("{} будущих записей используют эту услугу, сначала перенесите или отмените их", upcoming));
    }
    if (!master->removeOffer(service->getId())) {
        throw ObjectNotFoundException("Услуга мастера", service->getName());
    }
    log("OFFER", "Master '" + master->getName() + "' no longer offers '" + service->getName() + "'");
}

std::ostream& Barbershop::writeTo(std::ostream& os) const {
    const Barbershop& barbershop = *this;
    os << barbershop.name << " (" << barbershop.address << ") | Masters: " << barbershop.masters.getCount()
        << " | Services: " << barbershop.services.getCount() << " | Clients: " << barbershop.clients.getCount()
        << " | Appointments: " << barbershop.appointments.getCount() << " | Reviews: " << barbershop.reviews.getCount();
    return os;
}