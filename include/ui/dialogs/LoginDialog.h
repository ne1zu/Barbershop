#pragma once
#include <memory>
#include <QDialog>
#include "controllers/barbershop.h"
#include "models/person.h"

class QLineEdit;
class QTabWidget;

class LoginDialog : public QDialog {
    Q_OBJECT

private:
    Barbershop& shop;
    QTabWidget* tabs;
    QLineEdit* loginEdit;
    QLineEdit* passwordEdit;
    QLineEdit* registerLogin;
    QLineEdit* registerName;
    QLineEdit* registerPhone;
    QLineEdit* registerPassword;
    QLineEdit* registerRepeat;
    std::shared_ptr<Person> person;

    QWidget* buildLoginTab();
    QWidget* buildRegisterTab();
    QWidget* buildDemoCard();

private slots:
    void onLogin();
    void onDemo();
    void onRegister();

public:
    explicit LoginDialog(Barbershop& shopValue, QWidget* parent = nullptr);
    std::shared_ptr<Person> loggedInPerson() const;
};
