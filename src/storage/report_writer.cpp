#include "storage/report_writer.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string_view>
#include <system_error>
#include <vector>
#include "controllers/predicates.h"
#include "controllers/statistics.h"
#include "common/utils.h"
#include "exceptions/exceptions.h"

namespace {
    std::string levelTitle(const std::string& level) {
        if (level == "New") return "Новый";
        if (level == "Regular") return "Постоянный";
        if (level == "Bronze") return "Бронза";
        if (level == "Silver") return "Серебро";
        if (level == "Gold") return "Золото";
        if (level == "Banned") return "Заблокирован";
        if (level == "Top") return "Топ-мастер";
        if (level == "Standard") return "Мастер";
        if (level == "Junior") return "Младший мастер";
        return level;
    }

    void writeSummary(std::ostream& os, const Barbershop& shop) {
        os << "=== ОБЩИЕ СВЕДЕНИЯ ===\n";
        os << shop.getName() << " (" << shop.getAddress() << ")\n";
        os << "Мастеров: " << shop.getMasters().getCount() << "\n";
        os << "Администраторов: " << shop.getAdministrators().getCount() << "\n";
        os << "Услуг: " << shop.getServices().getCount() << "\n";
        os << "Клиентов: " << shop.getClients().getCount() << "\n";
        os << "Записей: " << shop.getAppointments().getCount() << "\n\n";
    }

    void writeFinance(std::ostream& os, const ShopStatistics& stats) {
        os << "=== ФИНАНСЫ ===\n";
        os << "Выручка: " << formatMoney(stats.revenue) << " | Платежей: " << stats.paymentsCount
            << " | Средний чек: " << formatMoney(stats.averageCheck) << "\n";
        if (stats.paymentsCount > 0) {
            os << "Наименьший платёж: " << formatMoney(stats.smallestPayment)
                << " | Наибольший платёж: " << formatMoney(stats.largestPayment) << "\n";
            os << "Лучший мастер по выручке: " << stats.topMaster << " (" << formatMoney(stats.topMasterRevenue) << ")\n";
        }
        if (!stats.topService.empty()) {
            os << "Самая популярная услуга: " << stats.topService << " (" << stats.topServiceVisits << " визитов)\n";
        }
        os << "\n";
    }

    void writeStatuses(std::ostream& os, const ShopStatistics& stats) {
        os << "=== ЗАПИСИ ПО СТАТУСАМ ===\n";
        os << "Ожидают: " << stats.pending << " | Подтверждены: " << stats.confirmed << " | Пришли: " << stats.arrived
            << " | Неявки: " << stats.noShow << " | Отменены: " << stats.cancelled << "\n\n";
    }

    void writeClients(std::ostream& os, const ShopStatistics& stats) {
        os << "=== КЛИЕНТЫ ПО УРОВНЯМ ===\n";
        for (const auto& [level, count] : stats.clientsByLevel) os << levelTitle(level) << ": " << count << "\n";
        os << "Обслужено клиентов: " << stats.servedClients << " | Новых: " << stats.newClients
            << " | Заблокировано: " << stats.bannedClients << "\n\n";
    }

    std::string oneDecimal(double value) {
        return std::format("{:.1f}", value);
    }

    void writeReviews(std::ostream& os, const ShopStatistics& stats) {
        os << "=== ОТЗЫВЫ КЛИЕНТОВ ===\n";
        os << "Всего отзывов: " << stats.reviewsCount;
        if (stats.reviewsCount > 0) os << " | Средняя оценка: " << oneDecimal(stats.averageRating);
        os << "\n\n";
    }

    std::string formatRating(double rating, int reviewsCount) {
        if (reviewsCount == 0) return "нет отзывов";
        return std::format("{}, отзывов {}", oneDecimal(rating), reviewsCount);
    }

    void writeMasters(std::ostream& os, const Barbershop& shop) {
        os << "=== МАСТЕРА ===\n";
        for (const auto& master : shop.getMasters()) {
            MasterStatistics stats = calculateMasterStatistics(shop, *master);
            os << master->getName() << " [" << levelTitle(master->classify()) << ", рейтинг " << formatRating(master->getRating(), stats.reviewsCount) << "] выручка "
                << formatMoney(stats.revenue) << ", визитов " << stats.arrived << ", уникальных клиентов "
                << stats.uniqueClients << ", предстоит " << stats.upcoming << "\n";
        }
        os << "\n";
    }

    void writeAppointmentList(std::ostream& os, const std::string& title, Collection<Appointment> list) {
        os << "=== " << title << " ===\n";
        list.sort();
        list.print(os);
        os << "\n";
    }

    using CsvRow = std::vector<std::string>;

    constexpr char CSV_SEPARATOR = ';';
    // Метка порядка байтов UTF-8, чтобы русскоязычный Excel не путал кодировку.
    constexpr std::array<std::byte, 3> CSV_BOM{ std::byte{ 0xEF }, std::byte{ 0xBB }, std::byte{ 0xBF } };
    constexpr std::string_view CSV_LINE_END = "\r\n";

    // Поле берётся в кавычки, если содержит «;», кавычку, перевод строки или табуляцию
    // либо начинается или заканчивается пробелом.
    bool needsQuoting(std::string_view field) {
        return field.find_first_of(";\"\r\n\t") != std::string_view::npos
            || (!field.empty() && (field.front() == ' ' || field.back() == ' '));
    }

    // Кавычки внутри поля удваиваются.
    std::string csvEscape(const std::string& field) {
        if (!needsQuoting(field)) return field;
        std::string result = "\"";
        for (const char symbol : field) {
            if (symbol == '"') result += '"';
            result += symbol;
        }
        result += '"';
        return result;
    }

    bool startsLikeFormula(char first) {
        switch (first) {
        case '=':
        case '+':
        case '-':
        case '@':
        case '\t':
        case '\r':
            return true;
        default:
            return false;
        }
    }

    // Текст не должен выполняться в Excel как формула, а телефон «+375…» не должен стать числом.
    std::string csvText(const std::string& text) {
        if (!text.empty() && startsLikeFormula(text.front())) return "\t" + text;
        return text;
    }

    // Русскоязычный Excel ожидает десятичную запятую.
    std::string csvNumber(double value, int digits = 2) {
        std::string result = std::format("{:.{}f}", value, digits);
        std::ranges::replace(result, '.', ',');
        return result;
    }

    std::filesystem::path utf8Path(std::string_view name) {
        return std::filesystem::path(std::u8string(name.begin(), name.end()));
    }

    // Сначала пишем во временный файл, чтобы сбой не испортил уже существующий отчёт.
    void writeCsvFile(const std::string& name, const std::vector<CsvRow>& rows) {
        const std::filesystem::path target = utf8Path(name);
        std::filesystem::path temporary = target;
        temporary += ".tmp";

        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file) throw FileOpenException(name, "запись");
        for (const std::byte value : CSV_BOM) file.put(std::to_integer<char>(value));
        for (const CsvRow& row : rows) {
            for (std::size_t i = 0; i < row.size(); ++i) {
                if (i != 0) file << CSV_SEPARATOR;
                file << csvEscape(row[i]);
            }
            file << CSV_LINE_END;
        }
        file.close();

        std::error_code error;
        if (file) std::filesystem::rename(temporary, target, error);
        if (!file || error) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw FileIOException(name, "запись; возможно, файл открыт в Excel");
        }
    }

    std::vector<std::shared_ptr<Payment>> paymentsInPeriod(const Barbershop& shop, const DateTime& from,
        const DateTime& to) {
        if (from.dayNumber() > to.dayNumber()) {
            throw InvalidDataException("период", "дата начала позже даты окончания");
        }
        std::vector<std::shared_ptr<Payment>> result;
        for (const auto& payment : shop.getPayments()) {
            const long long day = payment->getPaidAt().dayNumber();
            if (day >= from.dayNumber() && day <= to.dayNumber()) result.push_back(payment);
        }
        std::ranges::stable_sort(result, [](const auto& first, const auto& second) {
            return first->getPaidAt() < second->getPaidAt();
        });
        return result;
    }

    struct CashTotals {
        double full = 0.0;
        double discount = 0.0;
        double cash = 0.0;
        double card = 0.0;
    };

    CsvRow cashRegisterRow(const Payment& payment, CashTotals& totals) {
        const std::shared_ptr<Appointment> appointment = payment.getAppointment();
        const double amount = payment.getAmount();
        const double full = appointment->getPrice();
        const double discount = roundMoney(full - amount);
        const bool byCash = payment.getMethod() == PaymentMethod::Cash;

        totals.full += full;
        totals.discount += discount;
        if (byCash) totals.cash += amount;
        else totals.card += amount;

        return { std::to_string(payment.getId()), payment.getPaidAt().dateString(), payment.getPaidAt().timeString(),
            std::to_string(appointment->getId()), csvText(appointment->getClient()->getName()),
            csvText(appointment->getClient()->getPhone()), csvText(appointment->getMaster()->getName()),
            csvText(appointment->getService()->getName()), csvNumber(full),
            std::to_string(payment.getDiscountPercent()), csvNumber(discount), csvNumber(byCash ? amount : 0.0),
            csvNumber(byCash ? 0.0 : amount), csvNumber(amount) };
    }

    struct MasterTotals {
        double revenue = 0.0;
        int visits = 0;
    };

    MasterTotals masterTotals(const std::vector<std::shared_ptr<Payment>>& payments, const Master& master) {
        MasterTotals totals;
        for (const auto& payment : payments) {
            if (!(*payment->getAppointment()->getMaster() == master)) continue;
            totals.revenue += payment->getAmount();
            ++totals.visits;
        }
        return totals;
    }

    double averageCheck(const MasterTotals& totals) {
        return totals.visits > 0 ? totals.revenue / totals.visits : 0.0;
    }
}

ReportWriter::ReportWriter(const std::string& filenameValue) : filename(filenameValue) {}

void ReportWriter::writeReport(const Barbershop& shop) const {
    std::ofstream file(filename);
    if (!file) throw FileOpenException(filename, "запись");

    ShopStatistics stats = calculateStatistics(shop);
    file << "ОТЧЁТ БАРБЕРШОПА\n";
    file << "Сформирован: " << DateTime::now() << "\n\n";
    writeSummary(file, shop);
    writeFinance(file, stats);
    writeStatuses(file, stats);
    writeClients(file, stats);
    writeReviews(file, stats);
    writeMasters(file, shop);
    writeAppointmentList(file, "ПРЕДСТОЯЩИЕ ЗАПИСИ", findAll(shop.getAppointments(), isActiveAppointment));
    writeAppointmentList(file, "ВИЗИТЫ, ОЖИДАЮЩИЕ ОПЛАТЫ", findAll(shop.getAppointments(), isUnpaidArrived));

    file.close();
    if (!file) throw FileIOException(filename, "запись");
}

void ReportWriter::writeReceipt(const Payment& payment) const {
    std::ofstream file(filename);
    if (!file) throw FileOpenException(filename, "запись");
    file << payment;
    file.close();
    if (!file) throw FileIOException(filename, "запись");
}


void ReportWriter::writeCashRegisterCsv(const Barbershop& shop, const DateTime& from, const DateTime& to) const {
    std::vector<CsvRow> rows{ { "№ платежа", "Дата", "Время", "№ записи", "Клиент", "Телефон", "Мастер", "Услуга",
        "Цена без скидки", "Скидка, %", "Сумма скидки", "Наличные", "Карта", "Итого" } };

    CashTotals totals;
    for (const auto& payment : paymentsInPeriod(shop, from, to)) rows.push_back(cashRegisterRow(*payment, totals));
    rows.push_back({ "ИТОГО", "", "", "", "", "", "", "", csvNumber(totals.full), "", csvNumber(totals.discount),
        csvNumber(totals.cash), csvNumber(totals.card), csvNumber(totals.cash + totals.card) });
    writeCsvFile(filename, rows);
}

void ReportWriter::writeMasterKpiCsv(const Barbershop& shop, const DateTime& from, const DateTime& to) const {
    const auto payments = paymentsInPeriod(shop, from, to);
    std::vector<CsvRow> rows{ { "Мастер", "Выручка", "Средний чек", "Рейтинг (за всё время)", "Оплаченных визитов" } };

    MasterTotals overall;
    for (const auto& master : shop.getMasters()) {
        const MasterTotals totals = masterTotals(payments, *master);
        overall.revenue += totals.revenue;
        overall.visits += totals.visits;
        rows.push_back({ csvText(master->getName()), csvNumber(totals.revenue), csvNumber(averageCheck(totals)),
            master->getRating() > 0.0 ? csvNumber(master->getRating(), 1) : "", std::to_string(totals.visits) });
    }
    rows.push_back({ "ИТОГО", csvNumber(overall.revenue), csvNumber(averageCheck(overall)), "",
        std::to_string(overall.visits) });
    writeCsvFile(filename, rows);
}
