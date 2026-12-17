#pragma once
#include <memory>
#include <vector>
#include "controllers/barbershop.h"

struct SlotRequest {
    std::shared_ptr<Client> client;
    std::shared_ptr<Service> service;
    std::shared_ptr<Master> master;
    DateTime firstDay;
    int days;
    int preferredMinute;
};

struct SlotOption {
    std::shared_ptr<Master> master;
    DateTime start;
    double price = 0.0;
    int score = 0;

    SlotOption() = default;
    SlotOption(std::shared_ptr<Master> masterValue, const DateTime& startValue, double priceValue, int scoreValue)
        : master(masterValue), start(startValue), price(priceValue), score(scoreValue) {}
};

std::vector<DateTime> findFreeStartTimes(const Barbershop& shop, const Master& master, const Client* client,
    const DateTime& day, int duration);
std::vector<SlotOption> suggestSlots(const Barbershop& shop, const SlotRequest& request);
