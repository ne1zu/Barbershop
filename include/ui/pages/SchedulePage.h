#pragma once
#include "ui/controllers/AppointmentActions.h"
#include "ui/pages/PageBase.h"

class QCheckBox;
class QGridLayout;
class QDateEdit;
class QFrame;
class QLabel;
class QPushButton;
class QVBoxLayout;
class ScheduleGrid;

class SchedulePage : public PageBase { // NOSONAR: many widgets or statistic fields by design
    Q_OBJECT

private:
    QDateEdit* dateEdit;
    QLabel* weekdayLabel;
    QCheckBox* cancelledCheck;
    QPushButton* allMastersButton;
    bool showAllMasters = false;
    ScheduleGrid* grid;

    QFrame* detailsCard;
    QLabel* emptyLabel;
    QWidget* detailsBox;
    QLabel* statusBadge;
    QLabel* paidBadge;
    QLabel* clientLabel;
    QLabel* phoneLabel;
    QLabel* serviceValue;
    QLabel* masterValue;
    QLabel* timeValue;
    QLabel* durationValue;
    QLabel* priceValue;
    QLabel* discountValue;
    QVBoxLayout* notesLayout;
    QPushButton* confirmButton;
    QPushButton* arrivedButton;
    QPushButton* noShowButton;
    QPushButton* cancelButton;
    QPushButton* rescheduleButton;
    QPushButton* payButton;
    QGridLayout* buttonsGrid;

    int selectedId = -1;

    std::shared_ptr<Appointment> current() const;
    void updateDetails();
    void afterAction(bool changed);
    void buildDetails();
    void arrangeButtons();

private slots:
    void onPrevDay();
    void onNextDay();
    void onToday();
    void onDateChanged();
    void onShowCancelled();
    void onToggleMasters();
    void onSelected(int appointmentId);
    void onEmptySlot(int masterId, int minuteOfDay);
    void onAppointmentDropped(int appointmentId, int masterId, int minuteOfDay);
    void onConfirm();
    void onArrived();
    void onNoShow();
    void onCancel();
    void onReschedule();
    void onPay();

public:
    explicit SchedulePage(AppContext* contextValue, QWidget* parent = nullptr);
    void refresh() override;
    QString title() const override;
};
