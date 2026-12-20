#pragma once
#include <string>
#include "controllers/barbershop.h"
#include "models/datetime.h"
#include "models/payment.h"

class ReportWriter {
private:
    std::string filename;

public:
    explicit ReportWriter(const std::string& filenameValue);

    void writeReport(const Barbershop& shop) const;
    void writeReceipt(const Payment& payment) const;

    // Отчёты для Excel: CSV по RFC 4180, разделитель «;», UTF-8 с BOM. Период включает обе даты.
    void writeCashRegisterCsv(const Barbershop& shop, const DateTime& from, const DateTime& to) const;
    void writeMasterKpiCsv(const Barbershop& shop, const DateTime& from, const DateTime& to) const;
};
