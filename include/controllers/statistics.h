#pragma once
#include <map>
#include <string>
#include "controllers/barbershop.h"

struct ShopStatistics { // NOSONAR: many widgets or statistic fields by design
    double revenue;
    int paymentsCount;
    double averageCheck;
    double smallestPayment;
    double largestPayment;
    int pending;
    int confirmed;
    int arrived;
    int noShow;
    int cancelled;
    int clients;
    int newClients;
    int bannedClients;
    int servedClients;
    int reviewsCount;
    double averageRating;
    std::map<std::string, int, std::less<>> clientsByLevel;
    std::map<std::string, int, std::less<>> visitsByService;
    std::map<std::string, double, std::less<>> revenueByMaster;
    std::string topService;
    int topServiceVisits;
    std::string topMaster;
    double topMasterRevenue;
};

struct MasterStatistics {
    double revenue;
    int paymentsCount;
    double averageCheck;
    int arrived;
    int noShow;
    int cancelled;
    int upcoming;
    int uniqueClients;
    int reviewsCount;
    double averageRating;
};

ShopStatistics calculateStatistics(const Barbershop& shop);
MasterStatistics calculateMasterStatistics(const Barbershop& shop, const Master& master);
