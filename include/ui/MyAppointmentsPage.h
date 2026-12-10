#pragma once
#include "PageBase.h"

class QComboBox;
class QLabel;
class QPushButton;
class QTableWidget;
class ReviewPrompt;

class MyAppointmentsPage : public PageBase {
    Q_OBJECT

private:
    QTableWidget* table;
    QLabel* emptyLabel;
    QPushButton* rescheduleButton;
    QPushButton* cancelButton;
    QLabel* actionHint;
    QComboBox* sortCombo;
    ReviewPrompt* reviewPrompt;

    std::shared_ptr<Appointment> selected() const;

private slots:
    void onSelectionChanged();
    void onReschedule();
    void onCancel();

public:
    explicit MyAppointmentsPage(AppContext* contextValue, QWidget* parent = nullptr);
    void refresh() override;
    QString title() const override;
};
