#pragma once
#include <vector>
#include <QMainWindow>
#include "ui/app/AppContext.h"

class BookingPage;
class PageBase;
class QButtonGroup;
class QLabel;
class QStackedWidget;
class ReviewPrompt;
class QVBoxLayout;

class MainWindow : public QMainWindow {
    Q_OBJECT

private:
    AppContext* context;
    QStackedWidget* stack;
    QButtonGroup* navGroup;
    QVBoxLayout* navLayout;
    std::vector<PageBase*> pages;
    BookingPage* bookingPage = nullptr;
    ReviewPrompt* reviewPrompt = nullptr;
    int bookingIndex = -1;
    QLabel* titleLabel;
    QLabel* userName;
    QLabel* userRole;
    QLabel* avatar;
    bool logout = false;

    void addPage(PageBase* page, const QString& iconName);
    void buildPages();
    void showPage(int index);
    void refreshUser();

private slots:
    void onNavClicked(int index);
    void onNewBooking();
    void onDataChanged();
    void onLogout();
    void onBookWithMaster(int masterId);

protected:
    void resizeEvent(QResizeEvent* event) override;

public:
    explicit MainWindow(AppContext* contextValue, QWidget* parent = nullptr);
    bool logoutRequested() const;
};
