#include "ProfilePage.h"
#include "QtOwnership.h"
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>
#include "ReviewDialogs.h"
#include "UiUtils.h"
#include "config.h"

ProfilePage::ProfilePage(AppContext* contextValue, QWidget* parent)
    : PageBase(contextValue, parent), progress(makeQt<QProgressBar>()) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 20, 20, 20);
    auto* scroll = makeQt<QScrollArea>();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outer->addWidget(scroll);
    auto* inner = makeQt<QWidget>();
    scroll->setWidget(inner);
    auto* root = new QVBoxLayout(inner);
    root->setContentsMargins(0, 0, 8, 0);
    root->setSpacing(16);

    bannerLabel = makeLabel(QString::fromUtf8("Онлайн-запись для вашего аккаунта недоступна. Обратитесь к администратору барбершопа."),
        "dangerBanner");
    bannerLabel->setWordWrap(true);
    root->addWidget(bannerLabel);

    QFrame* card = makeCard();
    auto* head = new QHBoxLayout(card);
    head->setContentsMargins(24, 22, 24, 22);
    head->setSpacing(18);
    avatar = makeLabel(QString(), "avatarBig");
    avatar->setFixedSize(60, 60);
    avatar->setAlignment(Qt::AlignCenter);
    head->addWidget(avatar);
    auto* names = makeQt<QVBoxLayout>();
    names->setSpacing(4);
    nameLabel = makeLabel(QString(), "bigName");
    phoneLabel = makeLabel(QString(), "muted");
    names->addWidget(nameLabel);
    names->addWidget(phoneLabel);
    head->addLayout(names, 1);
    levelBadge = makeBadge(QString(), "regular");
    head->addWidget(levelBadge, 0, Qt::AlignTop);
    root->addWidget(card);

    auto* stats = makeQt<QHBoxLayout>();
    stats->setSpacing(14);
    stats->addWidget(makeStatCard(QString::fromUtf8("Визитов"), "0", QString(), false, &visitsValue));
    stats->addWidget(makeStatCard(QString::fromUtf8("Потрачено"), "0", QString(), false, &spentValue));
    stats->addWidget(makeStatCard(QString::fromUtf8("Ваша скидка"), "0%", QString(), true, &discountValue));
    root->addLayout(stats);

    QFrame* loyalty = makeCard();
    auto* loyaltyBox = new QVBoxLayout(loyalty);
    loyaltyBox->setContentsMargins(24, 20, 24, 20);
    loyaltyBox->setSpacing(10);
    loyaltyBox->addWidget(makeLabel(QString::fromUtf8("Программа лояльности"), "sectionTitle"));
    progressText = makeLabel(QString(), "muted");
    progressText->setWordWrap(true);
    loyaltyBox->addWidget(progressText);
    progress->setRange(0, 100);
    progress->setTextVisible(false);
    loyaltyBox->addWidget(progress);
    loyaltyBox->addWidget(makeLabel(QString::fromUtf8("Бронза: %1 визитов, скидка %2%  ·  Серебро: %3 визитов, скидка %4%  ·  Золото: %5 визитов, скидка %6%")
        .arg(BRONZE_VISITS).arg(BRONZE_DISCOUNT).arg(SILVER_VISITS).arg(SILVER_DISCOUNT).arg(GOLD_VISITS)
        .arg(GOLD_DISCOUNT), "mutedSmall"));
    root->addWidget(loyalty);

    root->addWidget(makeLabel(QString::fromUtf8("История визитов"), "sectionTitle"));
    history = makeTable({ QString::fromUtf8("Дата"), QString::fromUtf8("Время"), QString::fromUtf8("Мастер"),
        QString::fromUtf8("Услуга"), QString::fromUtf8("Цена"), QString::fromUtf8("Статус"), QString::fromUtf8("Оценка") });
    history->setSelectionMode(QAbstractItemView::NoSelection);
    fixColumn(history, 5, 150);
    fixColumn(history, 6, 150);
    root->addWidget(history);
    root->addStretch(1);
}

QString ProfilePage::title() const { return QString::fromUtf8("Мой профиль"); }

void ProfilePage::refresh() {
    std::shared_ptr<Client> me = ctx()->client();
    if (!me) return;
    avatar->setText(initials(me->getName()));
    nameLabel->setText(qs(me->getName()));
    phoneLabel->setText(qs(me->getPhone()));

    bool banned = me->isBanned();
    bannerLabel->setVisible(banned);
    int visits = me->getVisitsCount();
    if (banned) {
        setBadge(levelBadge, QString::fromUtf8("Ограничен"), "banned");
    }
    else if (visits >= GOLD_VISITS) {
        setBadge(levelBadge, QString::fromUtf8("Золото"), "gold");
    }
    else if (visits >= SILVER_VISITS) {
        setBadge(levelBadge, QString::fromUtf8("Серебро"), "silver");
    }
    else if (visits >= BRONZE_VISITS) {
        setBadge(levelBadge, QString::fromUtf8("Бронза"), "bronze");
    }
    else if (visits == 0) {
        setBadge(levelBadge, QString::fromUtf8("Новый клиент"), "new");
    }
    else {
        setBadge(levelBadge, QString::fromUtf8("Постоянный клиент"), "regular");
    }

    visitsValue->setText(QString::number(visits));
    spentValue->setText(money(me->getTotalSpent()));
    discountValue->setText(QString("%1%").arg(me->getDiscountPercent()));

    int next = 0;
    if (visits < BRONZE_VISITS) next = BRONZE_VISITS;
    else if (visits < SILVER_VISITS) next = SILVER_VISITS;
    else if (visits < GOLD_VISITS) next = GOLD_VISITS;
    if (next == 0) {
        progressText->setText(QString::fromUtf8("Вы достигли максимального уровня. Спасибо, что с нами!"));
        progress->setValue(100);
    }
    else {
        progressText->setText(QString::fromUtf8("До следующего уровня осталось визитов: %1 (цель — %2).")
            .arg(next - visits).arg(next));
        progress->setValue(visits * 100 / next);
    }

    fillClientHistory(history, shop(), me, [this](const std::shared_ptr<Appointment>& appointment) {
        ReviewDialog dialog(ctx(), appointment, this);
        if (dialog.exec() == QDialog::Accepted) emit dataChanged();
    });
}
