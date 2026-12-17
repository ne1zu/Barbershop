#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <QDate>
#include <QIcon>
#include <QMargins>
#include <QPixmap>
#include <QString>
#include <QStringList>
#include "models/appointment.h"
#include "controllers/barbershop.h"
#include "models/datetime.h"
#include "models/payment.h"
#include "models/review.h"

class QComboBox;
class QFrame;
class QLabel;
class QLayout;
class QVBoxLayout;
class QPushButton;
class QTableWidget;
class QTableWidgetItem;
class QWidget;

enum class DialogKind { Info, Success, Warning, Error, Question };

QPixmap dialogPixmap(DialogKind kind);

QString qs(const std::string& text);
std::string ss(const QString& text);

QDate toQDate(const DateTime& value);
DateTime toDateTime(const QDate& date, int minuteOfDay = 0);

QString formatDay(const DateTime& value);
QString formatDayTime(const DateTime& value);
QString formatClock(int minuteOfDay);
void setActionEnabled(QPushButton* button, bool enabled, const QString& hint);
QString money(double value);
QString timeRangeText(const Appointment& appointment);
void fixColumn(QTableWidget* table, int column, int width);

QString statusText(AppointmentStatus status);
QString statusKind(AppointmentStatus status);
QString levelText(const std::string& level);
QString levelKind(const std::string& level);
QString paymentMethodText(PaymentMethod method);
QString weekdayName(int dayOfWeek);
QString weekdayShort(int dayOfWeek);
QString dayOffText(int dayOff);
QString fullDayTitle(const DateTime& value);
QString initials(const std::string& name);

std::shared_ptr<Client> findClientById(const Barbershop& shop, int id);
std::shared_ptr<Master> findMasterById(const Barbershop& shop, int id);
std::shared_ptr<Service> findServiceById(const Barbershop& shop, int id);
std::shared_ptr<Appointment> findAppointmentById(const Barbershop& shop, int id);

std::vector<std::shared_ptr<Appointment>> sortedAppointments(const Barbershop& shop);
std::vector<std::shared_ptr<Appointment>> sortedAppointments(const Barbershop& shop, int order);
void addSortItems(QComboBox* combo);
using RateHandler = std::function<void(const std::shared_ptr<Appointment>&)>;
void fillClientHistory(QTableWidget* table, const Barbershop& shop, const std::shared_ptr<Client>& client,
    const RateHandler& onRate = RateHandler());

QFrame* makeReviewCard(const std::shared_ptr<Review>& review, QPushButton** removeButton = nullptr);
QString starsText(int rating);
QLabel* makeStars(int rating, bool large = false);
QString reviewsCountText(int count);
QString ratingSummary(const Barbershop& shop, const Master& master);
QString ratingShort(const Barbershop& shop, const Master& master);
QString reviewerName(const std::string& fullName);
std::vector<std::shared_ptr<Appointment>> unreviewedVisits(const Barbershop& shop, const Client& client);
std::shared_ptr<Review> findReviewByAppointment(const Barbershop& shop, const Appointment& appointment);

QLabel* makeLabel(const QString& text, const QString& objectName = QString());
QLabel* makeBadge(const QString& text, const QString& kind);
void setBadge(QLabel* badge, const QString& text, const QString& kind);
QWidget* makeBadgeCell(const QString& text, const QString& kind);
QPushButton* makeButton(const QString& text, const QString& kind = QString());
QFrame* makeCard();
QFrame* makeStatCard(const QString& title, const QString& value, const QString& hint = QString(),
    bool accent = false, QLabel** valueLabel = nullptr);
QWidget* makeBarRow(const QString& label, double value, double maxValue, const QString& valueText);
QWidget* makeInfoRow(const QString& key, QLabel** valueLabel);

QTableWidget* makeTable(const QStringList& headers);
void useBadgeColumn(QTableWidget* table, int column);
void setBadgeItem(QTableWidget* table, int row, int column, const QString& text, const QString& kind);
QTableWidgetItem* makeItem(const QString& text, bool alignRight = false);
void fitTableHeight(QTableWidget* table);
void clearLayout(QLayout* layout);
QVBoxLayout* makeScrollContent(QWidget* host, const QMargins& outerMargins = QMargins(28, 20, 20, 20), int spacing = 16);
void repolish(QWidget* widget);

QIcon makeIcon(const QString& name);
