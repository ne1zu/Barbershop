#include "storage/demo_data.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <cctype>
#include <set>
#include <string>
#include <vector>
#include "exceptions/exceptions.h"

namespace {
    DateTime workingDay(const Master& master, const DateTime& from, int step) {
        DateTime day = from;
        while (master.getDayOff() == day.dayOfWeek()) day = day.addDays(step);
        return day;
    }

    void setDemoCreated(const std::shared_ptr<Appointment>& appointment) {
        using enum AppointmentStatus;
        int seed = appointment->getId();
        DateTime now = DateTime::now();
        DateTime created = appointment->getStart().addMinutes(-(1440 * (1 + seed % 4) + (seed * 53) % 600));
        if (created.toMinutes() > now.toMinutes() - 30) created = now.addMinutes(-(30 + (seed * 37) % 600));
        appointment->setCreatedAt(created);
    }

    void addPaidVisit(Barbershop& shop, const std::shared_ptr<Administrator>& administrator,
        const std::shared_ptr<Client>& client, const std::shared_ptr<Master>& master,
        const std::shared_ptr<Service>& service, int daysAgo) {
        DateTime day = workingDay(*master, DateTime::now().addDays(-daysAgo), -1);
        auto appointment =
            std::make_shared<Appointment>(client, master, service, day.withMinuteOfDay(11 * 60));
        shop += appointment;
        setDemoCreated(appointment);
        shop.changeStatus(appointment, AppointmentStatus::Arrived, administrator);
        shop.pay(appointment, PaymentMethod::Cash, administrator);
    }

    std::shared_ptr<Appointment> addFutureAppointment(Barbershop& shop, const std::shared_ptr<Client>& client,
        const std::shared_ptr<Master>& master, const std::shared_ptr<Service>& service, int daysAhead, int hour) {
        DateTime day = workingDay(*master, DateTime::now().addDays(daysAhead), 1);
        auto appointment =
            std::make_shared<Appointment>(client, master, service, day.withMinuteOfDay(hour * 60));
        shop += appointment;
        setDemoCreated(appointment);
        return appointment;
    }
    class Rng {
    private:
        unsigned state;

    public:
        explicit Rng(unsigned seed) : state(seed) {}

        int next(int limit) {
            state = state * 1103515245u + 12345u;
            return static_cast<int>((state >> 16) % static_cast<unsigned>(limit));
        }
    };

    std::shared_ptr<Appointment> tryAdd(Barbershop& shop, const std::shared_ptr<Client>& client,
        const std::shared_ptr<Master>& master, const std::shared_ptr<Service>& service, const DateTime& start) {
        try {
            auto appointment = std::make_shared<Appointment>(client, master, service, start);
            shop += appointment;
            setDemoCreated(appointment);
            return appointment;
        }
        catch (const BarbershopException&) {
            return nullptr;
        }
    }

    void finishVisit(Barbershop& shop, const std::shared_ptr<Administrator>& owner,
        const std::shared_ptr<Appointment>& appointment, Rng& rng) {
        int roll = rng.next(100);
        if (roll < 7) {
            shop.changeStatus(appointment, AppointmentStatus::NoShow, owner);
        }
        else if (roll < 13) {
            shop.changeStatus(appointment, AppointmentStatus::Cancelled, owner);
        }
        else {
            shop.changeStatus(appointment, AppointmentStatus::Arrived, owner);
            const DateTime now = DateTime::now();
            const DateTime paidAt = appointment->getEnd().toMinutes() > now.toMinutes() ? now : appointment->getEnd();
            shop.pay(appointment, rng.next(100) < 60 ? PaymentMethod::Card : PaymentMethod::Cash, owner, paidAt);
        }
    }

    std::vector<std::shared_ptr<Service>> offeredBy(const Master& master, const std::vector<std::shared_ptr<Service>>& all) {
        std::vector<std::shared_ptr<Service>> result;
        for (const auto& service : all) {
            if (master.canPerform(*service)) result.push_back(service);
        }
        return result;
    }

    std::shared_ptr<Client> pickClient(const std::vector<std::shared_ptr<Client>>& clients, Rng& rng) {
        for (int attempt = 0; attempt < 20; ++attempt) {
            std::shared_ptr<Client> client = clients[rng.next(static_cast<int>(clients.size()))];
            if (!client->isBanned()) return client;
        }
        return clients[0];
    }

    void settleAppointment(Barbershop& shop, const std::shared_ptr<Administrator>& owner,
        const std::shared_ptr<Appointment>& appointment, const DateTime& now, int dayOffset, Rng& rng) {
        const DateTime start = appointment->getStart();
        if (start.toMinutes() + appointment->getDuration() <= now.toMinutes()) {
            finishVisit(shop, owner, appointment, rng);
        }
        else if (start.toMinutes() > now.toMinutes() && dayOffset >= 0) {
            if (rng.next(100) < 55) shop.changeStatus(appointment, AppointmentStatus::Confirmed, owner);
        }
        else {
            shop.changeStatus(appointment, AppointmentStatus::Confirmed, owner);
        }
    }

    void fillDay(Barbershop& shop, const std::shared_ptr<Administrator>& owner, const std::shared_ptr<Master>& master,
        const std::vector<std::shared_ptr<Service>>& services, const std::vector<std::shared_ptr<Client>>& clients,
        int dayOffset, Rng& rng) {
        DateTime day = DateTime::now().addDays(dayOffset);
        if (master->getDayOff() == day.dayOfWeek()) return;
        std::vector<std::shared_ptr<Service>> offers = offeredBy(*master, services);
        if (offers.empty()) return;
        DateTime now = DateTime::now();
        int minute = master->getWorkStart() + 15 * rng.next(4);
        int target = 4 + rng.next(4);
        for (int i = 0; i < target; ++i) {
            std::shared_ptr<Service> service = offers[rng.next(static_cast<int>(offers.size()))];
            int length = service->getLength();
            if (minute + length > master->getWorkEnd()) break;
            DateTime start = day.withMinuteOfDay(minute);
            if (auto appointment = tryAdd(shop, pickClient(clients, rng), master, service, start);
            appointment) {
                length = appointment->getDuration();
                settleAppointment(shop, owner, appointment, now, dayOffset, rng);
            }
            minute += length + 15 * rng.next(3);
        }
    }

    void addWorkload(Barbershop& shop, const std::shared_ptr<Administrator>& owner,
        const std::vector<std::shared_ptr<Service>>& services, const std::vector<std::shared_ptr<Client>>& clients) {
        Rng rng(20261119u);
        for (int dayOffset = -30; dayOffset <= 7; ++dayOffset) {
            for (const auto& master : shop.getMasters()) {
                fillDay(shop, owner, master, services, clients, dayOffset, rng);
            }
        }
    }

    using LoginSet = std::set<std::string, std::less<>>;

    const char* letterFor(unsigned char first, unsigned char second) {
        static const std::array<const char*, 32> letters = { "a", "b", "v", "g", "d", "e", "zh", "z", "i", "y", "k",
            "l", "m", "n", "o", "p", "r", "s", "t", "u", "f", "kh", "ts", "ch", "sh", "shch", "", "y", "", "e", "yu",
            "ya" };
        if ((first == 0xD0 && second == 0x81) || (first == 0xD1 && second == 0x91)) return "e";
        int index = -1;
        if (first == 0xD0 && second >= 0x90 && second <= 0xAF) index = second - 0x90;
        else if (first == 0xD0 && second >= 0xB0 && second <= 0xBF) index = second - 0xB0;
        else if (first == 0xD1 && second >= 0x80 && second <= 0x8F) index = 16 + second - 0x80;
        return index < 0 ? "" : letters[static_cast<std::size_t>(index)];
    }

    std::string transliterate(std::string_view text) {
        std::string result;
        std::size_t position = 0;
        while (position < text.size()) {
            const auto first = static_cast<unsigned char>(text[position]);
            if (first < 0x80) {
                result += static_cast<char>(std::tolower(first));
                position += 1;
            }
            else if (position + 1 < text.size()) {
                result += letterFor(first, static_cast<unsigned char>(text[position + 1]));
                position += 2;
            }
            else {
                position += 1;
            }
        }
        return result;
    }

    std::string uniqueClientLogin(std::string_view fullName, LoginSet& usedLogins) {
        const std::size_t space = fullName.find(' ');
        const std::string name = transliterate(fullName.substr(0, space));
        std::string login = name;
        if (usedLogins.contains(login) && space != std::string_view::npos) {
            login = name + "_" + transliterate(fullName.substr(space + 1));
        }
        usedLogins.insert(login);
        return login;
    }

    void giveCredentials(Client& client, const std::string& login) {
        client.setLogin(login);
        client.setPassword(login + "111");
    }

    template <std::size_t Count>
    const char* pickPhrase(const std::array<const char*, Count>& phrases, Rng& rng) {
        return phrases[static_cast<std::size_t>(rng.next(static_cast<int>(Count)))];
    }

    int demoRatingFor(double target, Rng& rng) {
        const double poorShare = 0.01;
        const double averageShare = std::max(0.0, 4.9 - target) * 0.12;
        const double fiveShare = std::min(1.0 - averageShare - poorShare,
            std::max(0.0, target - 4.0 + averageShare + 2.0 * poorShare));
        const int roll = rng.next(1000);
        if (roll < static_cast<int>(poorShare * 1000)) return 2;
        if (roll < static_cast<int>((poorShare + averageShare) * 1000)) return 3;
        return roll < static_cast<int>((poorShare + averageShare + fiveShare) * 1000) ? 5 : 4;
    }

    std::string demoCommentFor(int rating, Rng& rng) {
        static const std::array<const char*, 12> excellent = { "Отличная стрижка, ровно то, что просил. Приду ещё.",
            "Мастер всё объяснил и подобрал форму под мой тип лица. Очень доволен.",
            "Быстро, аккуратно и без лишних разговоров. Спасибо!",
            "Лучший барбер, у которого я стригался. Записался на следующий раз.",
            "Борода выглядит идеально, спасибо за советы по уходу.",
            "Уютная атмосфера, кофе и вежливый мастер. Рекомендую.",
            "Стрижка держит форму уже три недели, приятно удивлён.",
            "Привёл сына, мастер нашёл подход к ребёнку. Остались довольны.",
            "Всё чётко: пришёл вовремя, ушёл довольным.",
            "Классно сделали укладку, весь день слушал комплименты.",
            "Очень внимательный к деталям, фейд получился идеальный.",
            "Горячее полотенце — просто сказка. Обязательно вернусь." };
        static const std::array<const char*, 8> good = { "Хорошая стрижка, немного пришлось подождать начала.",
            "В целом всё понравилось, но хотелось бы чуть короче по бокам.",
            "Работой доволен, цена чуть выше, чем в соседних местах.",
            "Аккуратно и профессионально, на пятёрку не хватило мелочей.",
            "Приятный мастер, результат хороший. Приду снова.",
            "Стрижка отличная, только укладку объяснили слишком быстро.",
            "Всё хорошо, но в зале было немного шумно.",
            "Нормально и качественно, вопросов нет." };
        static const std::array<const char*, 6> average = { "Стрижка нормальная, но ожидал большего за эту цену.",
            "Мастер опоздал на десять минут, результат средний.",
            "В целом нормально, но дома пришлось поправлять.",
            "Не совсем то, о чём договаривались, но терпимо.",
            "Обычная стрижка, ничего особенного.",
            "Долго делали, результат на троечку." };
        static const std::array<const char*, 3> poor = { "Попросил короче, получилось почти как раньше. Расстроен.",
            "Пришлось долго ждать, а стрижка получилась неровной.",
            "Не услышали пожелания, результат не понравился." };
        if (rng.next(100) < 18) return "";
        if (rating >= 5) return pickPhrase(excellent, rng);
        if (rating == 4) return pickPhrase(good, rng);
        if (rating == 3) return pickPhrase(average, rng);
        return pickPhrase(poor, rng);
    }

    std::set<int> latestVisitsOf(const Barbershop& shop, const std::shared_ptr<Client>& client, std::size_t count) {
        std::vector<std::shared_ptr<Appointment>> visits;
        for (const auto& appointment : shop.getAppointments()) {
            if (appointment->isPaid() && *appointment->getClient() == *client) visits.push_back(appointment);
        }
        std::ranges::sort(visits, [](const std::shared_ptr<Appointment>& first,
            const std::shared_ptr<Appointment>& second) { return first->getStart() > second->getStart(); });
        std::set<int> result;
        for (std::size_t i = 0; i < visits.size() && i < count; ++i) result.insert(visits[i]->getId());
        return result;
    }

    void addDemoReviews(Barbershop& shop, const std::vector<std::shared_ptr<Client>>& testClients) {
        const int untouchedVisits = 3;
        std::set<int> withoutReview;
        for (const auto& client : testClients) {
            std::set<int> latest = latestVisitsOf(shop, client, untouchedVisits);
            withoutReview.insert(latest.begin(), latest.end());
        }
        Rng rng(20261209u);
        const DateTime now = DateTime::now();
        std::vector<std::pair<int, double>> targets;
        for (const auto& master : shop.getMasters()) targets.emplace_back(master->getId(), master->getRating());
        for (const auto& appointment : shop.getAppointments()) {
            if (!appointment->isPaid() || withoutReview.contains(appointment->getId())) continue;
            if (rng.next(100) >= 70) continue;
            double target = 4.5;
            for (const auto& [masterId, masterTarget] : targets) {
                if (masterId == appointment->getMaster()->getId()) target = masterTarget;
            }
            const int rating = demoRatingFor(target, rng);
            DateTime createdAt = appointment->getEnd().addMinutes(30 + rng.next(36 * 60));
            if (createdAt.toMinutes() > now.toMinutes()) createdAt = now.addMinutes(-rng.next(120));
            shop.restoreReview(std::make_shared<Review>(appointment, rating, demoCommentFor(rating, rng), createdAt));
        }
        shop.recalculateRatings();
    }
}

void fillDemoData(Barbershop& shop) {
    auto owner =
        std::make_shared<Administrator>("Ольга Иванова", "+375291230000", "admin", "admin123", "Владелец");
    shop += owner;

    auto haircut = std::make_shared<Service>("Стрижка", 25.0, 45);
    auto beard = std::make_shared<Service>("Стрижка бороды", 15.0, 30);
    auto combo = std::make_shared<Service>("Стрижка и борода", 35.0, 75);
    auto kids = std::make_shared<Service>("Детская стрижка", 18.0, 30);
    auto shave = std::make_shared<Service>("Бритьё горячим полотенцем", 28.0, 45);
    auto coloring = std::make_shared<Service>("Окрашивание волос", 45.0, 90);
    shop += haircut;
    shop += beard;
    shop += combo;
    shop += kids;
    shop += shave;
    shop += coloring;
    auto headShave = std::make_shared<Service>("Бритьё головы", 22.0, 30);
    auto styling = std::make_shared<Service>("Укладка", 20.0, 30);
    auto faceCare = std::make_shared<Service>("Уход за бородой и лицом", 30.0, 45);
    shop += headShave;
    shop += styling;
    shop += faceCare;
    std::vector<std::shared_ptr<Service>> allServices = { haircut, beard, combo, kids, shave, coloring, headShave,
        styling, faceCare };

    auto alex = std::make_shared<Master>("Алексей Петров", "+375291230001", "alex", "alex123", 10, 4.9);
    auto ivan = std::make_shared<Master>("Иван Сидоров", "+375291230002", "ivan", "ivan123", 5, 4.6);
    auto max = std::make_shared<Master>("Максим Орлов", "+375291230003", "max", "max12345", 1, 4.2);
    ivan->setWorkHours(9 * 60, 18 * 60);
    ivan->setDayOff(0);
    max->setWorkHours(10 * 60, 19 * 60);
    max->setDayOff(2);

    alex->setOffer(haircut, 0, 0);
    alex->setOffer(beard, 0, 0);
    alex->setOffer(combo, 45.0, 60);
    alex->setOffer(shave, 0, 0);
    alex->setOffer(coloring, 0, 0);
    ivan->setOffer(haircut, 0, 0);
    ivan->setOffer(beard, 0, 0);
    ivan->setOffer(combo, 0, 0);
    ivan->setOffer(kids, 0, 0);
    max->setOffer(haircut, 0, 0);
    max->setOffer(beard, 0, 0);
    max->setOffer(kids, 0, 0);
    shop += alex;
    shop += ivan;
    shop += max;

    struct MasterSpec { const char* name; const char* phone; const char* login; const char* password; int exp; double rating; int start; int end; int off; };
    const std::array<MasterSpec, 5> specs = {{
        { "Артём Волков", "+375291230004", "artem", "artem123", 8, 4.8, 9 * 60, 18 * 60, 6 },
        { "Денис Кравец", "+375291230005", "denis", "denis123", 6, 4.7, 10 * 60, 20 * 60, 0 },
        { "Никита Белов", "+375291230006", "nikita", "nikita123", 3, 4.4, 11 * 60, 20 * 60, 1 },
        { "Роман Миронов", "+375291230007", "roman", "roman123", 12, 4.9, 9 * 60, 19 * 60, 2 },
        { "Кирилл Зайцев", "+375291230008", "kirill", "kirill123", 2, 4.3, 10 * 60, 19 * 60, 3 }
    }};
    for (int i = 0; i < 5; ++i) {
        auto extra = std::make_shared<Master>(specs[i].name, specs[i].phone, specs[i].login,
            specs[i].password, specs[i].exp, specs[i].rating);
        extra->setWorkHours(specs[i].start, specs[i].end);
        extra->setDayOff(specs[i].off);
        extra->setOffer(haircut, 0, 0);
        extra->setOffer(beard, 0, 0);
        extra->setOffer(combo, 0, 0);
        extra->setOffer(i % 2 == 0 ? headShave : styling, 0, 0);
        if (i != 2 && i != 4) extra->setOffer(faceCare, 0, 0);
        if (i == 0 || i == 3) extra->setOffer(shave, 0, 0);
        if (i == 3) extra->setOffer(coloring, 0, 0);
        if (i >= 1) extra->setOffer(kids, 0, 0);
        shop += extra;
    }
    alex->setOffer(headShave, 0, 0);
    alex->setOffer(faceCare, 0, 0);
    ivan->setOffer(styling, 0, 0);
    max->setOffer(headShave, 0, 0);

    auto dmitry = std::make_shared<Client>("Дмитрий Кузнецов", "+375291110001");
    auto sergey = std::make_shared<Client>("Сергей Волков", "+375291110002");
    auto oleg = std::make_shared<Client>("Олег Смирнов", "+375291110003");
    auto pavel = std::make_shared<Client>("Павел Лебедев", "+375291110004");
    LoginSet usedLogins = { "admin", "alex", "ivan", "max", "artem", "denis", "nikita", "roman", "kirill" };
    for (const auto& [client, login] : std::vector<std::pair<std::shared_ptr<Client>, std::string>>{
        { dmitry, "dmitry" }, { sergey, "sergey" }, { oleg, "oleg" }, { pavel, "pavel" } }) {
        giveCredentials(*client, login);
        usedLogins.insert(login);
    }
    shop += dmitry;
    shop += sergey;
    shop += oleg;
    shop += pavel;

    std::vector<std::shared_ptr<Client>> allClients = { dmitry, sergey, oleg, pavel };
    const std::array names = { "Андрей Ковалёв", "Михаил Попов", "Владимир Соколов", "Алексей Морозов", "Егор Новиков",
        "Илья Фёдоров", "Константин Егоров", "Максим Павлов", "Антон Семёнов", "Виталий Голубев", "Юрий Виноградов",
        "Станислав Богданов", "Глеб Воробьёв", "Тимур Сафин", "Артур Киселёв", "Вадим Ильин", "Данила Жуков",
        "Руслан Тарасов", "Евгений Беляев", "Николай Комаров", "Игорь Орлов", "Леонид Кудрявцев", "Филипп Гусев",
        "Богдан Титов", "Захар Сорокин", "Александр Мельник", "Виктор Лисицын", "Денис Яковлев", "Пётр Анисимов",
        "Александр Рыбаков", "Кирилл Мазур", "Роман Савченко", "Матвей Кравчук", "Семён Шевченко",
        "Артём Бойко", "Тихон Харитонов", "Марк Антонов", "Гордей Никитин", "Лев Чернышёв", "Эдуард Панов" };
    for (int i = 0; i < 40; ++i) {
        std::string phone = "+37529111";
        std::string number = std::to_string(5 + i);
        phone += std::string(4 - number.size(), '0') + number;
        auto extraClient = std::make_shared<Client>(names[i], phone);
        giveCredentials(*extraClient, uniqueClientLogin(names[i], usedLogins));
        shop += extraClient;
        allClients.push_back(extraClient);
    }

    addPaidVisit(shop, owner, dmitry, alex, haircut, 35);
    addPaidVisit(shop, owner, dmitry, ivan, haircut, 28);
    addPaidVisit(shop, owner, dmitry, alex, combo, 21);
    addPaidVisit(shop, owner, dmitry, max, beard, 14);
    addPaidVisit(shop, owner, dmitry, ivan, haircut, 7);

    addFutureAppointment(shop, dmitry, ivan, haircut, 1, 12);
    addFutureAppointment(shop, pavel, alex, haircut, 1, 14);
    addFutureAppointment(shop, sergey, max, kids, 3, 16);

    std::shared_ptr<Appointment> earlier = addFutureAppointment(shop, sergey, max, haircut, -1, 12);
    shop.changeStatus(earlier, AppointmentStatus::Confirmed, owner);

    oleg->registerNoShow();
    oleg->registerNoShow();
    oleg->registerNoShow();
    shop.addClientNote(dmitry, "Предпочитает короткую стрижку, приходит по субботам", owner);
    shop.addClientNote(dmitry, "Любит кофе без сахара, не любит разговоры во время стрижки", owner);
    shop.addClientNote(sergey, "Аллергия на некоторые средства для укладки, уточнять перед процедурой", owner);
    shop.addClientNote(allClients[6], "Постоянно просит стрижку машинкой под насадку 3", owner);
    shop.addClientNote(allClients[11], "Приводит сына на детскую стрижку", owner);
    shop.addClientNote(allClients[17], "Часто опаздывает, лучше записывать с запасом", owner);
    shop.addClientNote(oleg, "Три раза не пришёл без звонка", owner);
    shop.banClient(oleg, "Повторные неявки", owner);

    addWorkload(shop, owner, allServices, allClients);
    addDemoReviews(shop, { dmitry, pavel });
}
