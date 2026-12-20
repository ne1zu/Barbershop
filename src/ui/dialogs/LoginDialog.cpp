#include "ui/dialogs/LoginDialog.h"
#include "ui/app/QtOwnership.h"
#include <array>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>
#include "ui/app/AppContext.h"
#include "common/config.h"
#include "ui/utils/UiUtils.h"
#include "exceptions/exceptions.h"

namespace {
    QWidget* labeled(const QString& title, QLineEdit* edit) {
        auto* box = makeQt<QWidget>();
        auto* layout = new QVBoxLayout(box);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(6);
        layout->addWidget(makeLabel(title.toUpper(), "fieldLabel"));
        layout->addWidget(edit);
        return box;
    }
}

LoginDialog::LoginDialog(Barbershop& shopValue, QWidget* parent)
    : QDialog(parent), shop(shopValue), tabs(makeQt<QTabWidget>()) {
    setWindowTitle(QString::fromUtf8("Вход — ") + qs(shop.getName()));
    setFixedSize(1080, 700);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* hero = makeQt<QFrame>();
    hero->setObjectName("heroPanel");
    hero->setFixedWidth(340);
    auto* heroLayout = new QVBoxLayout(hero);
    heroLayout->setContentsMargins(36, 44, 36, 36);
    heroLayout->setSpacing(10);
    QLabel* logo = makeLabel(QString::fromUtf8("ОЛ"), "heroLogo");
    logo->setFixedSize(64, 64);
    logo->setAlignment(Qt::AlignCenter);
    heroLayout->addWidget(logo);
    heroLayout->addSpacing(14);
    QLabel* title = makeLabel(qs(shop.getName()), "heroTitle");
    title->setWordWrap(true);
    heroLayout->addWidget(title);
    QLabel* address = makeLabel(qs(shop.getAddress()), "heroText");
    heroLayout->addWidget(address);
    heroLayout->addSpacing(22);
    QLabel* about = makeLabel(QString::fromUtf8(
        "Онлайн-запись, журнал мастеров, умный подбор времени и учёт клиентов — всё в одном месте."), "heroText");
    about->setWordWrap(true);
    heroLayout->addWidget(about);
    heroLayout->addStretch(1);
    heroLayout->addWidget(makeLabel(QString::fromUtf8("Премиальный груминг · CRM"), "mutedSmall"));
    root->addWidget(hero);

    auto* right = makeQt<QWidget>();
    auto* rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(40, 36, 40, 28);
    rightLayout->setSpacing(12);
    rightLayout->addWidget(makeLabel(QString::fromUtf8("Добро пожаловать"), "loginTitle"));
    rightLayout->addWidget(makeLabel(QString::fromUtf8("Введите логин и пароль: система сама определит вашу роль."), "muted"));

    tabs->addTab(buildLoginTab(), QString::fromUtf8("Вход"));
    tabs->addTab(buildRegisterTab(), QString::fromUtf8("Регистрация"));
    rightLayout->addWidget(tabs);
    rightLayout->addStretch(1);
    root->addWidget(right, 1);
}

std::shared_ptr<Person> LoginDialog::loggedInPerson() const { return person; }

QWidget* LoginDialog::buildLoginTab() {
    auto* page = makeQt<QWidget>();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 20, 0, 0);
    layout->setSpacing(14);
    loginEdit = makeQt<QLineEdit>();
    loginEdit->setPlaceholderText(QString::fromUtf8("Ваш логин"));
    passwordEdit = makeQt<QLineEdit>();
    passwordEdit->setEchoMode(QLineEdit::Password);
    passwordEdit->setPlaceholderText(QString::fromUtf8("Пароль"));
    layout->addWidget(labeled(QString::fromUtf8("Логин"), loginEdit));
    layout->addWidget(labeled(QString::fromUtf8("Пароль"), passwordEdit));
    QPushButton* button = makeButton(QString::fromUtf8("Войти"), "primary");
    button->setAutoDefault(false);
    button->setMinimumHeight(44);
    layout->addWidget(button);
    layout->addWidget(buildDemoCard());
    layout->addStretch(1);
    connect(button, &QPushButton::clicked, this, &LoginDialog::onLogin);
    connect(loginEdit, &QLineEdit::returnPressed, passwordEdit, static_cast<void (QWidget::*)()>(&QWidget::setFocus));
    connect(passwordEdit, &QLineEdit::returnPressed, this, &LoginDialog::onLogin);
    return page;
}

QWidget* LoginDialog::buildRegisterTab() {
    auto* page = makeQt<QWidget>();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 20, 0, 0);
    layout->setSpacing(14);
    registerLogin = makeQt<QLineEdit>();
    registerLogin->setPlaceholderText(QString::fromUtf8("Латинские буквы, цифры или «_», 3–20 символов"));
    registerName = makeQt<QLineEdit>();
    registerName->setPlaceholderText(QString::fromUtf8("Имя и фамилия"));
    registerPhone = makeQt<QLineEdit>();
    registerPhone->setPlaceholderText("+375291234567");
    registerPassword = makeQt<QLineEdit>();
    registerPassword->setEchoMode(QLineEdit::Password);
    registerPassword->setPlaceholderText(QString::fromUtf8("Не короче %1 символов").arg(MIN_PASSWORD_LENGTH));
    registerRepeat = makeQt<QLineEdit>();
    registerRepeat->setEchoMode(QLineEdit::Password);
    registerRepeat->setPlaceholderText(QString::fromUtf8("Повторите пароль"));
    layout->addWidget(labeled(QString::fromUtf8("Логин"), registerLogin));
    layout->addWidget(labeled(QString::fromUtf8("Имя"), registerName));
    layout->addWidget(labeled(QString::fromUtf8("Телефон"), registerPhone));
    layout->addWidget(labeled(QString::fromUtf8("Пароль"), registerPassword));
    layout->addWidget(labeled(QString::fromUtf8("Повтор пароля"), registerRepeat));
    QPushButton* button = makeButton(QString::fromUtf8("Зарегистрироваться"), "primary");
    button->setAutoDefault(false);
    button->setMinimumHeight(44);
    layout->addWidget(button);
    layout->addStretch(1);
    connect(button, &QPushButton::clicked, this, &LoginDialog::onRegister);
    connect(registerRepeat, &QLineEdit::returnPressed, this, &LoginDialog::onRegister);
    return page;
}

QWidget* LoginDialog::buildDemoCard() {
    struct DemoUser {
        const char* title;
        const char* login;
        const char* password;
    };
    static const std::array<DemoUser, 12> users = {{
        { "Админ Ольга", "admin", "admin123" },
        { "Мастер Алексей", "alex", "alex123" },
        { "Мастер Иван", "ivan", "ivan123" },
        { "Мастер Максим", "max", "max12345" },
        { "Мастер Артём", "artem", "artem123" },
        { "Мастер Денис", "denis", "denis123" },
        { "Мастер Никита", "nikita", "nikita123" },
        { "Мастер Роман", "roman", "roman123" },
        { "Мастер Кирилл", "kirill", "kirill123" },
        { "Клиент Дмитрий", "dmitry", "dmitry111" },
        { "Клиент Олег", "oleg", "oleg111" },
        { "Клиент Павел", "pavel", "pavel111" }
    }};
    auto* card = makeQt<QFrame>();
    card->setObjectName("card");
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 16);
    layout->setSpacing(10);
    layout->addWidget(makeLabel(QString::fromUtf8("ДЕМО-ДАННЫЕ ДЛЯ БЫСТРОГО ВХОДА"), "mutedSmall"));
    QLabel* hint = makeLabel(QString::fromUtf8("Нажмите на кнопку — вход выполнится сразу. "
        "Пароль мастера: логин + 123 (alex123, ivan123, max12345 ...), администратора: admin123, клиентов: логин + 111 (dmitry111, pavel111 ...).")
        , "mutedSmall");
    hint->setWordWrap(true);
    layout->addWidget(hint);
    auto* grid = makeQt<QGridLayout>();
    grid->setSpacing(8);
    int position = 0;
    for (const DemoUser& user : users) {
        QPushButton* button = makeButton(QString::fromUtf8(user.title), "ghost");
        button->setAutoDefault(false);
        button->setProperty("login", QString::fromUtf8(user.login));
        button->setProperty("password", QString::fromUtf8(user.password));
        connect(button, &QPushButton::clicked, this, &LoginDialog::onDemo);
        grid->addWidget(button, position / 4, position % 4);
        ++position;
    }
    layout->addLayout(grid);
    return card;
}

void LoginDialog::onDemo() {
    const QObject* source = sender();
    if (source == nullptr) return;
    try {
        person = shop.loginUser(ss(source->property("login").toString()), ss(source->property("password").toString()));
        accept();
    }
    catch (const BarbershopException&) {
        showError(this, shop);
    }
}

void LoginDialog::onLogin() {
    try {
        person = shop.loginUser(ss(loginEdit->text().trimmed()), ss(passwordEdit->text()));
        accept();
    }
    catch (const BarbershopException&) {
        showError(this, shop);
    }
}

void LoginDialog::onRegister() {
    try {
        if (registerPassword->text() != registerRepeat->text()) {
            throw InvalidDataException("пароль", "пароли не совпадают");
        }
        auto client = std::make_shared<Client>(ss(registerName->text().trimmed()),
            ss(registerPhone->text().trimmed()));
        client->setLogin(ss(registerLogin->text().trimmed()));
        client->setPassword(ss(registerPassword->text()));
        shop += client;
        person = client;
        accept();
    }
    catch (const BarbershopException&) {
        showError(this, shop);
    }
}
