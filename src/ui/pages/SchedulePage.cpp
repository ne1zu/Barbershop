#include "ui/pages/SchedulePage.h"
#include "ui/app/QtOwnership.h"
#include <array>
#include <QCheckBox>
#include <QDateEdit>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include "ui/widgets/BookingPanel.h"
#include "ui/widgets/ScheduleGrid.h"
#include "ui/utils/UiUtils.h"

SchedulePage::SchedulePage(AppContext* contextValue, QWidget* parent)
    : PageBase(contextValue, parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 20, 28, 24);
    root->setSpacing(14);

    auto* toolbar = makeQt<QHBoxLayout>();
    toolbar->setSpacing(8);
    QPushButton* prev = makeButton("‹", "ghost");
    prev->setObjectName("arrowButton");
    QPushButton* next = makeButton("›", "ghost");
    next->setObjectName("arrowButton");
    dateEdit = makeQt<QDateEdit>(QDate::currentDate());
    dateEdit->setCalendarPopup(true);
    dateEdit->setDisplayFormat("dd.MM.yyyy");
    dateEdit->setMinimumWidth(140);
    QPushButton* today = makeButton(QString::fromUtf8("Сегодня"), "ghost");
    weekdayLabel = makeLabel(QString(), "sectionTitle");
    cancelledCheck = makeQt<QCheckBox>(QString::fromUtf8("Показывать отменённые и неявки"));
    toolbar->addWidget(prev);
    toolbar->addWidget(dateEdit);
    toolbar->addWidget(next);
    toolbar->addWidget(today);
    toolbar->addSpacing(12);
    toolbar->addWidget(weekdayLabel);
    toolbar->addStretch(1);
    toolbar->addWidget(cancelledCheck);
    root->addLayout(toolbar);

    auto* legend = makeQt<QHBoxLayout>();
    legend->setSpacing(8);
    legend->addWidget(makeLabel(QString::fromUtf8("Двойной клик по свободному времени создаёт запись"), "mutedSmall"));
    legend->addStretch(1);
    allMastersButton = makeButton(QString::fromUtf8("Показать всех мастеров"), "ghost");
    allMastersButton->setVisible(ctx()->isMaster());
    legend->addWidget(allMastersButton);
    root->addLayout(legend);

    auto* content = makeQt<QHBoxLayout>();
    content->setSpacing(16);
    grid = makeQt<ScheduleGrid>(shop());
    content->addWidget(grid, 1);
    buildDetails();
    content->addWidget(detailsCard);
    root->addLayout(content, 1);

    connect(prev, &QPushButton::clicked, this, &SchedulePage::onPrevDay);
    connect(next, &QPushButton::clicked, this, &SchedulePage::onNextDay);
    connect(today, &QPushButton::clicked, this, &SchedulePage::onToday);
    connect(dateEdit, &QDateEdit::dateChanged, this, &SchedulePage::onDateChanged);
    connect(cancelledCheck, &QCheckBox::toggled, this, &SchedulePage::onShowCancelled);
    connect(allMastersButton, &QPushButton::clicked, this, &SchedulePage::onToggleMasters);
    connect(grid, &ScheduleGrid::appointmentSelected, this, &SchedulePage::onSelected);
    connect(grid, &ScheduleGrid::emptySlotActivated, this, &SchedulePage::onEmptySlot);
    connect(grid, &ScheduleGrid::appointmentDropped, this, &SchedulePage::onAppointmentDropped);
    grid->setAllowMasterChange(ctx()->isAdmin());
    grid->setDragPredicate([this](const std::shared_ptr<Appointment>& appointment) {
        return actions::stateFor(ctx(), appointment).reschedule;
    });

    if (ctx()->isMaster()) grid->setOnlyMaster(ctx()->master()->getId());
    grid->setDay(toDateTime(dateEdit->date()));
    weekdayLabel->setText(fullDayTitle(toDateTime(dateEdit->date())));
    updateDetails();
}

QString SchedulePage::title() const { return QString::fromUtf8("Журнал записей"); }

void SchedulePage::buildDetails() {
    detailsCard = makeCard();
    detailsCard->setFixedWidth(330);
    auto* outer = new QVBoxLayout(detailsCard);
    outer->setContentsMargins(20, 20, 20, 20);
    outer->setSpacing(10);

    emptyLabel = makeLabel(QString::fromUtf8("Выберите запись в журнале,\nчтобы увидеть детали и быстрые действия."),
        "emptyState");
    emptyLabel->setAlignment(Qt::AlignCenter);
    emptyLabel->setWordWrap(true);
    outer->addWidget(emptyLabel, 1);

    detailsBox = makeQt<QWidget>();
    auto* box = new QVBoxLayout(detailsBox);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(8);

    auto* badges = makeQt<QHBoxLayout>();
    statusBadge = makeBadge(QString(), "pending");
    paidBadge = makeBadge(QString::fromUtf8("Оплачено"), "paid");
    badges->addWidget(statusBadge);
    badges->addWidget(paidBadge);
    badges->addStretch(1);
    box->addLayout(badges);

    clientLabel = makeLabel(QString(), "bigName");
    clientLabel->setWordWrap(true);
    phoneLabel = makeLabel(QString(), "muted");
    box->addWidget(clientLabel);
    box->addWidget(phoneLabel);
    box->addSpacing(6);
    box->addWidget(makeInfoRow(QString::fromUtf8("Услуга"), &serviceValue));
    box->addWidget(makeInfoRow(QString::fromUtf8("Мастер"), &masterValue));
    box->addWidget(makeInfoRow(QString::fromUtf8("Время"), &timeValue));
    box->addWidget(makeInfoRow(QString::fromUtf8("Длительность"), &durationValue));
    box->addWidget(makeInfoRow(QString::fromUtf8("Цена"), &priceValue));
    box->addWidget(makeInfoRow(QString::fromUtf8("Скидка клиента"), &discountValue));
    box->addSpacing(6);
    box->addWidget(makeLabel(QString::fromUtf8("ЗАМЕТКИ О КЛИЕНТЕ · ТОЛЬКО ДЛЯ ПЕРСОНАЛА"), "statTitle"));
    auto* notesHost = makeQt<QWidget>();
    notesLayout = new QVBoxLayout(notesHost);
    notesLayout->setContentsMargins(0, 0, 0, 0);
    notesLayout->setSpacing(6);
    box->addWidget(notesHost);
    box->addStretch(1);

    auto* buttons = makeQt<QGridLayout>();
    buttonsGrid = buttons;
    buttons->setSpacing(8);
    confirmButton = makeButton(QString::fromUtf8("Подтвердить"), "success");
    arrivedButton = makeButton(QString::fromUtf8("Пришёл"), "success");
    noShowButton = makeButton(QString::fromUtf8("Неявка"), "danger");
    cancelButton = makeButton(QString::fromUtf8("Отменить"), "danger");
    rescheduleButton = makeButton(QString::fromUtf8("Перенести"), "ghost");
    payButton = makeButton(QString::fromUtf8("Оплатить"), "primary");
    buttons->addWidget(confirmButton, 0, 0);
    buttons->addWidget(arrivedButton, 0, 1);
    buttons->addWidget(noShowButton, 1, 0);
    buttons->addWidget(cancelButton, 1, 1);
    buttons->addWidget(rescheduleButton, 2, 0);
    buttons->addWidget(payButton, 2, 1);
    box->addLayout(buttons);
    outer->addWidget(detailsBox, 1);

    connect(confirmButton, &QPushButton::clicked, this, &SchedulePage::onConfirm);
    connect(arrivedButton, &QPushButton::clicked, this, &SchedulePage::onArrived);
    connect(noShowButton, &QPushButton::clicked, this, &SchedulePage::onNoShow);
    connect(cancelButton, &QPushButton::clicked, this, &SchedulePage::onCancel);
    connect(rescheduleButton, &QPushButton::clicked, this, &SchedulePage::onReschedule);
    connect(payButton, &QPushButton::clicked, this, &SchedulePage::onPay);
}

std::shared_ptr<Appointment> SchedulePage::current() const {
    if (selectedId < 0) return nullptr;
    return findAppointmentById(ctx()->shop(), selectedId);
}

void SchedulePage::refresh() {
    grid->reload();
    updateDetails();
}

void SchedulePage::updateDetails() {
    std::shared_ptr<Appointment> appointment = current();
    if (!appointment) {
        selectedId = -1;
        grid->setSelectedAppointmentId(-1);
        emptyLabel->setVisible(true);
        detailsBox->setVisible(false);
        return;
    }
    emptyLabel->setVisible(false);
    detailsBox->setVisible(true);

    std::shared_ptr<Client> client = appointment->getClient();
    setBadge(statusBadge, statusText(appointment->getStatus()), statusKind(appointment->getStatus()));
    paidBadge->setVisible(appointment->isPaid());
    clientLabel->setText(qs(client->getName()) + (appointment->isFirstVisit() ? QString::fromUtf8("  · новый") : QString()));
    phoneLabel->setText(qs(client->getPhone()));
    serviceValue->setText(qs(appointment->getService()->getName()));
    masterValue->setText(qs(appointment->getMaster()->getName()));
    timeValue->setText(formatDay(appointment->getStart()) + "  " + appointment->getStart().timeString().c_str()
        + "–" + appointment->getEnd().timeString().c_str());
    durationValue->setText(QString::fromUtf8("%1 мин").arg(appointment->getDuration()));
    priceValue->setText(money(appointment->getPrice()));
    discountValue->setText(QString("%1%").arg(client->getDiscountPercent()));

    clearLayout(notesLayout);
    const std::vector<std::string>& notes = client->getNotes();
    int shown = 0;
    for (int i = static_cast<int>(notes.size()) - 1; i >= 0 && shown < 3; --i, ++shown) {
        QLabel* note = makeLabel(qs(notes[i]), "noteLine");
        note->setWordWrap(true);
        notesLayout->addWidget(note);
    }
    if (notes.empty()) notesLayout->addWidget(makeLabel(QString::fromUtf8("Заметок нет"), "mutedSmall"));
    if (client->isBanned()) {
        QLabel* banned = makeLabel(QString::fromUtf8("Клиент заблокирован: ") + qs(client->getBanReason()), "dangerBanner");
        banned->setWordWrap(true);
        notesLayout->addWidget(banned);
    }

    ActionState state = actions::stateFor(ctx(), appointment);
    setActionEnabled(confirmButton, state.confirm, state.confirmHint);
    setActionEnabled(arrivedButton, state.arrived, state.arrivedHint);
    setActionEnabled(noShowButton, state.noShow, state.noShowHint);
    setActionEnabled(cancelButton, state.cancel, state.cancelHint);
    setActionEnabled(rescheduleButton, state.reschedule, state.rescheduleHint);
    setActionEnabled(payButton, state.pay && ctx()->isAdmin(), state.payHint);
    arrangeButtons();
    grid->setSelectedAppointmentId(selectedId);
}

void SchedulePage::arrangeButtons() {
    const std::array<QPushButton*, 6> all = { confirmButton, arrivedButton, noShowButton, cancelButton, rescheduleButton, payButton };
    for (QPushButton* button : all) {
        buttonsGrid->removeWidget(button);
    }
    int position = 0;
    for (QPushButton* button : all) {
        if (!button->isVisibleTo(detailsBox)) continue;
        buttonsGrid->addWidget(button, position / 2, position % 2);
        ++position;
    }
}

void SchedulePage::afterAction(bool changed) {
    if (changed) {
        emit dataChanged();
        refresh();
    }
}

void SchedulePage::onPrevDay() { dateEdit->setDate(dateEdit->date().addDays(-1)); }
void SchedulePage::onNextDay() { dateEdit->setDate(dateEdit->date().addDays(1)); }
void SchedulePage::onToday() { dateEdit->setDate(QDate::currentDate()); }

void SchedulePage::onDateChanged() {
    DateTime day = toDateTime(dateEdit->date());
    weekdayLabel->setText(fullDayTitle(day));
    selectedId = -1;
    grid->setDay(day);
    updateDetails();
}

void SchedulePage::onShowCancelled() {
    grid->setShowCancelled(cancelledCheck->isChecked());
}

void SchedulePage::onToggleMasters() {
    showAllMasters = !showAllMasters;
    allMastersButton->setText(showAllMasters ? QString::fromUtf8("Только мои записи")
        : QString::fromUtf8("Показать всех мастеров"));
    grid->setOnlyMaster(showAllMasters ? -1 : ctx()->master()->getId());
    selectedId = -1;
    updateDetails();
}

void SchedulePage::onSelected(int appointmentId) {
    selectedId = appointmentId;
    updateDetails();
}

void SchedulePage::onAppointmentDropped(int appointmentId, int masterId, int minuteOfDay) {
    const std::shared_ptr<Appointment> appointment = findAppointmentById(shop(), appointmentId);
    const std::shared_ptr<Master> master = findMasterById(shop(), masterId);
    if (!appointment || !master) return;
    const DateTime start = grid->currentDay().withMinuteOfDay(minuteOfDay);
    afterAction(actions::move(ctx(), this, appointment, master, start));
}

void SchedulePage::onEmptySlot(int masterId, int minuteOfDay) {
    NewBookingDialog dialog(ctx(), this);
    dialog.presetSlot(masterId, dateEdit->date(), minuteOfDay);
    if (dialog.exec() == QDialog::Accepted) {
        emit dataChanged();
        refresh();
    }
}

void SchedulePage::onConfirm() {
    std::shared_ptr<Appointment> appointment = current();
    if (appointment) afterAction(actions::confirm(ctx(), this, appointment));
}

void SchedulePage::onArrived() {
    std::shared_ptr<Appointment> appointment = current();
    if (appointment) afterAction(actions::markArrived(ctx(), this, appointment));
}

void SchedulePage::onNoShow() {
    std::shared_ptr<Appointment> appointment = current();
    if (appointment) afterAction(actions::markNoShow(ctx(), this, appointment));
}

void SchedulePage::onCancel() {
    std::shared_ptr<Appointment> appointment = current();
    if (appointment) afterAction(actions::cancel(ctx(), this, appointment));
}

void SchedulePage::onReschedule() {
    std::shared_ptr<Appointment> appointment = current();
    if (appointment) afterAction(actions::reschedule(ctx(), this, appointment));
}

void SchedulePage::onPay() {
    std::shared_ptr<Appointment> appointment = current();
    if (appointment) afterAction(actions::pay(ctx(), this, appointment));
}
