#include "ui/controllers/AppointmentActions.h"
#include <format>
#include <QMessageBox>
#include <QPushButton>
#include "ui/dialogs/RescheduleDialog.h"
#include "ui/utils/UiUtils.h"
#include "common/config.h"
#include "exceptions/exceptions.h"
#include "storage/report_writer.h"
#include "common/utils.h"

namespace {
    QString describe(const Appointment& appointment) {
        return qs(appointment.getClient()->getName()) + " · " + qs(appointment.getService()->getName())
            + "\n" + formatDayTime(appointment.getStart()) + " · " + qs(appointment.getMaster()->getName());
    }

    QString saveReceipt(const Barbershop& shop, QWidget* parent, const Payment& payment) {
        const std::string filename = std::format("receipt_{}.txt", payment.getId());
        try {
            ReportWriter(filename).writeReceipt(payment);
            shop.log("RECEIPT", "Receipt saved to " + filename);
            return QString::fromUtf8("Чек сохранён в файл %1.").arg(qs(filename));
        }
        catch (const BarbershopException&) {
            showError(parent, shop);
            return QString::fromUtf8("Оплата проведена, но файл чека не записан.");
        }
    }

    void checkRescheduleAllowed(const AppContext* ctx, const Appointment& appointment) {
        if (const std::shared_ptr<Master> ownMaster = ctx->master();
            ownMaster && ownMaster.get() != appointment.getMaster().get()) {
            throw AccessDeniedException("переносить записи другого мастера");
        }
        if (appointment.isPaid()) {
            throw InvalidOperationException("перенос", "оплаченную запись перенести нельзя");
        }
        if (!appointment.isActive()) {
            throw InvalidOperationException("перенос", "запись в статусе «" + statusText(appointment.getStatus()).toStdString()
                + "» уже нельзя перенести");
        }
        if (appointment.getClient()->isBanned()) {
            throw ClientBannedException(appointment.getClient()->getName());
        }
        if (ctx->isClient()) {
            long long minutesLeft = appointment.getStart().toMinutes() - DateTime::now().toMinutes();
            if (minutesLeft < CANCEL_LIMIT_HOURS * 60) {
                throw InvalidOperationException("перенос",
                    std::format("клиент может сделать это не позже чем за {} ч до начала, позвоните в барбершоп", CANCEL_LIMIT_HOURS));
            }
        }
    }

    bool changeStatus(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment,
        AppointmentStatus status) {
        try {
            ctx->shop().changeStatus(appointment, status, ctx->user());
            return true;
        }
        catch (const BarbershopException&) {
            showError(parent, ctx->shop());
            return false;
        }
    }
}

namespace actions {

namespace {
    struct Situation {
        AppointmentStatus status;
        long long minutesToStart;
        QString finished;
    };

    void applyOwnerRules(ActionState& state, const AppContext* ctx, const Appointment& appointment,
        const Situation& situation) {
        if (ctx->isClient() && situation.minutesToStart < CANCEL_LIMIT_HOURS * 60 && appointment.isActive()) {
            state.cancelHint = QString::fromUtf8("Клиент может отменить запись не позже чем за %1 ч до начала. "
                "Позвоните в барбершоп.").arg(CANCEL_LIMIT_HOURS);
            state.rescheduleHint = QString::fromUtf8("Клиент может перенести запись не позже чем за %1 ч до начала. "
                "Позвоните в барбершоп.").arg(CANCEL_LIMIT_HOURS);
        }
        else if (!appointment.isActive()) {
            state.cancelHint = situation.finished;
            state.rescheduleHint = situation.finished;
        }
        else {
            state.cancel = appointment.canTransitionTo(AppointmentStatus::Cancelled);
            state.reschedule = !appointment.isPaid();
            if (!state.cancel) state.cancelHint = situation.finished;
            if (!state.reschedule) state.rescheduleHint = QString::fromUtf8("Оплаченную запись перенести нельзя.");
        }
    }

    void applyConfirmRules(ActionState& state, const Situation& situation) {
        if (situation.status == AppointmentStatus::Pending && situation.minutesToStart >= 0) {
            state.confirm = true;
        }
        else if (situation.status == AppointmentStatus::Pending) {
            state.confirmHint = QString::fromUtf8("Время записи уже прошло, подтвердить её нельзя.");
        }
        else {
            state.confirmHint = QString::fromUtf8("Подтвердить можно только запись в статусе «Ожидает».");
        }
    }

    void applyArrivedRules(ActionState& state, const Appointment& appointment, const Situation& situation) {
        using enum AppointmentStatus;
        if (situation.status == Confirmed && situation.minutesToStart <= ARRIVAL_EARLY_MINUTES) {
            state.arrived = true;
        }
        else if (situation.status == Pending) {
            state.arrivedHint = QString::fromUtf8("Сначала подтвердите запись.");
        }
        else if (situation.status == Confirmed) {
            state.arrivedHint = QString::fromUtf8("Приход можно отметить за %1 минут до начала (с %2).")
                .arg(ARRIVAL_EARLY_MINUTES)
                .arg(formatClock(appointment.getStart().minuteOfDay() - ARRIVAL_EARLY_MINUTES));
        }
        else {
            state.arrivedHint = situation.finished;
        }
    }

    void applyNoShowRules(ActionState& state, const Appointment& appointment, const Situation& situation) {
        using enum AppointmentStatus;
        if (situation.status == Confirmed && situation.minutesToStart <= 0) {
            state.noShow = true;
        }
        else if (situation.status == Pending) {
            state.noShowHint = QString::fromUtf8("Сначала подтвердите запись.");
        }
        else if (situation.status == Confirmed) {
            state.noShowHint = QString::fromUtf8("Неявку можно отметить, когда наступило время записи (с %1).")
                .arg(formatClock(appointment.getStart().minuteOfDay()));
        }
        else {
            state.noShowHint = situation.finished;
        }
    }

    void applyAdminRules(ActionState& state, const Appointment& appointment, const Situation& situation) {
        if (situation.status == AppointmentStatus::Arrived && !appointment.isPaid()) {
            state.pay = true;
        }
        else if (appointment.isPaid()) {
            state.payHint = QString::fromUtf8("Запись уже оплачена.");
        }
        else {
            state.payHint = QString::fromUtf8("Оплатить можно после отметки «Пришёл».");
        }
        state.remove = true;
    }

    bool belongsToUser(const AppContext* ctx, const Appointment& appointment) {
        if (ctx->isMaster()) return appointment.getMaster().get() == ctx->master().get();
        if (ctx->isClient()) return appointment.getClient().get() == ctx->client().get();
        return true;
    }
}

ActionState stateFor(const AppContext* ctx, const std::shared_ptr<Appointment>& appointment) {
    ActionState state;
    if (!appointment || !belongsToUser(ctx, *appointment)) return state;

    const Situation situation = {
        appointment->getStatus(),
        appointment->getStart().toMinutes() - DateTime::now().toMinutes(),
        QString::fromUtf8("Запись уже завершена (статус «%1»).").arg(statusText(appointment->getStatus()))
    };

    applyOwnerRules(state, ctx, *appointment, situation);
    if (ctx->isStaff()) {
        applyConfirmRules(state, situation);
        applyArrivedRules(state, *appointment, situation);
        applyNoShowRules(state, *appointment, situation);
    }
    if (ctx->isAdmin()) applyAdminRules(state, *appointment, situation);
    return state;
}

bool confirm(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment) {
    if (!askConfirm(parent, QString::fromUtf8("Подтверждение записи"),
        QString::fromUtf8("Вы точно хотите подтвердить эту запись?\n\n") + describe(*appointment),
        QString::fromUtf8("Да, подтвердить"))) {
        return false;
    }
    try {
        if (appointment->getStart() < DateTime::now()) {
            throw InvalidOperationException("подтверждение", "время записи уже прошло");
        }
        ctx->shop().changeStatus(appointment, AppointmentStatus::Confirmed, ctx->user());
        return true;
    }
    catch (const BarbershopException&) {
        showError(parent, ctx->shop());
        return false;
    }
}

bool markArrived(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment) {
    if (!askConfirm(parent, QString::fromUtf8("Клиент пришёл"),
        QString::fromUtf8("Вы точно хотите отметить, что клиент пришёл?\n\n") + describe(*appointment),
        QString::fromUtf8("Да, пришёл"))) {
        return false;
    }
    return changeStatus(ctx, parent, appointment, AppointmentStatus::Arrived);
}

bool markNoShow(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment) {
    if (!askConfirm(parent, QString::fromUtf8("Неявка клиента"),
        QString::fromUtf8("Вы точно хотите отметить неявку? Это попадёт в статистику клиента.\n\n")
            + describe(*appointment), QString::fromUtf8("Да, неявка"))) {
        return false;
    }
    return changeStatus(ctx, parent, appointment, AppointmentStatus::NoShow);
}

bool cancel(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment) {
    if (!askConfirm(parent, QString::fromUtf8("Отмена записи"),
        QString::fromUtf8("Вы точно хотите отменить эту запись?\n\n") + describe(*appointment), QString::fromUtf8("Да, отменить запись"))) {
        return false;
    }
    return changeStatus(ctx, parent, appointment, AppointmentStatus::Cancelled);
}

bool move(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment,
    const std::shared_ptr<Master>& newMaster, const DateTime& newStart) {
    Barbershop& shop = ctx->shop();
    try {
        shop.moveAppointment(appointment, newMaster, newStart, ctx->user(), false);
        QString text = QString::fromUtf8("Перенести запись клиента «%1» (%2)?\n\nБыло: %3, мастер %4\nСтанет: %5, мастер %6")
            .arg(qs(appointment->getClient()->getName()), qs(appointment->getService()->getName()),
                formatDayTime(appointment->getStart()), qs(appointment->getMaster()->getName()),
                formatDayTime(newStart), qs(newMaster->getName()));
        if (newMaster.get() != appointment->getMaster().get()) {
            const double newPrice = newMaster->calculatePrice(*appointment->getService());
            text += QString::fromUtf8("\n\nЦена: %1 → %2").arg(money(appointment->getPrice()), money(newPrice));
        }
        if (!askConfirm(parent, QString::fromUtf8("Перенос записи"), text, QString::fromUtf8("Да, перенести"))) {
            return false;
        }
        shop.moveAppointment(appointment, newMaster, newStart, ctx->user());
        return true;
    }
    catch (const BarbershopException&) {
        showError(parent, shop);
        return false;
    }
}

bool reschedule(AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment) {
    try {
        checkRescheduleAllowed(ctx, *appointment);
    }
    catch (const BarbershopException&) {
        showError(parent, ctx->shop());
        return false;
    }
    RescheduleDialog dialog(ctx, appointment, parent);
    return dialog.exec() == QDialog::Accepted;
}

bool pay(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment) {
    Barbershop& shop = ctx->shop();
    try {
        std::shared_ptr<Client> client = appointment->getClient();
        double total = roundMoney(appointment->getPrice() * client->getPriceFactor());
        QMessageBox box(QMessageBox::NoIcon, QString::fromUtf8("Оплата визита"), QString(), QMessageBox::NoButton,
            parent);
        box.setIconPixmap(dialogPixmap(DialogKind::Question));
        box.setText(QString::fromUtf8("Вы точно хотите принять оплату? Выберите способ.\n\n%1\n\nЦена: %2\nСкидка клиента: %3%\nК оплате: %4")
            .arg(describe(*appointment), money(appointment->getPrice()))
            .arg(client->getDiscountPercent())
            .arg(money(total)));
        QPushButton* cash = box.addButton(QString::fromUtf8("Наличные"), QMessageBox::AcceptRole);
        const QPushButton* card = box.addButton(QString::fromUtf8("Карта"), QMessageBox::AcceptRole);
        box.addButton(QString::fromUtf8("Отмена"), QMessageBox::RejectRole);
        box.setDefaultButton(cash);
        box.exec();
        PaymentMethod method = PaymentMethod::Cash;
        if (box.clickedButton() == card) method = PaymentMethod::Card;
        else if (box.clickedButton() != cash) return false;

        std::shared_ptr<Payment> payment = shop.pay(appointment, method, ctx->user());
        QString receiptNote = saveReceipt(shop, parent, *payment);
        showSuccess(parent, QString::fromUtf8("Оплата проведена"),
            QString::fromUtf8("Платёж №%1: %2 (%3).\n%4")
            .arg(payment->getId()).arg(money(payment->getAmount()), paymentMethodText(method), receiptNote));
        return true;
    }
    catch (const BarbershopException&) {
        showError(parent, shop);
        return false;
    }
}

bool remove(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment) {
    if (!askConfirm(parent, QString::fromUtf8("Удаление записи"),
        QString::fromUtf8("Вы точно хотите удалить запись из базы? Восстановить её будет нельзя.\n\n") + describe(*appointment),
        QString::fromUtf8("Да, удалить"))) {
        return false;
    }
    try {
        ctx->shop() -= appointment;
        return true;
    }
    catch (const BarbershopException&) {
        showError(parent, ctx->shop());
        return false;
    }
}

}
