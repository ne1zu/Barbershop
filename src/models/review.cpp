#include "models/review.h"
#include <compare>
#include <format>
#include "common/config.h"
#include "common/utils.h"
#include "exceptions/null_object_exception.h"
#include "exceptions/invalid_data_exception.h"

int Review::counter = 1;

namespace {
    int countCharacters(std::string_view text) {
        int total = 0;
        for (char symbol : text) {
            const auto byte = static_cast<unsigned char>(symbol);
            if (byte < 0x80 || byte > 0xBF) total++;
        }
        return total;
    }
}

Review::Review(std::shared_ptr<Appointment> appointmentValue, int ratingValue, std::string_view commentValue,
    const DateTime& createdValue)
    : Review(counter, appointmentValue, ratingValue, commentValue, createdValue) {
}

Review::Review(int idValue, std::shared_ptr<Appointment> appointmentValue, int ratingValue,
    std::string_view commentValue, const DateTime& createdValue)
    : id(idValue), appointment(appointmentValue), rating(ratingValue), comment(commentValue),
    createdAt(createdValue) {
    if (!appointment) throw NullObjectException("Review", "appointment");
    if (idValue <= 0) throw InvalidDataException("номер отзыва", "должно быть положительным");
    if (rating < MIN_REVIEW_RATING || rating > MAX_REVIEW_RATING) {
        throw InvalidDataException("оценка", std::format("от {} до {}", MIN_REVIEW_RATING, MAX_REVIEW_RATING));
    }
    if (!isStorableText(comment)) {
        throw InvalidDataException("комментарий", "не должен содержать «|» и переводов строки");
    }
    if (countCharacters(comment) > MAX_REVIEW_CHARS) {
        throw InvalidDataException("комментарий", std::format("слишком длинный (не более {} символов)",
            MAX_REVIEW_CHARS));
    }
    if (counter <= idValue) counter = idValue + 1;
}

int Review::getId() const { return id; }
std::shared_ptr<Appointment> Review::getAppointment() const { return appointment; }
std::shared_ptr<Client> Review::getClient() const { return appointment->getClient(); }
std::shared_ptr<Master> Review::getMaster() const { return appointment->getMaster(); }
int Review::getRating() const { return rating; }
std::string Review::getComment() const { return comment; }
DateTime Review::getCreatedAt() const { return createdAt; }

bool Review::operator==(const Review& other) const { return id == other.id; }
std::strong_ordering Review::operator<=>(const Review& other) const { return createdAt.toMinutes() <=> other.createdAt.toMinutes(); }

void Review::printInfo(std::ostream& os) const {
    os << "Review #" << id << " | " << createdAt << " | " << appointment->getClient()->getName()
        << " -> " << appointment->getMaster()->getName() << " | " << rating << "/" << MAX_REVIEW_RATING
        << " | " << comment;
}

std::ostream& Review::writeTo(std::ostream& os) const {
    printInfo(os);
    return os;
}
