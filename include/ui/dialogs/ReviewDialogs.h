#pragma once
#include <array>
#include <memory>
#include <set>
#include <QDialog>
#include <QFrame>
#include "ui/app/AppContext.h"
#include "models/appointment.h"
#include "models/master.h"

class QEvent;
class QLabel;
class QPropertyAnimation;
class QPlainTextEdit;
class QPushButton;
class QVBoxLayout;

class StarRow : public QWidget {
    Q_OBJECT

private:
    std::array<QPushButton*, 5> buttons{};
    int current = 0;

    void paint(int upTo);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void picked(int rating);

public:
    explicit StarRow(QWidget* parent = nullptr);
    void setRating(int value);
    int rating() const;
};

class ReviewDialog : public QDialog {
    Q_OBJECT

private:
    AppContext* context;
    std::shared_ptr<Appointment> appointment;
    StarRow* stars;
    QLabel* ratingHint;
    QLabel* counterLabel;
    QPlainTextEdit* commentEdit;
    QPushButton* okButton;
    int rating = 0;

    void setRating(int value);

private slots:
    void onCommentChanged();

public:
    ReviewDialog(AppContext* contextValue, const std::shared_ptr<Appointment>& appointmentValue, QWidget* parent,
        int initialRating = 0);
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

class ReviewPrompt : public QFrame {
    Q_OBJECT

private:
    AppContext* context;
    std::shared_ptr<Appointment> target;
    std::set<int> dismissed;
    QLabel* infoLabel;
    QLabel* moreLabel;
    QPropertyAnimation* animation;

    QPoint restingPosition() const;

private slots:
    void onRate();
    void onDismiss();

signals:
    void reviewed();

public:
    ReviewPrompt(AppContext* contextValue, QWidget* parent);
    void refresh();
    void place();
};
