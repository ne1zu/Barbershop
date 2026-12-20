#pragma once
#include <memory>
#include <QString>
#include "ui/app/AppContext.h"
#include "models/appointment.h"

class QWidget;

struct ActionState {
    bool confirm = false;
    bool arrived = false;
    bool noShow = false;
    bool cancel = false;
    bool reschedule = false;
    bool pay = false;
    bool remove = false;
    QString confirmHint;
    QString arrivedHint;
    QString noShowHint;
    QString cancelHint;
    QString rescheduleHint;
    QString payHint;
};

namespace actions {
    ActionState stateFor(const AppContext* ctx, const std::shared_ptr<Appointment>& appointment);

    bool confirm(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment);
    bool markArrived(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment);
    bool markNoShow(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment);
    bool cancel(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment);
    bool reschedule(AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment);
    bool move(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment,
        const std::shared_ptr<Master>& newMaster, const DateTime& newStart);
    bool pay(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment);
    bool remove(const AppContext* ctx, QWidget* parent, const std::shared_ptr<Appointment>& appointment);
}
