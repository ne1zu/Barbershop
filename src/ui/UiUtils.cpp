#include "UiUtils.h"
#include "QtOwnership.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <QBoxLayout>
#include <QComboBox>
#include <QFontMetrics>
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QLayout>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QStyledItemDelegate>
#include <QApplication>
#include <QProgressBar>
#include <QScrollArea>
#include <QPushButton>
#include <QStyle>
#include <QTableWidget>
#include "config.h"

namespace {
    QPolygonF regularPolygon(const QPointF& center, double radius, int sides, double startAngleDegrees) {
        QPolygonF polygon;
        for (int i = 0; i < sides; ++i) {
            const double angle = (startAngleDegrees + 360.0 * i / sides) * 3.14159265358979323846 / 180.0;
            polygon << QPointF(center.x() + radius * std::cos(angle), center.y() + radius * std::sin(angle));
        }
        return polygon;
    }
}

QPixmap dialogPixmap(DialogKind kind) {
    const int size = 56;
    QPixmap pixmap(size * 2, size * 2);
    pixmap.setDevicePixelRatio(2.0);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);

    const QPointF center(28, 28);
    QColor color("#e6c9a2");
    QColor background("#2a2520");
    QPainterPath shape;

    if (kind == DialogKind::Error) {
        color = QColor("#ef6b70");
        background = QColor("#2a1517");
        shape.addPolygon(regularPolygon(center, 24, 8, -67.5));
    }
    else if (kind == DialogKind::Warning) {
        color = QColor("#e8b04a");
        background = QColor("#2a2111");
        shape.addPolygon(regularPolygon(center, 25, 4, -90));
    }
    else if (kind == DialogKind::Info) {
        color = QColor("#6aa8f0");
        background = QColor("#14212e");
        shape.addPolygon(regularPolygon(center, 25, 6, -90));
    }
    else if (kind == DialogKind::Success) {
        color = QColor("#46c28e");
        background = QColor("#11261d");
        shape.addRoundedRect(QRectF(5, 5, 46, 46), 14, 14);
    }
    else {
        shape.addRoundedRect(QRectF(5, 5, 46, 38), 12, 12);
        shape.moveTo(14, 42);
        shape.lineTo(12, 52);
        shape.lineTo(25, 43);
        shape.closeSubpath();
    }

    QPen outline(color, 2.6);
    outline.setJoinStyle(Qt::RoundJoin);
    p.setPen(outline);
    p.setBrush(background);
    p.drawPath(shape);

    QPen glyph(color, 3.6);
    glyph.setCapStyle(Qt::RoundCap);
    glyph.setJoinStyle(Qt::RoundJoin);
    p.setPen(glyph);

    if (kind == DialogKind::Error) {
        p.drawLine(QPointF(20, 20), QPointF(36, 36));
        p.drawLine(QPointF(36, 20), QPointF(20, 36));
    }
    else if (kind == DialogKind::Warning) {
        p.drawLine(QPointF(28, 17), QPointF(28, 31));
        p.drawPoint(QPointF(28, 39));
    }
    else if (kind == DialogKind::Info) {
        p.drawPoint(QPointF(28, 18));
        p.drawLine(QPointF(28, 26), QPointF(28, 38));
    }
    else if (kind == DialogKind::Success) {
        p.drawPolyline(QPolygonF({ QPointF(17, 29), QPointF(25, 37), QPointF(39, 20) }));
    }
    else {
        QFont font = p.font();
        font.setPixelSize(26);
        font.setBold(true);
        p.setFont(font);
        p.drawText(QRectF(5, 5, 46, 38), Qt::AlignCenter, QStringLiteral("?"));
    }
    return pixmap;
}

QString qs(const std::string& text) { return QString::fromStdString(text); }
std::string ss(const QString& text) { return text.toStdString(); }

QDate toQDate(const DateTime& value) {
    return QDate(value.getYear(), value.getMonth(), value.getDay());
}

DateTime toDateTime(const QDate& date, int minuteOfDay) {
    return DateTime(date.year(), date.month(), date.day(), minuteOfDay / 60, minuteOfDay % 60);
}

QString formatClock(int minuteOfDay) {
    return QString("%1:%2").arg(minuteOfDay / 60, 2, 10, QChar('0')).arg(minuteOfDay % 60, 2, 10, QChar('0'));
}

QString formatDay(const DateTime& value) {
    return QString("%1.%2.%3")
        .arg(value.getDay(), 2, 10, QChar('0'))
        .arg(value.getMonth(), 2, 10, QChar('0'))
        .arg(value.getYear());
}

QString formatDayTime(const DateTime& value) {
    return formatDay(value) + " " + formatClock(value.getHour() * 60 + value.getMinute());
}

QString money(double value) {
    return QString::number(value, 'f', 2) + " BYN";
}

QString statusText(AppointmentStatus status) {
    switch (status) {
    case AppointmentStatus::Pending: return QString::fromUtf8("Ожидает");
    case AppointmentStatus::Confirmed: return QString::fromUtf8("Подтверждена");
    case AppointmentStatus::Arrived: return QString::fromUtf8("Пришёл");
    case AppointmentStatus::NoShow: return QString::fromUtf8("Неявка");
    case AppointmentStatus::Cancelled: return QString::fromUtf8("Отменена");
    }
    return QString();
}

QString statusKind(AppointmentStatus status) {
    switch (status) {
    case AppointmentStatus::Pending: return "pending";
    case AppointmentStatus::Confirmed: return "confirmed";
    case AppointmentStatus::Arrived: return "arrived";
    case AppointmentStatus::NoShow: return "noshow";
    case AppointmentStatus::Cancelled: return "cancelled";
    }
    return QString();
}

QString levelText(const std::string& level) {
    const QString key = qs(level);
    if (key == "New") return QString::fromUtf8("Новый");
    if (key == "Regular") return QString::fromUtf8("Постоянный");
    if (key == "Bronze") return QString::fromUtf8("Бронза");
    if (key == "Silver") return QString::fromUtf8("Серебро");
    if (key == "Gold") return QString::fromUtf8("Золото");
    if (key == "Banned") return QString::fromUtf8("Заблокирован");
    if (key == "Top") return QString::fromUtf8("Топ-мастер");
    if (key == "Standard") return QString::fromUtf8("Мастер");
    if (key == "Junior") return QString::fromUtf8("Младший мастер");
    return key;
}

QString levelKind(const std::string& level) {
    return qs(level).toLower();
}

QString paymentMethodText(PaymentMethod method) {
    return method == PaymentMethod::Cash ? QString::fromUtf8("Наличные") : QString::fromUtf8("Карта");
}

QString weekdayName(int dayOfWeek) {
    static constexpr std::array<const char*, 7> names = { "Понедельник", "Вторник", "Среда", "Четверг", "Пятница", "Суббота", "Воскресенье" };
    if (dayOfWeek < 0 || dayOfWeek > 6) return QString();
    return QString::fromUtf8(names[dayOfWeek]);
}

QString weekdayShort(int dayOfWeek) {
    static constexpr std::array<const char*, 7> names = { "Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс" };
    if (dayOfWeek < 0 || dayOfWeek > 6) return QString();
    return QString::fromUtf8(names[dayOfWeek]);
}

QString dayOffText(int dayOff) {
    if (dayOff < 0 || dayOff > 6) return QString::fromUtf8("нет");
    return weekdayName(dayOff);
}

QString fullDayTitle(const DateTime& value) {
    return weekdayName(value.dayOfWeek()) + ", " + formatDay(value);
}

QString initials(const std::string& name) {
    const QStringList parts = qs(name).split(' ', Qt::SkipEmptyParts);
    QString result;
    for (int i = 0; i < parts.size() && i < 2; ++i) result += parts[i].left(1).toUpper();
    return result.isEmpty() ? QString("?") : result;
}

std::shared_ptr<Client> findClientById(const Barbershop& shop, int id) {
    for (const auto& item : shop.getClients()) {
        if (item->getId() == id) return item;
    }
    return nullptr;
}

std::shared_ptr<Master> findMasterById(const Barbershop& shop, int id) {
    for (const auto& item : shop.getMasters()) {
        if (item->getId() == id) return item;
    }
    return nullptr;
}

std::shared_ptr<Service> findServiceById(const Barbershop& shop, int id) {
    for (const auto& item : shop.getServices()) {
        if (item->getId() == id) return item;
    }
    return nullptr;
}

std::shared_ptr<Appointment> findAppointmentById(const Barbershop& shop, int id) {
    for (const auto& item : shop.getAppointments()) {
        if (item->getId() == id) return item;
    }
    return nullptr;
}

namespace {
    bool startsEarlier(const std::shared_ptr<Appointment>& first, const std::shared_ptr<Appointment>& second) {
        return first->getStart() < second->getStart();
    }
}

std::vector<std::shared_ptr<Appointment>> sortedAppointments(const Barbershop& shop) {
    std::vector<std::shared_ptr<Appointment>> result;
    for (const auto& item : shop.getAppointments()) result.push_back(item);
    std::sort(result.begin(), result.end(), startsEarlier);
    return result;
}

std::vector<std::shared_ptr<Appointment>> sortedAppointments(const Barbershop& shop, int order) {
    std::vector<std::shared_ptr<Appointment>> result = sortedAppointments(shop);
    if (order == 1) std::reverse(result.begin(), result.end());
    else if (order == 2 || order == 3) {
        std::stable_sort(result.begin(), result.end(),
            [order](const std::shared_ptr<Appointment>& first, const std::shared_ptr<Appointment>& second) {
                if (first->getCreatedAt().toMinutes() != second->getCreatedAt().toMinutes()) {
                    return order == 2 ? first->getCreatedAt().toMinutes() > second->getCreatedAt().toMinutes()
                        : first->getCreatedAt().toMinutes() < second->getCreatedAt().toMinutes();
                }
                return order == 2 ? first->getId() > second->getId() : first->getId() < second->getId();
            });
    }
    return result;
}

namespace {
    QWidget* makeReviewCell(const Barbershop& shop, const std::shared_ptr<Appointment>& appointment,
        const RateHandler& onRate) {
        auto* cell = makeQt<QWidget>();
        auto* layout = new QHBoxLayout(cell);
        layout->setContentsMargins(8, 0, 8, 0);
        const bool canBeRated = appointment->isPaid() && appointment->getStatus() == AppointmentStatus::Arrived;
        if (std::shared_ptr<Review> review = findReviewByAppointment(shop, *appointment); review) {
            QLabel* stars = makeStars(review->getRating());
            stars->setToolTip(review->getComment().empty() ? QString::fromUtf8("Без комментария")
                : qs(review->getComment()));
            layout->addWidget(stars, 0, Qt::AlignLeft | Qt::AlignVCenter);
        }
        else if (canBeRated && onRate) {
            QPushButton* rate = makeButton(QString::fromUtf8("Оценить"), "primary");
            rate->setStyleSheet("padding: 5px 16px;");
            QObject::connect(rate, &QPushButton::clicked, rate, [onRate, appointment]() { onRate(appointment); });
            layout->addWidget(rate, 0, Qt::AlignLeft | Qt::AlignVCenter);
        }
        else {
            layout->addWidget(makeLabel(canBeRated ? QString::fromUtf8("Без оценки") : QString::fromUtf8("—"),
                "mutedSmall"), 0, Qt::AlignLeft | Qt::AlignVCenter);
        }
        layout->addStretch(1);
        return cell;
    }
}

void fillClientHistory(QTableWidget* table, const Barbershop& shop, const std::shared_ptr<Client>& client,
    const RateHandler& onRate) {
    table->setRowCount(0);
    const std::vector<std::shared_ptr<Appointment>> all = sortedAppointments(shop);
    for (int i = static_cast<int>(all.size()) - 1; i >= 0; --i) {
        const std::shared_ptr<Appointment>& appointment = all[i];
        if (appointment->getClient().get() != client.get()) continue;
        int row = table->rowCount();
        table->insertRow(row);
        table->setItem(row, 0, makeItem(formatDay(appointment->getStart())));
        table->setItem(row, 1, makeItem(timeRangeText(*appointment)));
        table->setItem(row, 2, makeItem(qs(appointment->getMaster()->getName())));
        table->setItem(row, 3, makeItem(qs(appointment->getService()->getName())));
        table->setItem(row, 4, makeItem(money(appointment->getPrice())));
        table->setCellWidget(row, 5, makeBadgeCell(statusText(appointment->getStatus()),
            statusKind(appointment->getStatus())));
        table->setCellWidget(row, 6, makeReviewCell(shop, appointment, onRate));
    }
    fitTableHeight(table);
}

std::shared_ptr<Review> findReviewByAppointment(const Barbershop& shop, const Appointment& appointment) {
    for (const auto& review : shop.getReviews()) {
        if (review->getAppointment()->getId() == appointment.getId()) return review;
    }
    return nullptr;
}

std::vector<std::shared_ptr<Appointment>> unreviewedVisits(const Barbershop& shop, const Client& client) {
    std::vector<std::shared_ptr<Appointment>> result;
    for (const auto& appointment : shop.getAppointments()) {
        if (*appointment->getClient() == client && appointment->isPaid() && !appointment->isReviewed()
            && appointment->getStatus() == AppointmentStatus::Arrived) {
            result.push_back(appointment);
        }
    }
    std::sort(result.begin(), result.end(), [](const std::shared_ptr<Appointment>& first,
        const std::shared_ptr<Appointment>& second) { return first->getStart() > second->getStart(); });
    return result;
}

QString starsText(int rating) {
    QString text;
    for (int star = 1; star <= MAX_REVIEW_RATING; ++star) {
        text += star <= rating ? QString::fromUtf8("★") : QString::fromUtf8("☆");
    }
    return text;
}

QLabel* makeStars(int rating, bool large) {
    return makeLabel(starsText(rating), large ? "starsLarge" : "stars");
}

QFrame* makeReviewCard(const std::shared_ptr<Review>& review, QPushButton** removeButton) {
    auto* card = makeQt<QFrame>();
    card->setObjectName("reviewCard");
    auto* box = new QVBoxLayout(card);
    box->setContentsMargins(16, 12, 16, 12);
    box->setSpacing(6);
    auto* head = makeQt<QHBoxLayout>();
    head->setSpacing(10);
    head->addWidget(makeStars(review->getRating()));
    head->addWidget(makeLabel(reviewerName(review->getClient()->getName()), "infoValue"));
    head->addStretch(1);
    head->addWidget(makeLabel(formatDay(review->getCreatedAt()), "mutedSmall"));
    if (removeButton != nullptr) {
        *removeButton = makeButton(QString::fromUtf8("Удалить"), "danger");
        (*removeButton)->setStyleSheet("padding: 4px 14px;");
        head->addWidget(*removeButton);
    }
    box->addLayout(head);
    box->addWidget(makeLabel(qs(review->getAppointment()->getService()->getName()), "mutedSmall"));
    if (!review->getComment().empty()) {
        QLabel* text = makeLabel(qs(review->getComment()), "reviewText");
        text->setWordWrap(true);
        box->addWidget(text);
    }
    return card;
}

QString reviewsCountText(int count) {
    const int lastTwo = count % 100;
    const int last = count % 10;
    QString word = QString::fromUtf8("отзывов");
    if (lastTwo < 11 || lastTwo > 14) {
        if (last == 1) word = QString::fromUtf8("отзыв");
        else if (last >= 2 && last <= 4) word = QString::fromUtf8("отзыва");
    }
    return QString("%1 %2").arg(count).arg(word);
}

QString ratingSummary(const Barbershop& shop, const Master& master) {
    const auto count = static_cast<int>(shop.getMasterReviews(master).size());
    if (count == 0) return QString::fromUtf8("Пока нет отзывов");
    return QString::fromUtf8("★ %1  ·  %2").arg(master.getRating(), 0, 'f', 1).arg(reviewsCountText(count));
}

QString ratingShort(const Barbershop& shop, const Master& master) {
    if (shop.getMasterReviews(master).empty()) return QString::fromUtf8("нет оценок");
    return QString::fromUtf8("★ %1").arg(master.getRating(), 0, 'f', 1);
}

QString reviewerName(const std::string& fullName) {
    const QStringList parts = qs(fullName).split(' ', Qt::SkipEmptyParts);
    if (parts.size() < 2) return qs(fullName);
    return parts[0] + " " + parts[1].left(1) + ".";
}

void addSortItems(QComboBox* combo) {
    combo->addItem(QString::fromUtf8("Сначала недавно созданные"), 2);
    combo->addItem(QString::fromUtf8("Сначала давно созданные"), 3);
    combo->addItem(QString::fromUtf8("Сначала ближайшие по дате и времени"), 0);
    combo->addItem(QString::fromUtf8("Сначала поздние по дате и времени"), 1);
}

QLabel* makeLabel(const QString& text, const QString& objectName) {
    auto* label = makeQt<QLabel>(text);
    if (!objectName.isEmpty()) label->setObjectName(objectName);
    return label;
}

void repolish(QWidget* widget) {
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

namespace {
    void fitBadge(QLabel* badge) {
        QFont font = badge->font();
        font.setBold(true);
        font.setPixelSize(11);
        badge->setMinimumWidth(QFontMetrics(font).horizontalAdvance(badge->text()) + 34);
    }
}

void setBadge(QLabel* badge, const QString& text, const QString& kind) {
    badge->setText(text);
    fitBadge(badge);
    badge->setProperty("kind", kind);
    repolish(badge);
}

QLabel* makeBadge(const QString& text, const QString& kind) {
    auto* badge = makeQt<QLabel>(text);
    badge->setObjectName("badge");
    badge->setProperty("kind", kind);
    badge->setAlignment(Qt::AlignCenter);
    badge->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    fitBadge(badge);
    return badge;
}

QWidget* makeBadgeCell(const QString& text, const QString& kind) {
    auto* cell = makeQt<QWidget>();
    auto* layout = new QHBoxLayout(cell);
    layout->setContentsMargins(8, 0, 8, 0);
    layout->addWidget(makeBadge(text, kind), 0, Qt::AlignLeft | Qt::AlignVCenter);
    layout->addStretch(1);
    return cell;
}

QPushButton* makeButton(const QString& text, const QString& kind) {
    auto* button = makeQt<QPushButton>(text);
    if (!kind.isEmpty()) button->setProperty("kind", kind);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

QFrame* makeCard() {
    auto* card = makeQt<QFrame>();
    card->setObjectName("card");
    return card;
}

QFrame* makeStatCard(const QString& title, const QString& value, const QString& hint, bool accent,
    QLabel** valueLabel) {
    QFrame* card = makeCard();
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(4);
    layout->addWidget(makeLabel(title.toUpper(), "statTitle"));
    QLabel* valueText = makeLabel(value, accent ? "statValueAccent" : "statValue");
    layout->addWidget(valueText);
    QLabel* hintText = makeLabel(hint, "mutedSmall");
    hintText->setWordWrap(true);
    hintText->setVisible(!hint.isEmpty());
    layout->addWidget(hintText);
    if (valueLabel != nullptr) *valueLabel = valueText;
    return card;
}

QWidget* makeBarRow(const QString& label, double value, double maxValue, const QString& valueText) {
    auto* row = makeQt<QWidget>();
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 3, 0, 3);
    layout->setSpacing(12);
    QLabel* name = makeLabel(label);
    name->setMinimumWidth(150);
    name->setMaximumWidth(190);
    layout->addWidget(name);
    auto* bar = makeQt<QProgressBar>();
    bar->setRange(0, 1000);
    bar->setValue(maxValue > 0 ? static_cast<int>(value / maxValue * 1000.0) : 0);
    bar->setTextVisible(false);
    layout->addWidget(bar, 1);
    QLabel* amount = makeLabel(valueText);
    amount->setMinimumWidth(90);
    amount->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    layout->addWidget(amount);
    return row;
}

QWidget* makeInfoRow(const QString& key, QLabel** valueLabel) {
    auto* row = makeQt<QWidget>();
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 2, 0, 2);
    QLabel* keyLabel = makeLabel(key, "infoKey");
    keyLabel->setMinimumWidth(96);
    keyLabel->setMaximumWidth(96);
    layout->addWidget(keyLabel);
    QLabel* value = makeLabel("-", "infoValue");
    value->setWordWrap(true);
    value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    layout->addWidget(value, 1);
    *valueLabel = value;
    return row;
}

QTableWidget* makeTable(const QStringList& headers) {
    auto* table = makeQt<QTableWidget>();
    table->setColumnCount(headers.size());
    QStringList upper;
    for (const QString& header : headers) upper << header.toUpper();
    table->setHorizontalHeaderLabels(upper);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->setWordWrap(false);
    table->setFocusPolicy(Qt::NoFocus);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(48);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setHighlightSections(false);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    return table;
}

namespace {
    const int BADGE_KIND_ROLE = Qt::UserRole + 1;

    void badgeColors(const QString& kind, QColor& background, QColor& foreground) {
        background = QColor("#2a2a2e");
        foreground = QColor("#b5b5bb");
        if (kind == "pending") { background = QColor("#2e2716"); foreground = QColor("#e0b44c"); }
        else if (kind == "confirmed") { background = QColor("#142a21"); foreground = QColor("#46c28e"); }
        else if (kind == "arrived") { background = QColor("#13293a"); foreground = QColor("#55b2e6"); }
        else if (kind == "noshow") { background = QColor("#3a1a1d"); foreground = QColor("#ef6b70"); }
        else if (kind == "cancelled") { background = QColor("#26262a"); foreground = QColor("#85858d"); }
        else if (kind == "paid") { background = QColor("#33281a"); foreground = QColor("#e6c9a2"); }
    }

    class BadgeDelegate : public QStyledItemDelegate {
    public:
        explicit BadgeDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

        QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
            QSize size = QStyledItemDelegate::sizeHint(option, index);
            QFont font = option.font;
            font.setBold(true);
            font.setPixelSize(11);
            size.setWidth(QFontMetrics(font).horizontalAdvance(index.data().toString()) + 44);
            return size;
        }

        void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
            QStyleOptionViewItem plain(option);
            initStyleOption(&plain, index);
            const QString text = plain.text;
            plain.text.clear();
            const QWidget* widget = option.widget;
            const QStyle* style = widget != nullptr ? widget->style() : QApplication::style();
            style->drawControl(QStyle::CE_ItemViewItem, &plain, painter, widget);
            if (text.isEmpty()) return;

            QColor background;
            QColor foreground;
            badgeColors(index.data(BADGE_KIND_ROLE).toString(), background, foreground);
            QFont font = option.font;
            font.setBold(true);
            font.setPixelSize(11);
            const int width = QFontMetrics(font).horizontalAdvance(text) + 28;
            const int height = 22;
            QRect rect(option.rect.left() + 8, option.rect.center().y() - height / 2, width, height);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(Qt::NoPen);
            painter->setBrush(background);
            painter->drawRoundedRect(rect, 11, 11);
            painter->setFont(font);
            painter->setPen(foreground);
            painter->drawText(rect, Qt::AlignCenter, text);
            painter->restore();
        }
    };
}

void useBadgeColumn(QTableWidget* table, int column) {
    table->setItemDelegateForColumn(column, new BadgeDelegate(table));
}

void setBadgeItem(QTableWidget* table, int row, int column, const QString& text, const QString& kind) {
    QTableWidgetItem* item = makeItem(text);
    item->setData(BADGE_KIND_ROLE, kind);
    table->setItem(row, column, item);
}

QTableWidgetItem* makeItem(const QString& text, bool alignRight) {
    auto* item = makeQt<QTableWidgetItem>(text);
    item->setTextAlignment((alignRight ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter);
    return item;
}

void fitTableHeight(QTableWidget* table) {
    int height = table->horizontalHeader()->sizeHint().height() + 4;
    for (int row = 0; row < table->rowCount(); ++row) height += table->rowHeight(row);
    table->setFixedHeight(height);
}

void clearLayout(QLayout* layout) {
    while (QLayoutItem* taken = layout->takeAt(0)) {
        std::unique_ptr<QLayoutItem> item(taken);
        if (item->widget() != nullptr) {
            item->widget()->hide();
            item->widget()->deleteLater();
        }
        else if (item->layout() != nullptr) {
            clearLayout(item->layout());
        }
    }
}

QVBoxLayout* makeScrollContent(QWidget* host, const QMargins& outerMargins, int spacing) {
    auto* outer = new QVBoxLayout(host);
    outer->setContentsMargins(outerMargins);
    auto* scroll = makeQt<QScrollArea>();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outer->addWidget(scroll);
    auto* inner = makeQt<QWidget>();
    scroll->setWidget(inner);
    auto* content = new QVBoxLayout(inner);
    content->setContentsMargins(0, 0, 8, 0);
    content->setSpacing(spacing);
    return content;
}

namespace {
    QPixmap drawIcon(const QString& name, const QColor& color) {
        const int size = 20;
        QPixmap pixmap(size * 2, size * 2);
        pixmap.setDevicePixelRatio(2.0);
        pixmap.fill(Qt::transparent);
        QPainter p(&pixmap);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);

        if (name == "calendar") {
            p.drawRoundedRect(QRectF(3, 4.5, 14, 12.5), 2.5, 2.5);
            p.drawLine(QPointF(3, 8.5), QPointF(17, 8.5));
            p.drawLine(QPointF(7, 2.5), QPointF(7, 5.5));
            p.drawLine(QPointF(13, 2.5), QPointF(13, 5.5));
        }
        else if (name == "list") {
            p.drawLine(QPointF(8, 5.5), QPointF(17, 5.5));
            p.drawLine(QPointF(8, 10), QPointF(17, 10));
            p.drawLine(QPointF(8, 14.5), QPointF(17, 14.5));
            p.drawPoint(QPointF(4, 5.5));
            p.drawPoint(QPointF(4, 10));
            p.drawPoint(QPointF(4, 14.5));
        }
        else if (name == "users") {
            p.drawEllipse(QPointF(7.5, 7), 2.8, 2.8);
            p.drawArc(QRectF(2.5, 11, 10, 8), 0, 180 * 16);
            p.drawEllipse(QPointF(14, 7.5), 2.2, 2.2);
            p.drawArc(QRectF(11.5, 11.5, 7, 6), 0, 180 * 16);
        }
        else if (name == "user") {
            p.drawEllipse(QPointF(10, 7), 3.2, 3.2);
            p.drawArc(QRectF(4, 12, 12, 9), 0, 180 * 16);
        }
        else if (name == "scissors") {
            p.drawEllipse(QPointF(5.5, 15), 2.5, 2.5);
            p.drawEllipse(QPointF(14.5, 15), 2.5, 2.5);
            p.drawLine(QPointF(7, 13), QPointF(14, 3));
            p.drawLine(QPointF(13, 13), QPointF(6, 3));
        }
        else if (name == "cash") {
            p.drawRoundedRect(QRectF(2, 5, 16, 10), 2.5, 2.5);
            p.drawEllipse(QPointF(10, 10), 2.4, 2.4);
        }
        else if (name == "chart") {
            p.drawLine(QPointF(5, 16.5), QPointF(5, 10));
            p.drawLine(QPointF(10, 16.5), QPointF(10, 4.5));
            p.drawLine(QPointF(15, 16.5), QPointF(15, 8));
        }
        else if (name == "clock") {
            p.drawEllipse(QPointF(10, 10), 7.2, 7.2);
            p.drawLine(QPointF(10, 10), QPointF(10, 5.5));
            p.drawLine(QPointF(10, 10), QPointF(13.2, 11.5));
        }
        else if (name == "database") {
            p.drawEllipse(QRectF(4, 3, 12, 4.5));
            p.drawLine(QPointF(4, 5.2), QPointF(4, 14.8));
            p.drawLine(QPointF(16, 5.2), QPointF(16, 14.8));
            p.drawArc(QRectF(4, 12.5, 12, 4.5), 180 * 16, 180 * 16);
        }
        else if (name == "book") {
            p.drawRoundedRect(QRectF(4, 2.5, 12, 15), 2, 2);
            p.drawLine(QPointF(7.5, 7), QPointF(12.5, 7));
            p.drawLine(QPointF(7.5, 10.5), QPointF(12.5, 10.5));
        }
        else if (name == "star") {
            QPolygonF star;
            for (int i = 0; i < 10; ++i) {
                const double angle = (-90.0 + 36.0 * i) * 3.14159265358979323846 / 180.0;
                const double radius = i % 2 == 0 ? 7.6 : 3.4;
                star << QPointF(10 + radius * std::cos(angle), 10.5 + radius * std::sin(angle));
            }
            p.drawPolygon(star);
        }
        else if (name == "plus") {
            p.drawLine(QPointF(10, 4), QPointF(10, 16));
            p.drawLine(QPointF(4, 10), QPointF(16, 10));
        }
        return pixmap;
    }
}

QIcon makeIcon(const QString& name) {
    QIcon icon;
    icon.addPixmap(drawIcon(name, QColor("#8e8e97")), QIcon::Normal, QIcon::Off);
    icon.addPixmap(drawIcon(name, QColor("#f1f1f1")), QIcon::Active, QIcon::Off);
    icon.addPixmap(drawIcon(name, QColor("#e6c9a2")), QIcon::Normal, QIcon::On);
    icon.addPixmap(drawIcon(name, QColor("#e6c9a2")), QIcon::Active, QIcon::On);
    return icon;
}

void setActionEnabled(QPushButton* button, bool enabled, const QString& hint) {
    button->setEnabled(enabled);
    button->setVisible(enabled);
    button->setToolTip(enabled ? QString() : hint);
}

QString timeRangeText(const Appointment& appointment) {
    int start = appointment.getStart().minuteOfDay();
    return formatClock(start) + QString::fromUtf8(" – ") + formatClock(start + appointment.getDuration());
}

void fixColumn(QTableWidget* table, int column, int width) {
    table->horizontalHeader()->setSectionResizeMode(column, QHeaderView::Fixed);
    table->setColumnWidth(column, width);
}
