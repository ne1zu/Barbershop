#include "ui/app/MainWindow.h"
#include "ui/app/QtOwnership.h"
#include <QResizeEvent>
#include <QTimer>
#include "ui/dialogs/ReviewDialogs.h"
#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include "ui/pages/AdminPages.h"
#include "ui/pages/AppointmentsPage.h"
#include "ui/widgets/BookingPanel.h"
#include "ui/pages/CatalogPage.h"
#include "ui/pages/ClientsPage.h"
#include "ui/pages/MasterSettingsPage.h"
#include "ui/pages/MyAppointmentsPage.h"
#include "ui/pages/PageBase.h"
#include "ui/pages/ProfilePage.h"
#include "ui/pages/SchedulePage.h"
#include "ui/pages/StatsPage.h"
#include "ui/utils/UiUtils.h"
#include "common/config.h"

MainWindow::MainWindow(AppContext* contextValue, QWidget* parent)
    : QMainWindow(parent), context(contextValue), stack(makeQt<QStackedWidget>()),
        navLayout(makeQt<QVBoxLayout>()) {
    setWindowTitle(qs(context->shop().getName()) + QString::fromUtf8(" — CRM"));
    resize(1420, 860);
    setMinimumSize(1180, 720);

    auto* central = makeQt<QWidget>();
    setCentralWidget(central);
    auto* root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* sidebar = makeQt<QFrame>();
    sidebar->setObjectName("sidebar");
    sidebar->setFixedWidth(250);
    auto* side = new QVBoxLayout(sidebar);
    side->setContentsMargins(16, 20, 16, 16);
    side->setSpacing(6);

    auto* brand = makeQt<QHBoxLayout>();
    brand->setSpacing(12);
    QLabel* logo = makeLabel(QString::fromUtf8("ОЛ"), "brandLogo");
    logo->setFixedSize(40, 40);
    logo->setAlignment(Qt::AlignCenter);
    brand->addWidget(logo);
    auto* brandText = makeQt<QVBoxLayout>();
    brandText->setSpacing(0);
    brandText->addWidget(makeLabel(QString::fromUtf8("ОСТРОЕ ЛЕЗВИЕ"), "brandTitle"));
    brandText->addWidget(makeLabel(QString::fromUtf8("Премиальный груминг"), "brandSub"));
    brand->addLayout(brandText, 1);
    side->addLayout(brand);
    side->addSpacing(16);

    QPushButton* newBooking = makeButton(QString::fromUtf8("+  НОВАЯ ЗАПИСЬ"), "primary");
    newBooking->setMinimumHeight(42);
    side->addWidget(newBooking);
    side->addSpacing(10);

    navLayout->setSpacing(4);
    side->addLayout(navLayout);
    side->addStretch(1);

    auto* userCard = makeQt<QFrame>();
    userCard->setObjectName("userCard");
    auto* userLayout = new QHBoxLayout(userCard);
    userLayout->setContentsMargins(12, 10, 12, 10);
    userLayout->setSpacing(10);
    avatar = makeLabel(QString(), "avatar");
    avatar->setFixedSize(40, 40);
    avatar->setAlignment(Qt::AlignCenter);
    userLayout->addWidget(avatar);
    auto* userText = makeQt<QVBoxLayout>();
    userText->setSpacing(0);
    userName = makeLabel(QString(), "userName");
    userRole = makeLabel(QString(), "userRole");
    userRole->setWordWrap(true);
    userText->addWidget(userName);
    userText->addWidget(userRole);
    userLayout->addLayout(userText, 1);
    side->addWidget(userCard);
    QPushButton* logoutButton = makeButton(QString::fromUtf8("Выйти"), "ghost");
    side->addWidget(logoutButton);
    root->addWidget(sidebar);

    auto* mainColumn = makeQt<QVBoxLayout>();
    mainColumn->setContentsMargins(0, 0, 0, 0);
    mainColumn->setSpacing(0);
    auto* topbar = makeQt<QFrame>();
    topbar->setObjectName("topbar");
    topbar->setFixedHeight(68);
    auto* topLayout = new QHBoxLayout(topbar);
    topLayout->setContentsMargins(28, 0, 28, 0);
    titleLabel = makeLabel(QString(), "pageTitle");
    topLayout->addWidget(titleLabel);
    topLayout->addStretch(1);
    topLayout->addWidget(makeLabel(fullDayTitle(DateTime::now()), "pageDate"));
    mainColumn->addWidget(topbar);
    mainColumn->addWidget(stack, 1);
    root->addLayout(mainColumn, 1);

    navGroup = new QButtonGroup(this);
    navGroup->setExclusive(true);
    buildPages();

    connect(navGroup, &QButtonGroup::idClicked, this, &MainWindow::onNavClicked);
    connect(newBooking, &QPushButton::clicked, this, &MainWindow::onNewBooking);
    connect(logoutButton, &QPushButton::clicked, this, &MainWindow::onLogout);

    refreshUser();
    if (navGroup->button(0) != nullptr) navGroup->button(0)->setChecked(true);
    showPage(0);

    if (context->isClient()) {
        reviewPrompt = makeQt<ReviewPrompt>(context, this);
        connect(reviewPrompt, &ReviewPrompt::reviewed, this, &MainWindow::onDataChanged);
        QTimer::singleShot(700, this, [this]() { reviewPrompt->refresh(); });
    }
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    if (reviewPrompt != nullptr) reviewPrompt->place();
}

bool MainWindow::logoutRequested() const { return logout; }

void MainWindow::addPage(PageBase* page, const QString& iconName) {
    auto index = static_cast<int>(pages.size());
    pages.push_back(page);
    stack->addWidget(page);
    auto* button = makeQt<QPushButton>("  " + page->title());
    button->setObjectName("navButton");
    button->setCheckable(true);
    button->setIcon(makeIcon(iconName));
    button->setIconSize(QSize(20, 20));
    button->setCursor(Qt::PointingHandCursor);
    navLayout->addWidget(button);
    navGroup->addButton(button, index);
    connect(page, &PageBase::dataChanged, this, &MainWindow::onDataChanged);
}

void MainWindow::buildPages() {
    if (context->isClient()) {
        auto* catalog = makeQt<CatalogPage>(context);
        addPage(catalog, "book");
        connect(catalog, &CatalogPage::bookWithMaster, this, &MainWindow::onBookWithMaster);
        bookingPage = makeQt<BookingPage>(context);
        bookingIndex = static_cast<int>(pages.size());
        addPage(bookingPage, "calendar");
        addPage(new MyAppointmentsPage(context), "list");
        addPage(new ProfilePage(context), "user");
        return;
    }
    addPage(new SchedulePage(context), "calendar");
    addPage(new AppointmentsPage(context), "list");
    addPage(new ClientsPage(context), "users");
    if (context->isAdmin()) {
        addPage(new StaffPage(context), "user");
        addPage(new CatalogPage(context), "star");
        addPage(new ServicesCatalogPage(context), "scissors");
        addPage(new MasterSettingsPage(context), "clock");
        addPage(new PaymentsPage(context), "cash");
        addPage(new StatsPage(context), "chart");
        addPage(new DataPage(context), "database");
    }
    else {
        addPage(new MasterSettingsPage(context), "clock");
        addPage(new StatsPage(context), "chart");
    }
}

void MainWindow::showPage(int index) {
    if (index < 0 || index >= static_cast<int>(pages.size())) return;
    stack->setCurrentIndex(index);
    pages[index]->refresh();
    titleLabel->setText(pages[index]->title());
}

void MainWindow::refreshUser() {
    std::shared_ptr<Person> user = context->user();
    avatar->setText(initials(user->getName()));
    userName->setText(qs(user->getName()));
    QString role = context->roleTitle();
    if (context->isClient()) {
        role += QString::fromUtf8(" · скидка %1%").arg(context->client()->getDiscountPercent());
    }
    else if (context->isMaster()) {
        role += " · " + levelText(context->master()->classify());
    }
    else {
        role += " · " + qs(context->admin()->getPosition());
    }
    userRole->setText(role);
}

void MainWindow::onNavClicked(int index) { showPage(index); }

void MainWindow::onNewBooking() {
    if (context->isClient()) {
        if (navGroup->button(bookingIndex) != nullptr) navGroup->button(bookingIndex)->setChecked(true);
        showPage(bookingIndex);
        return;
    }
    NewBookingDialog dialog(context, this);
    if (dialog.exec() == QDialog::Accepted) {
        showPage(stack->currentIndex());
        refreshUser();
    }
}

void MainWindow::onDataChanged() {
    refreshUser();
    if (reviewPrompt != nullptr) reviewPrompt->refresh();
}

void MainWindow::onLogout() {
    logout = true;
    close();
}

void MainWindow::onBookWithMaster(int masterId) {
    if (bookingPage == nullptr) return;
    if (navGroup->button(bookingIndex) != nullptr) navGroup->button(bookingIndex)->setChecked(true);
    showPage(bookingIndex);
    bookingPage->selectMaster(masterId);
}
