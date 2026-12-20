#include "ui/pages/ClientsPage.h"
#include "ui/app/QtOwnership.h"
#include <format>
#include <array>
#include <optional>
#include <set>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QSizePolicy>
#include <QTableWidget>
#include <QVBoxLayout>
#include "ui/widgets/BookingPanel.h"
#include "ui/dialogs/EntityDialogs.h"
#include "ui/utils/UiUtils.h"
#include "common/config.h"

namespace {
    struct VisitsChange {
        int visits;
        std::string reason;
    };

    // Один диалог вместо двух: новое число и причина. «Применить» доступно только при реальном изменении и причине.
    std::optional<VisitsChange> askVisitsChange(QWidget* parent, const Client& client) {
        QDialog dialog(parent);
        dialog.setWindowTitle(QString::fromUtf8("Изменение числа визитов"));
        dialog.setMinimumWidth(460);
        auto* root = new QVBoxLayout(&dialog);
        root->setContentsMargins(26, 24, 26, 22);
        root->setSpacing(12);
        root->addWidget(makeLabel(QString::fromUtf8("Число визитов"), "loginTitle"));
        QLabel* hint = makeLabel(QString::fromUtf8("Клиент: %1. Число визитов определяет уровень и скидку, "
            "поэтому изменение фиксируется в заметках клиента и в журнале.").arg(qs(client.getName())), "muted");
        hint->setWordWrap(true);
        root->addWidget(hint);

        auto* visitsEdit = makeQt<QSpinBox>();
        visitsEdit->setRange(0, MAX_MANUAL_VISITS);
        visitsEdit->setValue(client.getVisitsCount());
        auto* reasonEdit = makeQt<QLineEdit>();
        reasonEdit->setMaxLength(120);
        reasonEdit->setPlaceholderText(QString::fromUtf8("Причина, например «перенос из старой базы»"));
        root->addWidget(makeLabel(QString::fromUtf8("НОВОЕ ЧИСЛО ВИЗИТОВ"), "fieldLabel"));
        root->addWidget(visitsEdit);
        root->addWidget(makeLabel(QString::fromUtf8("ПРИЧИНА (ОБЯЗАТЕЛЬНО)"), "fieldLabel"));
        root->addWidget(reasonEdit);

        auto* buttons = makeQt<QDialogButtonBox>();
        QPushButton* ok = makeButton(QString::fromUtf8("Далее"), "primary");
        QPushButton* cancel = makeButton(QString::fromUtf8("Отмена"), "ghost");
        buttons->addButton(ok, QDialogButtonBox::AcceptRole);
        buttons->addButton(cancel, QDialogButtonBox::RejectRole);
        root->addWidget(buttons);
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

        const auto refreshOk = [ok, visitsEdit, reasonEdit, &client]() {
            ok->setEnabled(visitsEdit->value() != client.getVisitsCount()
                && reasonEdit->text().trimmed().length() >= MIN_VISITS_REASON_LENGTH);
        };
        QObject::connect(visitsEdit, &QSpinBox::valueChanged, &dialog, refreshOk);
        QObject::connect(reasonEdit, &QLineEdit::textChanged, &dialog, refreshOk);
        refreshOk();

        if (dialog.exec() != QDialog::Accepted) return std::nullopt;
        return VisitsChange{ visitsEdit->value(), ss(reasonEdit->text().trimmed()) };
    }
}

ClientsPage::ClientsPage(AppContext* contextValue, QWidget* parent)
    : PageBase(contextValue, parent), searchEdit(makeQt<QLineEdit>()), filterCombo(makeQt<QComboBox>()) {
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(28, 20, 28, 24);
    root->setSpacing(18);

    auto* left = makeQt<QVBoxLayout>();
    left->setSpacing(10);
    searchEdit->setPlaceholderText(QString::fromUtf8("Поиск по имени или телефону"));
    searchEdit->setClearButtonEnabled(true);
    left->addWidget(searchEdit);
    if (ctx()->isMaster()) filterCombo->addItem(QString::fromUtf8("Мои клиенты"), 3);
    filterCombo->addItem(QString::fromUtf8("Все клиенты"), 0);
    filterCombo->addItem(QString::fromUtf8("Только активные"), 1);
    filterCombo->addItem(QString::fromUtf8("Только заблокированные"), 2);
    left->addWidget(filterCombo);
    countLabel = makeLabel(QString(), "mutedSmall");
    left->addWidget(countLabel);
    list = makeQt<QListWidget>();
    left->addWidget(list, 1);
    QPushButton* newClient = makeButton(QString::fromUtf8("+ Новый клиент"), "primary");
    left->addWidget(newClient);
    auto* leftHost = makeQt<QWidget>();
    leftHost->setLayout(left);
    leftHost->setFixedWidth(320);
    root->addWidget(leftHost);

    auto* scroll = makeQt<QScrollArea>();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    root->addWidget(scroll, 1);
    auto* inner = makeQt<QWidget>();
    scroll->setWidget(inner);
    auto* rightOuter = new QVBoxLayout(inner);
    rightOuter->setContentsMargins(0, 0, 8, 0);

    emptyLabel = makeLabel(QString::fromUtf8("Выберите клиента в списке слева"), "emptyState");
    emptyLabel->setAlignment(Qt::AlignCenter);
    rightOuter->addWidget(emptyLabel, 1);

    detailsHost = makeQt<QWidget>();
    auto* right = new QVBoxLayout(detailsHost);
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(14);
    rightOuter->addWidget(detailsHost);
    rightOuter->addStretch(1);

    QFrame* head = makeCard();
    auto* headLayout = new QHBoxLayout(head);
    headLayout->setContentsMargins(22, 18, 22, 18);
    headLayout->setSpacing(16);
    avatar = makeLabel(QString(), "avatarBig");
    avatar->setFixedSize(60, 60);
    avatar->setAlignment(Qt::AlignCenter);
    headLayout->addWidget(avatar);
    auto* names = makeQt<QVBoxLayout>();
    names->setSpacing(4);
    nameLabel = makeLabel(QString(), "bigName");
    phoneLabel = makeLabel(QString(), "muted");
    names->addWidget(nameLabel);
    names->addWidget(phoneLabel);
    headLayout->addLayout(names, 1);
    levelBadge = makeBadge(QString(), "regular");
    bannedBadge = makeBadge(QString::fromUtf8("Заблокирован"), "banned");
    headLayout->addWidget(levelBadge);
    headLayout->addWidget(bannedBadge);
    QPushButton* book = makeButton(QString::fromUtf8("Новая запись"), "primary");
    actionsButton = makeButton(QString::fromUtf8("Действия  ▾"), "ghost");
    actionsButton->setMinimumWidth(130);
    auto* menu = new QMenu(actionsButton);
    banAction = menu->addAction(QString::fromUtf8("Заблокировать клиента…"));
    unbanAction = menu->addAction(QString::fromUtf8("Разблокировать клиента"));
    visitsAction = menu->addAction(QString::fromUtf8("Изменить число визитов…"));
    unbanAction->setVisible(false);
    visitsAction->setVisible(ctx()->isOwner());
    actionsButton->setMenu(menu);
    headLayout->addWidget(actionsButton);
    headLayout->addWidget(book);
    right->addWidget(head);

    auto* stats = makeQt<QHBoxLayout>();
    stats->setSpacing(12);
    stats->addWidget(makeStatCard(QString::fromUtf8("Визитов"), "0", QString(), false, &visitsValue));
    stats->addWidget(makeStatCard(QString::fromUtf8("Потрачено"), "0", QString(), false, &spentValue));
    stats->addWidget(makeStatCard(QString::fromUtf8("Неявок"), "0", QString(), false, &noShowValue));
    stats->addWidget(makeStatCard(QString::fromUtf8("Отмен"), "0", QString(), false, &cancelValue));
    stats->addWidget(makeStatCard(QString::fromUtf8("Скидка"), "0%", QString(), true, &discountValue));
    right->addLayout(stats);

    banInfo = makeLabel(QString(), "banLine");
    banInfo->setWordWrap(true);
    banInfo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    right->addWidget(banInfo);

    auto* middle = makeQt<QHBoxLayout>();
    middle->setSpacing(12);

    QFrame* notesCard = makeCard();
    auto* notesBox = new QVBoxLayout(notesCard);
    notesBox->setContentsMargins(18, 14, 18, 14);
    notesBox->setSpacing(8);
    notesTitle = makeLabel(QString::fromUtf8("Приватные заметки"), "sectionTitle");
    notesBox->addWidget(notesTitle);
    notesBox->addWidget(makeLabel(QString::fromUtf8("Видны только персоналу, клиент их не видит."), "mutedSmall"));
    notesList = makeQt<QListWidget>();
    notesList->setObjectName("compactList");
    notesList->setFixedHeight(104);
    notesList->setSelectionMode(QAbstractItemView::NoSelection);
    notesList->setWordWrap(true);
    notesList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    notesList->setTextElideMode(Qt::ElideNone);
    notesBox->addWidget(notesList);
    auto* noteRow = makeQt<QHBoxLayout>();
    noteRow->setSpacing(8);
    noteEdit = makeQt<QLineEdit>();
    noteEdit->setPlaceholderText(QString::fromUtf8("Новая заметка о клиенте"));
    QPushButton* addNote = makeButton(QString::fromUtf8("Добавить"), "primary");
    noteRow->addWidget(noteEdit, 1);
    noteRow->addWidget(addNote);
    notesBox->addLayout(noteRow);
    middle->addWidget(notesCard, 1);

    QFrame* loyaltyCard = makeCard();
    loyaltyLayout = new QVBoxLayout(loyaltyCard);
    loyaltyLayout->setContentsMargins(18, 14, 18, 14);
    loyaltyLayout->setSpacing(6);
    middle->addWidget(loyaltyCard, 1);
    right->addLayout(middle);

    right->addWidget(makeLabel(QString::fromUtf8("История визитов"), "sectionTitle"));
    history = makeTable({ QString::fromUtf8("Дата"), QString::fromUtf8("Время"), QString::fromUtf8("Мастер"),
        QString::fromUtf8("Услуга"), QString::fromUtf8("Цена"), QString::fromUtf8("Статус"), QString::fromUtf8("Оценка") });
    history->setSelectionMode(QAbstractItemView::NoSelection);
    fixColumn(history, 1, 130);
    fixColumn(history, 5, 150);
    fixColumn(history, 6, 150);
    right->addWidget(history);

    connect(searchEdit, &QLineEdit::textChanged, this, &ClientsPage::onSearchChanged);
    connect(list, &QListWidget::currentRowChanged, this, &ClientsPage::onSelectionChanged);
    connect(newClient, &QPushButton::clicked, this, &ClientsPage::onNewClient);
    connect(addNote, &QPushButton::clicked, this, &ClientsPage::onAddNote);
    connect(noteEdit, &QLineEdit::returnPressed, this, &ClientsPage::onAddNote);
    connect(filterCombo, &QComboBox::currentIndexChanged, this, &ClientsPage::onSearchChanged);
    connect(banAction, &QAction::triggered, this, &ClientsPage::onBan);
    connect(unbanAction, &QAction::triggered, this, &ClientsPage::onUnban);
    connect(visitsAction, &QAction::triggered, this, &ClientsPage::onEditVisits);
    connect(book, &QPushButton::clicked, this, &ClientsPage::onBook);
    showDetails();
}

QString ClientsPage::title() const { return QString::fromUtf8("Клиенты"); }

std::shared_ptr<Client> ClientsPage::selected() const {
    const QListWidgetItem* item = list->currentItem();
    if (item == nullptr) return nullptr;
    return findClientById(ctx()->shop(), item->data(Qt::UserRole).toInt());
}

void ClientsPage::refresh() {
    fillList();
    showDetails();
}

namespace {
    std::set<int> clientIdsOfMaster(const Barbershop& shop, const Master* master) {
        std::set<int> result;
        for (const auto& appointment : shop.getAppointments()) {
            if (appointment->getMaster().get() == master) result.insert(appointment->getClient()->getId());
        }
        return result;
    }

    bool matchesMode(const Client& client, int mode, const std::set<int>& mine) {
        if (mode == 3) return mine.contains(client.getId());
        if (mode == 1) return !client.isBanned();
        if (mode == 2) return client.isBanned();
        return true;
    }

    bool matchesSearch(const QString& name, const QString& phone, const QString& filter) {
        return filter.isEmpty() || name.contains(filter, Qt::CaseInsensitive) || phone.contains(filter);
    }
}

void ClientsPage::fillList() {
    loading = true;
    int keep = -1;
    if (const std::shared_ptr<Client> previous = selected(); previous) keep = previous->getId();
    list->clear();
    QString filter = searchEdit->text().trimmed();
    int restore = -1;
    int mode = filterCombo->currentData().toInt();
    int total = shop().getClients().getCount();
    std::set<int> myClientIds;
    if (mode == 3 && ctx()->isMaster()) myClientIds = clientIdsOfMaster(shop(), ctx()->master().get());
    for (const auto& client : shop().getClients()) {
        if (!matchesMode(*client, mode, myClientIds)) continue;
        QString name = qs(client->getName());
        QString phone = qs(client->getPhone());
        if (!matchesSearch(name, phone, filter)) continue;
        QString text = name + "\n" + phone;
        if (client->isBanned()) text += QString::fromUtf8("  ·  заблокирован");
        auto* item = makeQt<QListWidgetItem>(text);
        item->setData(Qt::UserRole, client->getId());
        list->addItem(item);
        if (client->getId() == keep) restore = list->count() - 1;
    }
    if (restore >= 0) list->setCurrentRow(restore);
    countLabel->setText(QString::fromUtf8("Показано %1 из %2").arg(list->count()).arg(total));
    loading = false;
}

void ClientsPage::onSearchChanged() {
    fillList();
    showDetails();
}

void ClientsPage::onSelectionChanged() {
    if (!loading) showDetails();
}

void ClientsPage::showDetails() {
    std::shared_ptr<Client> client = selected();
    detailsHost->setVisible(client != nullptr);
    emptyLabel->setVisible(client == nullptr);
    if (!client) return;

    avatar->setText(initials(client->getName()));
    nameLabel->setText(qs(client->getName()));
    phoneLabel->setText(qs(client->getPhone()));
    int visits = client->getVisitsCount();
    setBadge(levelBadge, levelText(client->classify()), levelKind(client->classify()));
    bannedBadge->setVisible(false);
    visitsValue->setText(QString::number(visits));
    spentValue->setText(money(client->getTotalSpent()));
    noShowValue->setText(QString::number(client->getNoShowCount()));
    cancelValue->setText(QString::number(client->getCancelCount()));
    discountValue->setText(QString("%1%").arg(client->getDiscountPercent()));

    banInfo->setVisible(client->isBanned());
    if (client->isBanned()) banInfo->setText(QString::fromUtf8("Заблокирован. Причина: ") + qs(client->getBanReason()));
    banAction->setVisible(!client->isBanned());
    unbanAction->setVisible(client->isBanned());
    unbanAction->setEnabled(ctx()->isAdmin());
    unbanAction->setToolTip(QString::fromUtf8("Разблокировать клиента может только администратор"));

    notesList->clear();
    const std::vector<std::string>& notes = client->getNotes();
    notesTitle->setText(QString::fromUtf8("Приватные заметки (%1)").arg(notes.size()));
    if (notes.empty()) {
        auto* empty = makeQt<QListWidgetItem>(QString::fromUtf8("Заметок пока нет"));
        empty->setFlags(Qt::NoItemFlags);
        notesList->addItem(empty);
    }
    for (int i = static_cast<int>(notes.size()) - 1; i >= 0; --i) notesList->addItem(qs(notes[i]));
    fillLoyalty(*client);

    fillClientHistory(history, shop(), client);
}

void ClientsPage::fillLoyalty(const Client& client) {
    clearLayout(loyaltyLayout);
    loyaltyLayout->addWidget(makeLabel(QString::fromUtf8("Программа лояльности"), "sectionTitle"));
    int visits = client.getVisitsCount();

    struct Step { const char* title; int from; int discount; };
    const std::array<Step, 4> steps = {{
        { "Новый и постоянный клиент", 0, 0 },
        { "Бронза", BRONZE_VISITS, BRONZE_DISCOUNT },
        { "Серебро", SILVER_VISITS, SILVER_DISCOUNT },
        { "Золото", GOLD_VISITS, GOLD_DISCOUNT }
    }};
    int current = 0;
    for (int i = 0; i < 4; ++i) {
        if (visits >= steps[i].from) current = i;
    }
    for (int i = 0; i < 4; ++i) {
        QString line = QString::fromUtf8("%1  ·  от %2 визитов  ·  скидка %3%")
            .arg(QString::fromUtf8(steps[i].title)).arg(steps[i].from).arg(steps[i].discount);
        if (i == 0) line = QString::fromUtf8("Начальный уровень  ·  скидки нет");
        QLabel* row = makeLabel((i == current ? QString::fromUtf8("●  ") : QString::fromUtf8("○  ")) + line,
            i == current ? "ladderActive" : "ladderRow");
        loyaltyLayout->addWidget(row);
    }
    if (current < 3) {
        int need = steps[current + 1].from;
        loyaltyLayout->addWidget(makeBarRow(QString::fromUtf8("До уровня «%1»").arg(QString::fromUtf8(steps[current + 1].title)),
            visits, need, QString::fromUtf8("%1 из %2").arg(visits).arg(need)));
    }
    else {
        loyaltyLayout->addWidget(makeLabel(QString::fromUtf8("Достигнут максимальный уровень."), "mutedSmall"));
    }
    double example = 30.0;
    QLabel* rule = makeLabel(QString::fromUtf8(
        "Скидка зависит только от числа оплаченных визитов. К оплате = цена × (100 − скидка) / 100. "
        "Пример: услуга %1 при скидке %2% стоит %3.")
        .arg(money(example)).arg(client.getDiscountPercent()).arg(money(example * client.getPriceFactor())), "mutedSmall");
    rule->setWordWrap(true);
    loyaltyLayout->addWidget(rule);
}

void ClientsPage::onNewClient() {
    ClientDialog dialog(shop(), this);
    if (dialog.exec() != QDialog::Accepted) return;
    searchEdit->clear();
    fillList();
    std::shared_ptr<Client> created = dialog.createdClient();
    for (int i = 0; created && i < list->count(); ++i) {
        if (list->item(i)->data(Qt::UserRole).toInt() == created->getId()) list->setCurrentRow(i);
    }
    emit dataChanged();
    showDetails();
}

void ClientsPage::onAddNote() {
    std::shared_ptr<Client> client = selected();
    if (!client) return;
    try {
        shop().addClientNote(client, ss(noteEdit->text().trimmed()), ctx()->user());
        noteEdit->clear();
        emit dataChanged();
        showDetails();
    }
    catch (const BarbershopException&) {
        showError(this, shop());
    }
}

void ClientsPage::onBan() {
    std::shared_ptr<Client> client = selected();
    if (!client) return;
    bool ok = false;
    QString reason = QInputDialog::getText(this, QString::fromUtf8("Блокировка клиента"),
        QString::fromUtf8("Причина блокировки (её увидит только персонал):"), QLineEdit::Normal, QString(), &ok);
    if (!ok) return;
    if (!askConfirm(this, QString::fromUtf8("Блокировка клиента"),
        QString::fromUtf8("Вы точно хотите заблокировать клиента «%1»? Он не сможет записываться.")
            .arg(qs(client->getName())), QString::fromUtf8("Да, заблокировать"))) {
        return;
    }
    try {
        shop().banClient(client, ss(reason.trimmed()), ctx()->user());
        emit dataChanged();
        fillList();
        showDetails();
    }
    catch (const BarbershopException&) {
        showError(this, shop());
    }
}

void ClientsPage::onUnban() {
    std::shared_ptr<Client> client = selected();
    if (!client) return;
    if (!askConfirm(this, QString::fromUtf8("Разблокировка клиента"),
        QString::fromUtf8("Вы точно хотите разблокировать клиента «%1»?").arg(qs(client->getName())),
        QString::fromUtf8("Да, разблокировать"))) {
        return;
    }
    try {
        shop().unbanClient(client, ctx()->user());
        emit dataChanged();
        fillList();
        showDetails();
    }
    catch (const BarbershopException&) {
        showError(this, shop());
    }
}

void ClientsPage::onEditVisits() {
    std::shared_ptr<Client> client = selected();
    if (!client || !ctx()->isOwner()) return;
    const std::optional<VisitsChange> change = askVisitsChange(this, *client);
    if (!change) return;

    Client preview(*client);
    preview.setVisitsCount(change->visits);
    if (!askConfirm(this, QString::fromUtf8("Изменение числа визитов"),
        QString::fromUtf8("Изменить число визитов клиента «%1» с %2 на %3?\nСкидка изменится с %4% на %5%.\n"
            "Причина: %6")
            .arg(qs(client->getName())).arg(client->getVisitsCount()).arg(change->visits)
            .arg(client->getDiscountPercent()).arg(preview.getDiscountPercent()).arg(qs(change->reason)),
        QString::fromUtf8("Да, изменить"))) {
        return;
    }
    try {
        shop().changeClientVisits(client, change->visits, change->reason, ctx()->user());
        emit dataChanged();
        showDetails();
    }
    catch (const BarbershopException&) {
        showError(this, shop());
    }
}

void ClientsPage::onBook() {
    std::shared_ptr<Client> client = selected();
    if (!client) return;
    NewBookingDialog dialog(ctx(), this);
    dialog.presetClient(client);
    if (dialog.exec() == QDialog::Accepted) {
        emit dataChanged();
        showDetails();
    }
}
