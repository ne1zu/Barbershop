#include "StatsPage.h"
#include "QtOwnership.h"
#include <algorithm>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include "ReviewDialogs.h"
#include "UiUtils.h"
#include "config.h"
#include "collection.h"
#include "statistics.h"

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

StatsPage::StatsPage(AppContext* contextValue, QWidget* parent) : PageBase(contextValue, parent) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 20, 20, 20);
    auto* scroll = makeQt<QScrollArea>();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outer->addWidget(scroll);
    auto* inner = makeQt<QWidget>();
    scroll->setWidget(inner);
    content = new QVBoxLayout(inner);
    content->setContentsMargins(0, 0, 8, 0);
    content->setSpacing(16);
}

QString StatsPage::title() const {
    return ctx()->isAdmin() ? QString::fromUtf8("Аналитика барбершопа") : QString::fromUtf8("Моя статистика");
}

void StatsPage::refresh() {
    clearLayout(content);
    if (ctx()->isAdmin()) buildAdmin();
    else buildMaster();
    content->addStretch(1);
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

    QVBoxLayout* statusBox = nullptr;
    QFrame* statusCard = sectionCard(QString::fromUtf8("Записи по статусам"), &statusBox);
    int top = std::max({ stats.pending, stats.confirmed, stats.arrived, stats.noShow, stats.cancelled, 1 });
    statusBox->addWidget(makeBarRow(statusText(AppointmentStatus::Pending), stats.pending, top, QString::number(stats.pending)));
    statusBox->addWidget(makeBarRow(statusText(AppointmentStatus::Confirmed), stats.confirmed, top, QString::number(stats.confirmed)));
    statusBox->addWidget(makeBarRow(statusText(AppointmentStatus::Arrived), stats.arrived, top, QString::number(stats.arrived)));
    statusBox->addWidget(makeBarRow(statusText(AppointmentStatus::NoShow), stats.noShow, top, QString::number(stats.noShow)));
    statusBox->addWidget(makeBarRow(statusText(AppointmentStatus::Cancelled), stats.cancelled, top, QString::number(stats.cancelled)));

    QVBoxLayout* revenueBox = nullptr;
    QFrame* revenueCard = sectionCard(QString::fromUtf8("Выручка по мастерам"), &revenueBox);
    double maxRevenue = 1.0;
    for (const auto& [name, revenue] : stats.revenueByMaster) maxRevenue = std::max(maxRevenue, revenue);
    for (const auto& [name, revenue] : stats.revenueByMaster) {
        revenueBox->addWidget(makeBarRow(qs(name), revenue, maxRevenue, money(revenue)));
    }
    if (stats.revenueByMaster.empty()) revenueBox->addWidget(makeLabel(QString::fromUtf8("Платежей пока нет"), "muted"));

    auto* row1 = makeQt<QHBoxLayout>();
    row1->setSpacing(14);
    row1->addWidget(statusCard);
    row1->addWidget(revenueCard);
    content->addLayout(row1);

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
