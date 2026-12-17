#include "storage/logger.h"
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <fstream>
#include <iostream>

namespace {
    std::string currentTimestamp() {
        std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm local = {};
#ifdef _WIN32
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        std::ostringstream out;
        out << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
        return out.str();
    }

    std::string makeSingleLine(std::string text) {
        for (char& symbol : text) {
            if (symbol == '\n' || symbol == '\r') symbol = ' ';
        }
        return text;
    }
}

Logger::Logger(const std::string& filenameValue)
    : filename(filenameValue) {}

std::string Logger::makeLine(const std::string& event, const std::string& details) {
    std::string line = currentTimestamp() + " | " + event;
    if (!details.empty()) line += " | " + makeSingleLine(details);
    return line;
}

void Logger::log(const std::string& event, const std::string& details) const {
    std::ofstream file(filename, std::ios::app);
    if (file) {
        file << makeLine(event, details) << '\n';
        file.close();
    }

    if (!file && !failureReported) {
        failureReported = true;
        std::cerr << "[WARNING] Cannot write to the journal '" << filename << "'.\n";
    }
}
