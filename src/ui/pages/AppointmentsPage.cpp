#include "ui/pages/AppointmentsPage.h"
#include "ui/app/QtOwnership.h"
#include <array>
#include <QComboBox>
#include <QDateEdit>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include "ui/controllers/AppointmentActions.h"
#include "ui/utils/UiUtils.h"

AppointmentsPage::AppointmentsPage(AppContext* contextValue, QWidget* parent)
    : PageBase(contextValue, parent), modeCombo(makeQt<QComboBox>()), masterCombo(makeQt<QComboBox>()),
        sortCombo(makeQt<QComboBox>()) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 20, 28, 24);
    root->setSpacing(14);

    auto* filters = makeQt<QHBoxLayout>();
    filters->setSpacing(10);
    modeCombo->addItem(QString::fromUtf8("Активные записи"), 0);
    modeCombo->addItem(QString::fromUtf8("Все записи"), 1);
    modeCombo->addItem(QString::fromUtf8("На выбранную дату"), 2);
    dateEdit = makeQt<QDateEdit>(QDate::currentDate());
    dateEdit->setCalendarPopup(true);
    dateEdit->setDisplayFormat("dd.MM.yyyy");
    dateEdit->setEnabled(false);
    dateEdit->setMinimumWidth(150);
    masterCombo->setMinimumWidth(220);
    filters->addWidget(modeCombo);
    filters->addWidget(dateEdit);
    filters->addWidget(masterCombo);
    sortCombo->setMinimumWidth(260);
    addSortItems(sortCombo);
    filters->addWidget(sortCombo);
    filters->addStretch(1);
    allMastersButton = makeButton(QString::fromUtf8("Показать всех мастеров"), "ghost");
    filters->addWidget(allMastersButton);
    masterCombo->setVisible(!ctx()->isMaster());
    allMastersButton->setVisible(ctx()->isMaster());
    root->addLayout(filters);

    table = makeTable({ "№", QString::fromUtf8("Дата"), QString::fromUtf8("Время"), QString::fromUtf8("Создана"), QString::fromUtf8("Клиент"),
        QString::fromUtf8("Мастер"), QString::fromUtf8("Услуга"), QString::fromUtf8("Цена"),
        QString::fromUtf8("Статус"), QString::fromUtf8("Оплата") });
    const std::array<int, 7> compactColumns = { 0, 1, 2, 3, 7, 8, 9 };
    for (int column : compactColumns) {
        table->horizontalHeader()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    }
    useBadgeColumn(table, 8);
    useBadgeColumn(table, 9);
    root->addWidget(table, 1);

    auto* buttons = makeQt<QHBoxLayout>();
    buttons->setSpacing(8);
    confirmButton = makeButton(QString::fromUtf8("Подтвердить"), "success");
    arrivedButton = makeButton(QString::fromUtf8("Пришёл"), "success");
    noShowButton = makeButton(QString::fromUtf8("Неявка"), "danger");
    rescheduleButton = makeButton(QString::fromUtf8("Перенести"), "ghost");
    cancelButton = makeButton(QString::fromUtf8("Отменить"), "danger");
    payButton = makeButton(QString::fromUtf8("Оплатить"), "primary");
    removeButton = makeButton(QString::fromUtf8("Удалить"), "ghost");
    buttons->addWidget(confirmButton);
    buttons->addWidget(arrivedButton);
    buttons->addWidget(noShowButton);
    buttons->addWidget(rescheduleButton);
    buttons->addWidget(cancelButton);
    buttons->addStretch(1);
    buttons->addWidget(payButton);
    buttons->addWidget(removeButton);
    root->addLayout(buttons);

    connect(modeCombo, &QComboBox::currentIndexChanged, this, &AppointmentsPage::onFilterChanged);
    connect(dateEdit, &QDateEdit::dateChanged, this, &AppointmentsPage::onFilterChanged);
    connect(masterCombo, &QComboBox::currentIndexChanged, this, &AppointmentsPage::onFilterChanged);
    connect(sortCombo, &QComboBox::currentIndexChanged, this, &AppointmentsPage::onFilterChanged);
    connect(allMastersButton, &QPushButton::clicked, this, &AppointmentsPage::onToggleMasters);
    connect(table, &QTableWidget::itemSelectionChanged, this, &AppointmentsPage::onSelectionChanged);
    connect(confirmButton, &QPushButton::clicked, this, &AppointmentsPage::onConfirm);
    connect(arrivedButton, &QPushButton::clicked, this, &AppointmentsPage::onArrived);
    connect(noShowButton, &QPushButton::clicked, this, &AppointmentsPage::onNoShow);
    connect(rescheduleButton, &QPushButton::clicked, this, &AppointmentsPage::onReschedule);
    connect(cancelButton, &QPushButton::clicked, this, &AppointmentsPage::onCancel);
    connect(payButton, &QPushButton::clicked, this, &AppointmentsPage::onPay);
    connect(removeButton, &QPushButton::clicked, this, &AppointmentsPage::onRemove);
}

QString AppointmentsPage::title() const { return QString::fromUtf8("Записи"); }

std::shared_ptr<Appointment> AppointmentsPage::selected() const {
    int row = table->currentRow();
    if (row < 0 || table->item(row, 0) == nullptr) return nullptr;
    return findAppointmentById(ctx()->shop(), table->item(row, 0)->data(Qt::UserRole).toInt());
}

void AppointmentsPage::refresh() {
    loading = true;
    int keep = masterCombo->currentIndex() >= 0 ? masterCombo->currentData().toInt() : -1;
    masterCombo->clear();
    masterCombo->addItem(QString::fromUtf8("Все мастера"), -1);
    for (const auto& master : shop().getMasters()) {
        masterCombo->addItem(qs(master->getName()), master->getId());
    }
    for (int i = 0; i < masterCombo->count(); ++i) {
        if (masterCombo->itemData(i).toInt() == keep) masterCombo->setCurrentIndex(i);
    }
    loading = false;
    fillTable();
}

void AppointmentsPage::onToggleMasters() {
    showAllMasters = !showAllMasters;
    allMastersButton->setText(showAllMasters ? QString::fromUtf8("Только мои записи")
        : QString::fromUtf8("Показать всех мастеров"));
    fillTable();
}

void AppointmentsPage::onFilterChanged() {
    if (loading) return;
    dateEdit->setEnabled(modeCombo->currentData().toInt() == 2);
    fillTable();
}

void AppointmentsPage::fillTable() {
    int keepId = -1;
    if (const std::shared_ptr<Appointment> previous = selected(); previous) keepId = previous->getId();

    table->setUpdatesEnabled(false);
    table->clearContents();
    table->setRowCount(0);
    int mode = modeCombo->currentData().toInt();
    int masterId = masterCombo->currentIndex() >= 0 ? masterCombo->currentData().toInt() : -1;
    if (ctx()->isMaster()) masterId = showAllMasters ? -1 : ctx()->master()->getId();
    DateTime day = toDateTime(dateEdit->date());
    int restoreRow = -1;
    std::vector<std::shared_ptr<Appointment>> shown;
    for (const auto& appointment : sortedAppointments(shop(), sortCombo->currentData().toInt())) {
        if (mode == 0 && !appointment->isActive()) continue;
        if (mode == 2 && appointment->getStart().dayNumber() != day.dayNumber()) continue;
        if (masterId >= 0 && appointment->getMaster()->getId() != masterId) continue;
        shown.push_back(appointment);
    }
    table->setRowCount(static_cast<int>(shown.size()));
    for (int row = 0; row < static_cast<int>(shown.size()); ++row) {
        const std::shared_ptr<Appointment>& appointment = shown[row];
        QTableWidgetItem* number = makeItem(QString::number(appointment->getId()));
        number->setData(Qt::UserRole, appointment->getId());
        table->setItem(row, 0, number);
        table->setItem(row, 1, makeItem(formatDay(appointment->getStart())));
        table->setItem(row, 2, makeItem(timeRangeText(*appointment)));
        table->setItem(row, 3, makeItem(qs(appointment->getCreatedAt().toString())));
        table->setItem(row, 4, makeItem(qs(appointment->getClient()->getName())));
        table->setItem(row, 5, makeItem(qs(appointment->getMaster()->getName())));
        table->setItem(row, 6, makeItem(qs(appointment->getService()->getName())));
        table->setItem(row, 7, makeItem(money(appointment->getPrice())));
        setBadgeItem(table, row, 8, statusText(appointment->getStatus()), statusKind(appointment->getStatus()));
        if (appointment->isPaid()) {
            setBadgeItem(table, row, 9, QString::fromUtf8("Оплачено"), "paid");
        }
        else {
            table->setItem(row, 9, makeItem("—"));
        }
        if (appointment->getId() == keepId) restoreRow = row;
    }
    table->setUpdatesEnabled(true);
    if (restoreRow >= 0) table->selectRow(restoreRow);
    onSelectionChanged();
}

void AppointmentsPage::onSelectionChanged() {
    ActionState state = actions::stateFor(ctx(), selected());
    setActionEnabled(confirmButton, state.confirm, state.confirmHint);
    setActionEnabled(arrivedButton, state.arrived, state.arrivedHint);
    setActionEnabled(noShowButton, state.noShow, state.noShowHint);
    setActionEnabled(rescheduleButton, state.reschedule, state.rescheduleHint);
    setActionEnabled(cancelButton, state.cancel, state.cancelHint);
    setActionEnabled(payButton, state.pay && ctx()->isAdmin(), state.payHint);
    setActionEnabled(removeButton, state.remove && ctx()->isAdmin(), QString());
}

void AppointmentsPage::afterAction(bool changed) {
    if (changed) {
        emit dataChanged();
        fillTable();
    }
}

void AppointmentsPage::onConfirm() {
    std::shared_ptr<Appointment> appointment = selected();
    if (appointment) afterAction(actions::confirm(ctx(), this, appointment));
}

void AppointmentsPage::onArrived() {
    std::shared_ptr<Appointment> appointment = selected();
    if (appointment) afterAction(actions::markArrived(ctx(), this, appointment));
}

void AppointmentsPage::onNoShow() {
    std::shared_ptr<Appointment> appointment = selected();
    if (appointment) afterAction(actions::markNoShow(ctx(), this, appointment));
}

void AppointmentsPage::onReschedule() {
    std::shared_ptr<Appointment> appointment = selected();
    if (appointment) afterAction(actions::reschedule(ctx(), this, appointment));
}

void AppointmentsPage::onCancel() {
    std::shared_ptr<Appointment> appointment = selected();
    if (appointment) afterAction(actions::cancel(ctx(), this, appointment));
}

void AppointmentsPage::onPay() {
    std::shared_ptr<Appointment> appointment = selected();
    if (appointment) afterAction(actions::pay(ctx(), this, appointment));
}

void AppointmentsPage::onRemove() {
    std::shared_ptr<Appointment> appointment = selected();
    if (appointment) afterAction(actions::remove(ctx(), this, appointment));
}
