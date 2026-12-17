#include "models/person.h"
#include "common/utils.h"
#include "exceptions/invalid_data_exception.h"

Person::Person(int idValue, std::string_view nameValue, std::string_view phoneValue)
    : id(idValue), name(nameValue), phone(phoneValue) {
}

int Person::getId() const { return id; }
std::string Person::getName() const { return name; }
std::string Person::getPhone() const { return phone; }

void Person::setName(std::string_view nameValue) {
    if (isBlank(nameValue)) throw InvalidDataException("имя", "не может быть пустым");
    if (!isStorableText(nameValue)) throw InvalidDataException("имя", "не должно содержать «|» и переводов строки");
    name = nameValue;
}

void Person::setPhone(std::string_view phoneValue) {
    if (!isValidPhone(phoneValue)) throw InvalidDataException("телефон", "ожидается формат +375XXXXXXXXX");
    phone = phoneValue;
}

double Person::getPriceFactor() const { return 1.0; }

void Person::printInfo(std::ostream& os) const {
    os << "#" << id << " | Name: " << name << " | Phone: " << phone;
}

std::ostream& Person::writeTo(std::ostream& os) const {
    const Person& entity = *this;
    entity.printInfo(os);
    return os;
}
