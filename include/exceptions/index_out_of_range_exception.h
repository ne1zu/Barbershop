#pragma once
#include <format>
#include <string>
#include "exceptions/barbershop_exception.h"

class IndexOutOfRangeException : public BarbershopException {
private:
    int index;
    int size;

    static std::string makeMessage(int indexValue, int sizeValue) {
        std::string text = std::format("Индекс {} вне допустимого диапазона", indexValue);
        if (sizeValue <= 0) return text + ", коллекция пуста.";
        if (sizeValue == 1) return text + ", допустим только индекс 0.";
        return std::format("{}, допустимые индексы: 0..{}.", text, sizeValue - 1);
    }

public:
    IndexOutOfRangeException(int indexValue, int sizeValue)
        : BarbershopException(makeMessage(indexValue, sizeValue)), index(indexValue), size(sizeValue) {}

    int getIndex() const { return index; }
    int getSize() const { return size; }
};
