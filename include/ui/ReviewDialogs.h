#pragma once
#include <array>
#include <memory>
#include <QDialog>
#include "AppContext.h"
#include "appointment.h"
#include "master.h"

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QVBoxLayout;

class ReviewDialog : public QDialog {
    Q_OBJECT

private:
    AppContext* context;
    std::shared_ptr<Appointment> appointment;
    std::array<QPushButton*, 5> starButtons;
    QLabel* ratingHint;
    QLabel* counterLabel;
    QPlainTextEdit* commentEdit;
    QPushButton* okButton;
    int rating = 0;

    void setRating(int value);

private slots:
    void onCommentChanged();

public:
    ReviewDialog(AppContext* contextValue, const std::shared_ptr<Appointment>& appointmentValue, QWidget* parent);
    void accept() override;
};

class ReviewListDialog : public QDialog {
    Q_OBJECT

private:
    AppContext* context;
    std::shared_ptr<Master> master;
    QLabel* summaryLabel;
    QVBoxLayout* listLayout;
    bool changed = false;

    void fillList();
    void removeReview(const std::shared_ptr<Review>& review);

public:
    ReviewListDialog(AppContext* contextValue, const std::shared_ptr<Master>& masterValue, QWidget* parent);
    bool hasChanges() const;
};
