#include "ui/pages/MyAppointmentsPage.h"
#include "ui/app/QtOwnership.h"
#include <array>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include "ui/controllers/AppointmentActions.h"
#include "ui/utils/UiUtils.h"
#include "common/config.h"

MyAppointmentsPage::MyAppointmentsPage(AppContext* contextValue, QWidget* parent)
    : PageBase(contextValue, parent), sortCombo(makeQt<QComboBox>()) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 20, 28, 24);
    root->setSpacing(14);

    QLabel* hint = makeLabel(QString::fromUtf8("Предстоящие записи. Перенос и отмена доступны не позднее чем за %1 ч до начала.")
        .arg(CANCEL_LIMIT_HOURS), "muted");
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto* sortRow = makeQt<QHBoxLayout>();
    sortRow->addWidget(makeLabel(QString::fromUtf8("Сортировка:"), "muted"));
    sortCombo->setMinimumWidth(280);
    addSortItems(sortCombo);
    sortRow->addWidget(sortCombo);
    sortRow->addStretch(1);
    root->addLayout(sortRow);

    table = makeTable({ QString::fromUtf8("Дата"), QString::fromUtf8("Время"), QString::fromUtf8("Создана"), QString::fromUtf8("Мастер"),
        QString::fromUtf8("Услуга"), QString::fromUtf8("Цена"), QString::fromUtf8("Статус") });
    root->addWidget(table, 1);
    const std::array<int, 5> compactColumns = { 0, 1, 2, 5, 6 };
    for (int column : compactColumns) {
        table->horizontalHeader()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    }

    emptyLabel = makeLabel(QString::fromUtf8("У вас нет предстоящих записей. Перейдите в раздел «Записаться»."), "emptyState");
    emptyLabel->setAlignment(Qt::AlignCenter);
    root->addWidget(emptyLabel, 1);

    auto* buttons = makeQt<QHBoxLayout>();
    buttons->setSpacing(10);
    rescheduleButton = makeButton(QString::fromUtf8("Перенести"), "ghost");
    cancelButton = makeButton(QString::fromUtf8("Отменить запись"), "danger");
    buttons->addWidget(rescheduleButton);
    buttons->addWidget(cancelButton);
    buttons->addStretch(1);
    root->addLayout(buttons);
    actionHint = makeLabel(QString(), "mutedSmall");
    actionHint->setWordWrap(true);
    actionHint->setVisible(false);
    root->addWidget(actionHint);

    connect(table, &QTableWidget::itemSelectionChanged, this, &MyAppointmentsPage::onSelectionChanged);
    connect(sortCombo, &QComboBox::currentIndexChanged, this, &MyAppointmentsPage::refresh);
    connect(rescheduleButton, &QPushButton::clicked, this, &MyAppointmentsPage::onReschedule);
    connect(cancelButton, &QPushButton::clicked, this, &MyAppointmentsPage::onCancel);
}

QString MyAppointmentsPage::title() const { return QString::fromUtf8("Мои записи"); }

std::shared_ptr<Appointment> MyAppointmentsPage::selected() const {
    int row = table->currentRow();
    if (row < 0 || table->item(row, 0) == nullptr) return nullptr;
    return findAppointmentById(ctx()->shop(), table->item(row, 0)->data(Qt::UserRole).toInt());
}

void MyAppointmentsPage::refresh() {
    table->setRowCount(0);
    std::shared_ptr<Client> me = ctx()->client();
    for (const auto& appointment : sortedAppointments(shop(), sortCombo->currentData().toInt())) {
        if (appointment->getClient().get() != me.get() || !appointment->isActive()) continue;
        int row = table->rowCount();
        table->insertRow(row);
        QTableWidgetItem* first = makeItem(formatDay(appointment->getStart()));
        first->setData(Qt::UserRole, appointment->getId());
        table->setItem(row, 0, first);
        table->setItem(row, 1, makeItem(timeRangeText(*appointment)));
        table->setItem(row, 2, makeItem(qs(appointment->getCreatedAt().toString())));
        table->setItem(row, 3, makeItem(qs(appointment->getMaster()->getName())));
        table->setItem(row, 4, makeItem(qs(appointment->getService()->getName())));
        table->setItem(row, 5, makeItem(money(appointment->getPrice())));
        table->setCellWidget(row, 6, makeBadgeCell(statusText(appointment->getStatus()),
            statusKind(appointment->getStatus())));
    }
    bool has = table->rowCount() > 0;
    table->setVisible(has);
    emptyLabel->setVisible(!has);
    onSelectionChanged();
}

void MyAppointmentsPage::onSelectionChanged() {
    ActionState state = actions::stateFor(ctx(), selected());
    setActionEnabled(rescheduleButton, state.reschedule, state.rescheduleHint);
    setActionEnabled(cancelButton, state.cancel, state.cancelHint);
    QString hint = state.cancel ? QString() : state.cancelHint;
    if (hint.isEmpty() && !state.reschedule) hint = state.rescheduleHint;
    actionHint->setText(hint);
    actionHint->setVisible(selected() && !hint.isEmpty());
}

void MyAppointmentsPage::onReschedule() {
    std::shared_ptr<Appointment> appointment = selected();
    if (appointment && actions::reschedule(ctx(), this, appointment)) {
        emit dataChanged();
        refresh();
    }
}

void MyAppointmentsPage::onCancel() {
    std::shared_ptr<Appointment> appointment = selected();
    if (appointment && actions::cancel(ctx(), this, appointment)) {
        emit dataChanged();
        refresh();
    }
}
