#include "utils.h"
#include <QByteArray>
#include <QCryptographicHash>

std::string hashPassword(std::string_view password) {
    QByteArray data(password.data(), static_cast<qsizetype>(password.size()));
    QByteArray hash = QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
    return std::string(hash.constData(), static_cast<size_t>(hash.size()));
}
