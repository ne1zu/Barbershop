#include "ui/pages/StatsPage.h"
#include "ui/app/QtOwnership.h"
#include <algorithm>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QToolTip>
#include <QVariantAnimation>
#include <QMouseEvent>
#include <array>
#include <cmath>
#include "ui/dialogs/ReviewDialogs.h"
#include "ui/utils/UiUtils.h"
#include "common/config.h"
#include "common/collection.h"
#include "controllers/statistics.h"

namespace {
    QFrame* sectionCard(const QString& title, QVBoxLayout** boxOut) {
        QFrame* card = makeCard();
        auto* box = new QVBoxLayout(card);
        box->setContentsMargins(22, 18, 22, 18);
        box->setSpacing(8);
        box->addWidget(makeLabel(title, "sectionTitle"));
        *boxOut = box;
        return card;
    }
}

namespace {
    const QColor CHART_GOLD("#e6c9a2");
    const QColor CHART_GOLD_DARK("#8c7556");
    const QColor CHART_CELL("#232328");
    const QColor CHART_MUTED("#8a8a93");

    double clamp01(double value) { return std::max(0.0, std::min(1.0, value)); }
    double easeOut(double value) { return 1.0 - std::pow(1.0 - clamp01(value), 3.0); }

    QColor mix(const QColor& from, const QColor& to, double amount) {
        const double t = clamp01(amount);
        return QColor::fromRgbF(from.redF() + (to.redF() - from.redF()) * t,
            from.greenF() + (to.greenF() - from.greenF()) * t, from.blueF() + (to.blueF() - from.blueF()) * t);
    }

    class AnimatedChart : public QWidget {
    private:
        QVariantAnimation* animation;
        bool started = false;
        double progress = 0.0;

    protected:
        double progressValue() const { return progress; }

        void showEvent(QShowEvent* event) override {
            QWidget::showEvent(event);
            if (started) return;
            started = true;
            animation->start();
        }

    public:
        AnimatedChart(int durationMs, QWidget* parent) : QWidget(parent), animation(makeQt<QVariantAnimation>(this)) {
            animation->setStartValue(0.0);
            animation->setEndValue(1.0);
            animation->setDuration(durationMs);
            connect(animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
                progress = value.toDouble();
                update();
            });
        }
    };

    using HeatCounts = std::array<std::array<int, 24>, 7>;

    HeatCounts loadByWeekdayHour(const Barbershop& shop, const Master* onlyMaster) {
        HeatCounts counts{};
        for (const auto& appointment : shop.getAppointments()) {
            if (onlyMaster != nullptr && appointment->getMaster().get() != onlyMaster) continue;
            if (const AppointmentStatus status = appointment->getStatus();
                status == AppointmentStatus::Cancelled || status == AppointmentStatus::NoShow) {
                continue;
            }
            counts[static_cast<std::size_t>(appointment->getStart().dayOfWeek())]
                [static_cast<std::size_t>(appointment->getStart().getHour())]++;
        }
        return counts;
    }

    class HeatmapWidget : public AnimatedChart {
    private:
        HeatCounts counts;
        int firstHour = 9;
        int lastHour = 20;
        int maxCount = 1;
        int hoverRow = -1;
        int hoverColumn = -1;

        static constexpr int LEFT = 36;
        static constexpr int TOP = 22;
        static constexpr int CELL_HEIGHT = 30;
        static constexpr int GAP = 3;
        static constexpr int LEGEND = 28;

        int hours() const { return lastHour - firstHour + 1; }
        double cellWidth() const { return (width() - LEFT - 4.0) / hours(); }

        QRectF cellRect(int row, int column) const {
            const double w = cellWidth();
            return QRectF(LEFT + column * w + GAP / 2.0, TOP + row * (CELL_HEIGHT + GAP) + GAP / 2.0, w - GAP,
                CELL_HEIGHT);
        }

    protected:
        void paintEvent(QPaintEvent*) override {
            static const std::array<const char*, 7> days = { "Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс" };
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            QFont small = font();
            small.setPixelSize(11);
            p.setFont(small);
            const int step = cellWidth() >= 26 ? 1 : 2;
            for (int column = 0; column < hours(); column += step) {
                p.setPen(CHART_MUTED);
                p.drawText(QRectF(cellRect(0, column).left(), 0, cellWidth(), TOP - 4), Qt::AlignCenter,
                    QString::number(firstHour + column));
            }
            for (int row = 0; row < 7; ++row) {
                p.setPen(CHART_MUTED);
                p.drawText(QRectF(0, cellRect(row, 0).top(), LEFT - 6, CELL_HEIGHT), Qt::AlignRight | Qt::AlignVCenter,
                    QString::fromUtf8(days[static_cast<std::size_t>(row)]));
                for (int column = 0; column < hours(); ++column) {
                    const int value = counts[static_cast<std::size_t>(row)][static_cast<std::size_t>(firstHour + column)];
                    const double local = clamp01(progressValue() * 1.8 - column * 0.045 - row * 0.02);
                    const double strength = value == 0 ? 0.0 : std::pow(static_cast<double>(value) / maxCount, 0.8);
                    const QRectF rect = cellRect(row, column);
                    p.setPen(Qt::NoPen);
                    p.setBrush(mix(CHART_CELL, CHART_GOLD, strength * easeOut(local)));
                    p.drawRoundedRect(rect, 6, 6);
                    if (row == hoverRow && column == hoverColumn) {
                        p.setBrush(Qt::NoBrush);
                        p.setPen(QPen(QColor("#f1dcbd"), 1.6));
                        p.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
                    }
                    if (value > 0 && cellWidth() >= 28 && local > 0.7) {
                        p.setPen(strength > 0.55 ? QColor("#17171a") : QColor("#d5d5dc"));
                        p.drawText(rect, Qt::AlignCenter, QString::number(value));
                    }
                }
            }
            const double legendTop = TOP + 7 * (CELL_HEIGHT + GAP) + 8;
            QLinearGradient gradient(width() - 160, 0, width() - 50, 0);
            gradient.setColorAt(0, CHART_CELL);
            gradient.setColorAt(1, CHART_GOLD);
            p.setPen(Qt::NoPen);
            p.setBrush(gradient);
            p.drawRoundedRect(QRectF(width() - 160, legendTop + 4, 110, 8), 4, 4);
            p.setPen(CHART_MUTED);
            p.drawText(QRectF(width() - 226, legendTop, 60, 16), Qt::AlignRight | Qt::AlignVCenter, QString::fromUtf8("реже"));
            p.drawText(QRectF(width() - 44, legendTop, 40, 16), Qt::AlignLeft | Qt::AlignVCenter, QString::fromUtf8("чаще"));
        }

        bool cellAt(const QPointF& position, int& row, int& column) const {
            for (int r = 0; r < 7; ++r) {
                for (int c = 0; c < hours(); ++c) {
                    if (!cellRect(r, c).contains(position)) continue;
                    row = r;
                    column = c;
                    return true;
                }
            }
            return false;
        }

        void mouseMoveEvent(QMouseEvent* event) override {
            const QPointF position = event->position();
            int row = -1;
            int column = -1;
            cellAt(position, row, column);
            if (row == hoverRow && column == hoverColumn) return;
            hoverRow = row;
            hoverColumn = column;
            update();
            if (row < 0) {
                QToolTip::hideText();
                return;
            }
            static const std::array<const char*, 7> names = { "Понедельник", "Вторник", "Среда", "Четверг", "Пятница",
                "Суббота", "Воскресенье" };
            const int value = counts[static_cast<std::size_t>(row)][static_cast<std::size_t>(firstHour + column)];
            QToolTip::showText(mapToGlobal(position.toPoint()), QString::fromUtf8("%1, %2:00 — записей: %3")
                .arg(QString::fromUtf8(names[static_cast<std::size_t>(row)])).arg(firstHour + column).arg(value), this);
        }

        void leaveEvent(QEvent*) override {
            hoverRow = -1;
            hoverColumn = -1;
            update();
        }

    public:
        HeatmapWidget(const HeatCounts& countsValue, QWidget* parent) : AnimatedChart(1300, parent), counts(countsValue) {
            setMouseTracking(true);
            int first = 23;
            int last = 0;
            for (const auto& dayCounts : counts) {
                for (std::size_t hour = 0; hour < dayCounts.size(); ++hour) {
                    if (dayCounts[hour] == 0) continue;
                    maxCount = std::max(maxCount, dayCounts[hour]);
                    first = std::min(first, static_cast<int>(hour));
                    last = std::max(last, static_cast<int>(hour));
                }
            }
            if (first <= last) {
                firstHour = first;
                lastHour = std::max(last, first + 5);
                lastHour = std::min(lastHour, 23);
            }
            setFixedHeight(TOP + 7 * (CELL_HEIGHT + GAP) + LEGEND);
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        }
    };

    struct DayRevenue {
        QString label;
        double amount;
    };

    std::vector<DayRevenue> revenueLastDays(const Barbershop& shop, int days) {
        std::vector<DayRevenue> result;
        const DateTime now = DateTime::now();
        for (int back = days - 1; back >= 0; --back) {
            result.emplace_back(qs(now.addDays(-back).dateString()).left(5), 0.0);
        }
        for (const auto& payment : shop.getPayments()) {
            const long long back = now.dayNumber() - payment->getPaidAt().dayNumber();
            if (back >= 0 && back < days) result[static_cast<std::size_t>(days - 1 - back)].amount += payment->getAmount();
        }
        return result;
    }

    class ColumnChartWidget : public AnimatedChart {
    private:
        std::vector<DayRevenue> items;
        double maxValue = 1.0;
        int hoverIndex = -1;

        static constexpr int LEFT = 44;
        static constexpr int TOP = 14;
        static constexpr int BOTTOM = 26;

        QRectF plot() const { return QRectF(LEFT, TOP, width() - LEFT - 6.0, height() - TOP - BOTTOM); }
        double slot() const { return plot().width() / static_cast<double>(items.size()); }

    protected:
        void paintEvent(QPaintEvent*) override {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            QFont small = font();
            small.setPixelSize(11);
            p.setFont(small);
            const QRectF area = plot();
            for (int line = 0; line <= 4; ++line) {
                const double y = area.bottom() - area.height() * line / 4.0;
                p.setPen(QPen(QColor(255, 255, 255, line == 0 ? 40 : 16), 1));
                p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
                p.setPen(CHART_MUTED);
                p.drawText(QRectF(0, y - 8, LEFT - 6, 16), Qt::AlignRight | Qt::AlignVCenter,
                    QString::number(maxValue * line / 4.0, 'f', 0));
            }
            for (std::size_t i = 0; i < items.size(); ++i) {
                const double local = easeOut(clamp01(progressValue() * 1.5 - static_cast<double>(i) * 0.03));
                const double height = area.height() * items[i].amount / maxValue * local;
                const double barWidth = slot() * 0.62;
                const QRectF bar(area.left() + slot() * static_cast<double>(i) + (slot() - barWidth) / 2.0,
                    area.bottom() - height, barWidth, height);
                if (height > 0.5) {
                    QLinearGradient gradient(bar.topLeft(), bar.bottomLeft());
                    gradient.setColorAt(0, static_cast<int>(i) == hoverIndex ? QColor("#f1dcbd") : CHART_GOLD);
                    gradient.setColorAt(1, CHART_GOLD_DARK);
                    p.setPen(Qt::NoPen);
                    p.setBrush(gradient);
                    p.drawRoundedRect(bar, 4, 4);
                }
                if (static_cast<int>(i) % 2 == 0 || items.size() <= 8) {
                    p.setPen(CHART_MUTED);
                    p.drawText(QRectF(area.left() + slot() * static_cast<double>(i) - 8, area.bottom() + 6, slot() + 16, 16),
                        Qt::AlignCenter, items[i].label);
                }
            }
        }

        void mouseMoveEvent(QMouseEvent* event) override {
            const QPointF position = event->position();
            int index = -1;
            if (plot().contains(position)) index = static_cast<int>((position.x() - plot().left()) / slot());
            if (index == hoverIndex) return;
            hoverIndex = index;
            update();
            if (index < 0 || index >= static_cast<int>(items.size())) {
                QToolTip::hideText();
                return;
            }
            const DayRevenue& item = items[static_cast<std::size_t>(index)];
            QToolTip::showText(mapToGlobal(position.toPoint()), QString("%1: %2").arg(item.label, money(item.amount)), this);
        }

        void leaveEvent(QEvent*) override {
            hoverIndex = -1;
            update();
        }

    public:
        ColumnChartWidget(const std::vector<DayRevenue>& itemsValue, QWidget* parent)
            : AnimatedChart(1100, parent), items(itemsValue) {
            setMouseTracking(true);
            for (const auto& item : items) maxValue = std::max(maxValue, item.amount);
            maxValue = std::ceil(maxValue / 4.0 / 10.0) * 40.0;
            setFixedHeight(210);
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        }
    };

    struct DonutSlice {
        QString label;
        int value;
        QColor color;
    };

    class DonutWidget : public AnimatedChart {
    private:
        std::vector<DonutSlice> slices;
        int total = 0;

    protected:
        void paintEvent(QPaintEvent*) override {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            const double size = std::min({ height() - 16.0, 160.0, width() * 0.36 });
            const double ringWidth = size * 0.17;
            const QRectF ring(14 + ringWidth / 2, (height() - size) / 2 + ringWidth / 2, size - ringWidth, size - ringWidth);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(CHART_CELL, ringWidth));
            p.drawEllipse(ring);
            double start = 90.0;
            for (const auto& slice : slices) {
                if (slice.value == 0 || total == 0) continue;
                const double span = 360.0 * slice.value / total * easeOut(progressValue());
                p.setPen(QPen(slice.color, ringWidth, Qt::SolidLine, Qt::FlatCap));
                p.drawArc(ring, static_cast<int>(start * 16), static_cast<int>(-std::max(0.0, span - 2.0) * 16));
                start -= span;
            }
            QFont big = font();
            big.setPixelSize(26);
            big.setBold(true);
            p.setFont(big);
            p.setPen(QColor("#ededf0"));
            p.drawText(QRectF(ring.left(), ring.center().y() - 22, ring.width(), 30), Qt::AlignCenter,
                QString::number(static_cast<int>(std::round(total * easeOut(progressValue())))));
            QFont small = font();
            small.setPixelSize(11);
            p.setFont(small);
            p.setPen(CHART_MUTED);
            p.drawText(QRectF(ring.left(), ring.center().y() + 6, ring.width(), 16), Qt::AlignCenter,
                QString::fromUtf8("записей"));
            const double legendX = 14 + size + 26;
            double y = (height() - static_cast<double>(slices.size()) * 26.0) / 2.0;
            for (const auto& slice : slices) {
                p.setPen(Qt::NoPen);
                p.setBrush(slice.color);
                p.drawRoundedRect(QRectF(legendX, y + 6, 10, 10), 3, 3);
                QFont normal = font();
                normal.setPixelSize(13);
                p.setFont(normal);
                p.setPen(QColor("#d5d5dc"));
                p.drawText(QRectF(legendX + 20, y, width() - legendX - 104, 22), Qt::AlignLeft | Qt::AlignVCenter, slice.label);
                p.setPen(QColor("#ededf0"));
                p.drawText(QRectF(width() - 96, y, 44, 22), Qt::AlignRight | Qt::AlignVCenter, QString::number(slice.value));
                p.setPen(CHART_MUTED);
                p.drawText(QRectF(width() - 50, y, 46, 22), Qt::AlignRight | Qt::AlignVCenter,
                    total == 0 ? QString("0%") : QString("%1%").arg(100.0 * slice.value / total, 0, 'f', 0));
                y += 26;
            }
        }

    public:
        DonutWidget(const std::vector<DonutSlice>& slicesValue, QWidget* parent)
            : AnimatedChart(1200, parent), slices(slicesValue) {
            for (const auto& slice : slices) total += slice.value;
            setFixedHeight(190);
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        }
    };

    std::vector<DonutSlice> statusSlices(int pending, int confirmed, int arrived, int noShow, int cancelled) {
        using enum AppointmentStatus;
        return { { statusText(Pending), pending, QColor("#e8b04a") },
            { statusText(Confirmed), confirmed, QColor("#46c28e") },
            { statusText(Arrived), arrived, QColor("#55b2e6") },
            { statusText(NoShow), noShow, QColor("#ef6b70") },
            { statusText(Cancelled), cancelled, QColor("#7d7d86") } };
    }

    void animateCountUp(const QWidget* root) {
        static const QRegularExpression pattern(QStringLiteral("^(\\D*?)(\\d+(?:[.,]\\d+)?)(.*)$"));
        for (QLabel* label : root->findChildren<QLabel*>()) {
            if (label->objectName() != "statValue" && label->objectName() != "statValueAccent") continue;
            const QString original = label->text();
            const QRegularExpressionMatch match = pattern.match(original);
            if (!match.hasMatch()) continue;
            const QString number = match.captured(2);
            const int separator = std::max(static_cast<int>(number.indexOf('.')), static_cast<int>(number.indexOf(',')));
            const int decimals = separator < 0 ? 0 : static_cast<int>(number.size()) - separator - 1;
            const double target = QString(number).replace(',', '.').toDouble();
            if (target <= 0.0) continue;
            const QString prefix = match.captured(1);
            const QString suffix = match.captured(3);
            auto* animation = makeQt<QVariantAnimation>(label);
            animation->setDuration(1000);
            animation->setEasingCurve(QEasingCurve::OutCubic);
            animation->setStartValue(0.0);
            animation->setEndValue(target);
            QObject::connect(animation, &QVariantAnimation::valueChanged, label, [label, prefix, suffix, decimals](const QVariant& value) {
                label->setText(prefix + QString::number(value.toDouble(), 'f', decimals) + suffix);
            });
            QObject::connect(animation, &QVariantAnimation::finished, label, [label, original]() { label->setText(original); });
            label->setText(prefix + QString::number(0.0, 'f', decimals) + suffix);
            animation->start(QAbstractAnimation::DeleteWhenStopped);
        }
    }
}

StatsPage::StatsPage(AppContext* contextValue, QWidget* parent) : PageBase(contextValue, parent) {
    content = makeScrollContent(this);
}

QString StatsPage::title() const {
    return ctx()->isAdmin() ? QString::fromUtf8("Аналитика барбершопа") : QString::fromUtf8("Моя статистика");
}

void StatsPage::refresh() {
    clearLayout(content);
    if (ctx()->isAdmin()) buildAdmin();
    else buildMaster();
    content->addStretch(1);
    animateCountUp(this);
}

void StatsPage::buildMaster() {
    MasterStatistics stats = calculateMasterStatistics(shop(), *ctx()->master());
    auto* first = makeQt<QHBoxLayout>();
    first->setSpacing(14);
    first->addWidget(makeStatCard(QString::fromUtf8("Выручка"), money(stats.revenue), QString(), true));
    first->addWidget(makeStatCard(QString::fromUtf8("Оплаченных визитов"), QString::number(stats.paymentsCount)));
    first->addWidget(makeStatCard(QString::fromUtf8("Средний чек"), money(stats.averageCheck)));
    first->addWidget(makeStatCard(QString::fromUtf8("Предстоящих"), QString::number(stats.upcoming)));
    content->addLayout(first);
    auto* second = makeQt<QHBoxLayout>();
    second->setSpacing(14);
    second->addWidget(makeStatCard(QString::fromUtf8("Пришли"), QString::number(stats.arrived)));
    second->addWidget(makeStatCard(QString::fromUtf8("Неявки"), QString::number(stats.noShow)));
    second->addWidget(makeStatCard(QString::fromUtf8("Отмены"), QString::number(stats.cancelled)));
    second->addWidget(makeStatCard(QString::fromUtf8("Уникальных клиентов"), QString::number(stats.uniqueClients)));
    content->addLayout(second);

    auto* third = makeQt<QHBoxLayout>();
    third->setSpacing(14);
    third->addWidget(makeStatCard(QString::fromUtf8("Рейтинг"),
        stats.reviewsCount == 0 ? QString::fromUtf8("—") : QString::number(stats.averageRating, 'f', 1),
        stats.reviewsCount == 0 ? QString::fromUtf8("оценок пока нет") : QString::fromUtf8("средняя оценка клиентов"), true));
    third->addWidget(makeStatCard(QString::fromUtf8("Отзывов"), QString::number(stats.reviewsCount)));
    third->addStretch(2);
    content->addLayout(third);

    const std::shared_ptr<Master> master = ctx()->master();
    auto* chartsRow = makeQt<QHBoxLayout>();
    chartsRow->setSpacing(14);
    QVBoxLayout* donutBox = nullptr;
    QFrame* donutCard = sectionCard(QString::fromUtf8("Мои записи по статусам"), &donutBox);
    donutBox->addWidget(makeQt<DonutWidget>(std::vector<DonutSlice>{
        { QString::fromUtf8("Предстоят"), stats.upcoming, QColor("#46c28e") },
        { statusText(AppointmentStatus::Arrived), stats.arrived, QColor("#55b2e6") },
        { statusText(AppointmentStatus::NoShow), stats.noShow, QColor("#ef6b70") },
        { statusText(AppointmentStatus::Cancelled), stats.cancelled, QColor("#7d7d86") } }, nullptr));
    chartsRow->addWidget(donutCard);
    content->addLayout(chartsRow);
    QVBoxLayout* heatBox = nullptr;
    QFrame* heatCard = sectionCard(QString::fromUtf8("Моя загрузка по дням недели и часам"), &heatBox);
    heatBox->addWidget(makeQt<HeatmapWidget>(loadByWeekdayHour(shop(), master.get()), nullptr));
    content->addWidget(heatCard);

    const std::vector<std::shared_ptr<Review>> reviews = shop().getMasterReviews(*master);
    QVBoxLayout* reviewsBox = nullptr;
    QFrame* reviewsCard = sectionCard(QString::fromUtf8("Последние отзывы"), &reviewsBox);
    if (reviews.empty()) reviewsBox->addWidget(makeLabel(QString::fromUtf8("Отзывов пока нет"), "muted"));
    for (std::size_t i = 0; i < reviews.size() && i < static_cast<std::size_t>(RECENT_REVIEWS_LIMIT); ++i) {
        reviewsBox->addWidget(makeReviewCard(reviews[i]));
    }
    if (reviews.size() > static_cast<std::size_t>(RECENT_REVIEWS_LIMIT)) {
        QPushButton* all = makeButton(QString::fromUtf8("Все отзывы (%1)").arg(reviews.size()), "ghost");
        connect(all, &QPushButton::clicked, this, [this, master]() {
            ReviewListDialog dialog(ctx(), master, this);
            dialog.exec();
        });
        reviewsBox->addWidget(all, 0, Qt::AlignLeft);
    }
    content->addWidget(reviewsCard);
}

void StatsPage::buildAdmin() {
    ShopStatistics stats = calculateStatistics(shop());

    auto* first = makeQt<QHBoxLayout>();
    first->setSpacing(14);
    first->addWidget(makeStatCard(QString::fromUtf8("Выручка"), money(stats.revenue), QString(), true));
    first->addWidget(makeStatCard(QString::fromUtf8("Платежей"), QString::number(stats.paymentsCount),
        QString::fromUtf8("от %1 до %2").arg(money(stats.smallestPayment), money(stats.largestPayment))));
    first->addWidget(makeStatCard(QString::fromUtf8("Средний чек"), money(stats.averageCheck)));
    first->addWidget(makeStatCard(QString::fromUtf8("Клиентов"), QString::number(stats.clients),
        QString::fromUtf8("новых %1 · обслужено %2 · заблокировано %3")
        .arg(stats.newClients).arg(stats.servedClients).arg(stats.bannedClients)));
    first->addWidget(makeStatCard(QString::fromUtf8("Отзывов"), QString::number(stats.reviewsCount),
        stats.reviewsCount == 0 ? QString::fromUtf8("оценок пока нет")
        : QString::fromUtf8("средняя оценка ★ %1").arg(stats.averageRating, 0, 'f', 1)));
    content->addLayout(first);

    auto* chartsRow = makeQt<QHBoxLayout>();
    chartsRow->setSpacing(14);
    QVBoxLayout* donutBox = nullptr;
    QFrame* donutCard = sectionCard(QString::fromUtf8("Записи по статусам"), &donutBox);
    donutBox->addWidget(makeQt<DonutWidget>(statusSlices(stats.pending, stats.confirmed, stats.arrived, stats.noShow,
        stats.cancelled), nullptr));
    QVBoxLayout* columnsBox = nullptr;
    QFrame* columnsCard = sectionCard(QString::fromUtf8("Выручка за 14 дней"), &columnsBox);
    columnsBox->addWidget(makeQt<ColumnChartWidget>(revenueLastDays(shop(), 14), nullptr));
    chartsRow->addWidget(donutCard, 5);
    chartsRow->addWidget(columnsCard, 6);
    content->addLayout(chartsRow);

    QVBoxLayout* heatBox = nullptr;
    QFrame* heatCard = sectionCard(QString::fromUtf8("Загрузка барбершопа по дням недели и часам"), &heatBox);
    heatBox->addWidget(makeLabel(QString::fromUtf8("Чем светлее ячейка, тем больше записей начинается в этот час."), "mutedSmall"));
    heatBox->addWidget(makeQt<HeatmapWidget>(loadByWeekdayHour(shop(), nullptr), nullptr));
    content->addWidget(heatCard);

    QVBoxLayout* revenueBox = nullptr;
    QFrame* revenueCard = sectionCard(QString::fromUtf8("Выручка по мастерам"), &revenueBox);
    double maxRevenue = 1.0;
    for (const auto& [name, revenue] : stats.revenueByMaster) maxRevenue = std::max(maxRevenue, revenue);
    for (const auto& [name, revenue] : stats.revenueByMaster) {
        revenueBox->addWidget(makeBarRow(qs(name), revenue, maxRevenue, money(revenue)));
    }
    if (stats.revenueByMaster.empty()) revenueBox->addWidget(makeLabel(QString::fromUtf8("Платежей пока нет"), "muted"));

    content->addWidget(revenueCard);

    QVBoxLayout* serviceBox = nullptr;
    QFrame* serviceCard = sectionCard(QString::fromUtf8("Визиты по услугам"), &serviceBox);
    int maxVisits = 1;
    for (const auto& [name, visits] : stats.visitsByService) maxVisits = std::max(maxVisits, visits);
    for (const auto& [name, visits] : stats.visitsByService) {
        serviceBox->addWidget(makeBarRow(qs(name), visits, maxVisits, QString::number(visits)));
    }
    if (stats.visitsByService.empty()) serviceBox->addWidget(makeLabel(QString::fromUtf8("Визитов пока нет"), "muted"));

    QVBoxLayout* levelBox = nullptr;
    QFrame* levelCard = sectionCard(QString::fromUtf8("Клиенты по уровням"), &levelBox);
    int maxLevel = 1;
    for (const auto& [level, count] : stats.clientsByLevel) maxLevel = std::max(maxLevel, count);
    for (const auto& [level, count] : stats.clientsByLevel) {
        levelBox->addWidget(makeBarRow(levelText(level), count, maxLevel, QString::number(count)));
    }

    auto* row2 = makeQt<QHBoxLayout>();
    row2->setSpacing(14);
    row2->addWidget(serviceCard);
    row2->addWidget(levelCard);
    content->addLayout(row2);

    QVBoxLayout* highlightBox = nullptr;
    QFrame* highlightCard = sectionCard(QString::fromUtf8("Лидеры"), &highlightBox);
    QString topService = stats.topService.empty() ? QString::fromUtf8("—")
        : qs(stats.topService) + QString::fromUtf8(" (%1 визитов)").arg(stats.topServiceVisits);
    QString topMaster = stats.topMaster.empty() ? QString::fromUtf8("—")
        : qs(stats.topMaster) + " (" + money(stats.topMasterRevenue) + ")";
    highlightBox->addWidget(makeLabel(QString::fromUtf8("Популярная услуга:  ") + topService));
    highlightBox->addWidget(makeLabel(QString::fromUtf8("Мастер с максимальной выручкой:  ") + topMaster));
    if (const std::shared_ptr<Master> bestRated = findMax(shop().getMasters()); bestRated && bestRated->getRating() > 0.0) {
        highlightBox->addWidget(makeLabel(QString::fromUtf8("Лучший рейтинг:  %1 (★ %2)")
            .arg(qs(bestRated->getName())).arg(bestRated->getRating(), 0, 'f', 1)));
    }
    if (const std::shared_ptr<Client> loyal = findMax(shop().getClients()); loyal) {
        highlightBox->addWidget(makeLabel(QString::fromUtf8("Самый частый клиент:  %1 (%2 визитов)")
            .arg(qs(loyal->getName())).arg(loyal->getVisitsCount())));
    }
    content->addWidget(highlightCard);

    QVBoxLayout* mastersBox = nullptr;
    QFrame* mastersCard = sectionCard(QString::fromUtf8("Показатели мастеров"), &mastersBox);
    QTableWidget* table = makeTable({ QString::fromUtf8("Мастер"), QString::fromUtf8("Выручка"),
        QString::fromUtf8("Платежей"), QString::fromUtf8("Ср. чек"), QString::fromUtf8("Пришли"),
        QString::fromUtf8("Неявки"), QString::fromUtf8("Отмены"), QString::fromUtf8("Предстоит"),
        QString::fromUtf8("Клиентов"), QString::fromUtf8("Рейтинг"), QString::fromUtf8("Отзывов") });
    table->setSelectionMode(QAbstractItemView::NoSelection);
    for (const auto& master : shop().getMasters()) {
        MasterStatistics item = calculateMasterStatistics(shop(), *master);
        int row = table->rowCount();
        table->insertRow(row);
        table->setItem(row, 0, makeItem(qs(master->getName())));
        table->setItem(row, 1, makeItem(money(item.revenue)));
        table->setItem(row, 2, makeItem(QString::number(item.paymentsCount)));
        table->setItem(row, 3, makeItem(money(item.averageCheck)));
        table->setItem(row, 4, makeItem(QString::number(item.arrived)));
        table->setItem(row, 5, makeItem(QString::number(item.noShow)));
        table->setItem(row, 6, makeItem(QString::number(item.cancelled)));
        table->setItem(row, 7, makeItem(QString::number(item.upcoming)));
        table->setItem(row, 8, makeItem(QString::number(item.uniqueClients)));
        table->setItem(row, 9, makeItem(item.reviewsCount == 0 ? QString::fromUtf8("—")
            : QString::number(item.averageRating, 'f', 1)));
        table->setItem(row, 10, makeItem(QString::number(item.reviewsCount)));
    }
    fitTableHeight(table);
    mastersBox->addWidget(table);
    content->addWidget(mastersCard);

    QVBoxLayout* eventsBox = nullptr;
    QFrame* eventsCard = sectionCard(QString::fromUtf8("Последние события"), &eventsBox);
    const std::deque<std::string>& events = shop().getRecentEvents();
    int shown = 0;
    for (int i = static_cast<int>(events.size()) - 1; i >= 0 && shown < 12; --i, ++shown) {
        QLabel* line = makeLabel(qs(events[i]), "noteLine");
        line->setWordWrap(true);
        eventsBox->addWidget(line);
    }
    if (events.empty()) eventsBox->addWidget(makeLabel(QString::fromUtf8("Событий пока нет"), "muted"));
    content->addWidget(eventsCard);
}
