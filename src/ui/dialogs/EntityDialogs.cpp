#include "ui/dialogs/EntityDialogs.h"
#include "ui/app/QtOwnership.h"
#include <format>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include "ui/utils/UiUtils.h"
#include "common/config.h"
#include "exceptions/exceptions.h"

namespace {
    QVBoxLayout* buildDialogFrame(QDialog* dialog, const QString& title, const QString& hint,
        QFormLayout** form, QDialogButtonBox** buttons, const QString& okText) {
        dialog->setWindowTitle(title);
        dialog->setMinimumWidth(440);
        auto* root = new QVBoxLayout(dialog);
        root->setContentsMargins(26, 24, 26, 22);
        root->setSpacing(14);
        root->addWidget(makeLabel(title, "loginTitle"));
        if (!hint.isEmpty()) {
            QLabel* hintLabel = makeLabel(hint, "muted");
            hintLabel->setWordWrap(true);
            root->addWidget(hintLabel);
        }
        *form = makeQt<QFormLayout>();
        (*form)->setSpacing(10);
        (*form)->setLabelAlignment(Qt::AlignLeft);
        root->addLayout(*form);
        root->addStretch(1);
        *buttons = makeQt<QDialogButtonBox>();
        QPushButton* ok = makeButton(okText, "primary");
        QPushButton* cancel = makeButton(QString::fromUtf8("Отмена"), "ghost");
        (*buttons)->addButton(ok, QDialogButtonBox::AcceptRole);
        (*buttons)->addButton(cancel, QDialogButtonBox::RejectRole);
        root->addWidget(*buttons);
        QObject::connect(*buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
        QObject::connect(*buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
        return root;
    }

    QLabel* fieldLabel(const QString& text) {
        return makeLabel(text.toUpper(), "fieldLabel");
    }
}

ClientDialog::ClientDialog(Barbershop& shopValue, QWidget* parent)
    : QDialog(parent), shop(shopValue), nameEdit(makeQt<QLineEdit>()), phoneEdit(makeQt<QLineEdit>()),
        loginEdit(makeQt<QLineEdit>()), passwordEdit(makeQt<QLineEdit>()) {
    QFormLayout* form = nullptr;
    QDialogButtonBox* buttons = nullptr;
    buildDialogFrame(this, QString::fromUtf8("Новый клиент"),
        QString::fromUtf8("Клиент будет добавлен в базу, и на него можно сразу оформить запись."),
        &form, &buttons, QString::fromUtf8("Добавить"));
    nameEdit->setPlaceholderText(QString::fromUtf8("Например, Игорь Петров"));
    phoneEdit->setPlaceholderText("+375291234567");
    form->addRow(fieldLabel(QString::fromUtf8("Имя")), nameEdit);
    form->addRow(fieldLabel(QString::fromUtf8("Телефон")), phoneEdit);
    loginEdit->setPlaceholderText(QString::fromUtf8("Необязательно (по умолчанию: clientN)"));
    form->addRow(fieldLabel(QString::fromUtf8("Логин")), loginEdit);
    passwordEdit->setEchoMode(QLineEdit::Password);
    passwordEdit->setPlaceholderText(QString::fromUtf8("Необязательно (по умолчанию: %1)").arg(DEFAULT_CLIENT_CODE));
    form->addRow(fieldLabel(QString::fromUtf8("Пароль")), passwordEdit);
}

std::shared_ptr<Client> ClientDialog::createdClient() const { return created; }

void ClientDialog::accept() {
    try {
        auto client = std::make_shared<Client>(ss(nameEdit->text().trimmed()),
            ss(phoneEdit->text().trimmed()));
        if (!loginEdit->text().trimmed().isEmpty()) client->setLogin(ss(loginEdit->text().trimmed()));
        if (!passwordEdit->text().isEmpty()) client->setPassword(ss(passwordEdit->text()));
        shop += client;
        created = client;
        QDialog::accept();
    }
    catch (const BarbershopException&) {
        showError(this, shop);
    }
}

MasterDialog::MasterDialog(Barbershop& shopValue, QWidget* parent)
    : QDialog(parent), shop(shopValue), nameEdit(makeQt<QLineEdit>()), phoneEdit(makeQt<QLineEdit>()),
        loginEdit(makeQt<QLineEdit>()), passwordEdit(makeQt<QLineEdit>()), experienceSpin(makeQt<QSpinBox>()) {
    QFormLayout* form = nullptr;
    QDialogButtonBox* buttons = nullptr;
    buildDialogFrame(this, QString::fromUtf8("Новый мастер"),
        QString::fromUtf8("Рейтинг появится автоматически после первых отзывов клиентов. Услуги и график назначаются на странице «Мастера и график»."),
        &form, &buttons, QString::fromUtf8("Добавить"));
    phoneEdit->setPlaceholderText("+375291234567");
    passwordEdit->setEchoMode(QLineEdit::Password);
    passwordEdit->setPlaceholderText(QString::fromUtf8("Не короче %1 символов").arg(MIN_PASSWORD_LENGTH));
    experienceSpin->setRange(0, 60);
    experienceSpin->setSuffix(QString::fromUtf8(" лет"));
    form->addRow(fieldLabel(QString::fromUtf8("Имя")), nameEdit);
    form->addRow(fieldLabel(QString::fromUtf8("Телефон")), phoneEdit);
    form->addRow(fieldLabel(QString::fromUtf8("Логин")), loginEdit);
    form->addRow(fieldLabel(QString::fromUtf8("Пароль")), passwordEdit);
    form->addRow(fieldLabel(QString::fromUtf8("Опыт")), experienceSpin);
}

void MasterDialog::accept() {
    try {
        auto master = std::make_shared<Master>(ss(nameEdit->text().trimmed()),
            ss(phoneEdit->text().trimmed()), ss(loginEdit->text().trimmed()), ss(passwordEdit->text()),
            experienceSpin->value(), 0.0);
        shop += master;
        QDialog::accept();
    }
    catch (const BarbershopException&) {
        showError(this, shop);
    }
}

AdminDialog::AdminDialog(Barbershop& shopValue, QWidget* parent)
    : QDialog(parent), shop(shopValue), nameEdit(makeQt<QLineEdit>()), phoneEdit(makeQt<QLineEdit>()),
        loginEdit(makeQt<QLineEdit>()), passwordEdit(makeQt<QLineEdit>()), positionEdit(makeQt<QLineEdit>()) {
    QFormLayout* form = nullptr;
    QDialogButtonBox* buttons = nullptr;
    buildDialogFrame(this, QString::fromUtf8("Новый администратор"), QString(), &form, &buttons,
        QString::fromUtf8("Добавить"));
    phoneEdit->setPlaceholderText("+375291234567");
    passwordEdit->setEchoMode(QLineEdit::Password);
    passwordEdit->setPlaceholderText(QString::fromUtf8("Не короче %1 символов").arg(MIN_PASSWORD_LENGTH));
    positionEdit->setPlaceholderText(QString::fromUtf8("Например, Менеджер"));
    form->addRow(fieldLabel(QString::fromUtf8("Имя")), nameEdit);
    form->addRow(fieldLabel(QString::fromUtf8("Телефон")), phoneEdit);
    form->addRow(fieldLabel(QString::fromUtf8("Логин")), loginEdit);
    form->addRow(fieldLabel(QString::fromUtf8("Пароль")), passwordEdit);
    form->addRow(fieldLabel(QString::fromUtf8("Должность")), positionEdit);
}

void AdminDialog::accept() {
    try {
        auto admin = std::make_shared<Administrator>(ss(nameEdit->text().trimmed()),
            ss(phoneEdit->text().trimmed()), ss(loginEdit->text().trimmed()), ss(passwordEdit->text()),
            ss(positionEdit->text().trimmed()));
        shop += admin;
        QDialog::accept();
    }
    catch (const BarbershopException&) {
        showError(this, shop);
    }
}

ServiceDialog::ServiceDialog(Barbershop& shopValue, QWidget* parent)
    : QDialog(parent), shop(shopValue) {
    buildFields(QString::fromUtf8("Новая услуга"),
        QString::fromUtf8("Базовая цена умножается на коэффициент уровня мастера, если мастер не задал свою."),
        QString::fromUtf8("Добавить"));
}

ServiceDialog::ServiceDialog(Barbershop& shopValue, const std::shared_ptr<Service>& existing, QWidget* parent)
    : QDialog(parent), shop(shopValue), editing(existing) {
    buildFields(QString::fromUtf8("Изменение услуги"),
        QString::fromUtf8("Уже созданные записи сохранят прежние цену и длительность, новые будут по новым."),
        QString::fromUtf8("Сохранить"));
    nameEdit->setText(qs(existing->getName()));
    priceSpin->setValue(existing->getPrice());
    lengthSpin->setValue(existing->getLength());
}

void ServiceDialog::buildFields(const QString& title, const QString& hint, const QString& okText) {
    QFormLayout* form = nullptr;
    QDialogButtonBox* buttons = nullptr;
    buildDialogFrame(this, title, hint, &form, &buttons, okText);
    nameEdit = makeQt<QLineEdit>();
    nameEdit->setPlaceholderText(QString::fromUtf8("Например, Камуфляж бороды"));
    priceSpin = makeQt<QDoubleSpinBox>();
    priceSpin->setRange(0.0, 10000.0);
    priceSpin->setDecimals(2);
    priceSpin->setSingleStep(1.0);
    priceSpin->setSuffix(" BYN");
    priceSpin->setValue(20.0);
    lengthSpin = makeQt<QSpinBox>();
    lengthSpin->setRange(5, MAX_SERVICE_MINUTES);
    lengthSpin->setSingleStep(5);
    lengthSpin->setSuffix(QString::fromUtf8(" мин"));
    lengthSpin->setValue(30);
    form->addRow(fieldLabel(QString::fromUtf8("Название")), nameEdit);
    form->addRow(fieldLabel(QString::fromUtf8("Базовая цена")), priceSpin);
    form->addRow(fieldLabel(QString::fromUtf8("Длительность")), lengthSpin);
}

void ServiceDialog::accept() {
    try {
        if (!editing) {
            auto service = std::make_shared<Service>(ss(nameEdit->text().trimmed()),
                priceSpin->value(), lengthSpin->value());
            shop += service;
        }
        else {
            Service trial(*editing);
            trial.setName(ss(nameEdit->text().trimmed()));
            trial.setPrice(priceSpin->value());
            trial.setLength(lengthSpin->value());
            for (const auto& other : shop.getServices()) {
                if (other.get() != editing.get() && *other == trial) {
                    throw DuplicateObjectException("Услуга", trial.getName());
                }
            }
            QString question = QString::fromUtf8("Вы точно хотите сохранить изменения услуги «%1»?")
                .arg(qs(editing->getName()));
            if (const int keepOld = shop.countUpcomingWithOldTerms(trial); keepOld > 0) {
                question += QString::fromUtf8("\n\nПредстоящих записей на эту услугу: %1. У них останутся прежние "
                    "длительность и цена, новые условия получат только новые записи.").arg(keepOld);
            }
            if (!askConfirm(this, QString::fromUtf8("Изменение услуги"), question,
                QString::fromUtf8("Да, сохранить"))) {
                return;
            }
            std::string oldName = editing->getName();
            editing->setName(trial.getName());
            editing->setPrice(trial.getPrice());
            editing->setLength(trial.getLength());
            shop.log("EDIT", std::format("Service '{}' changed to '{}', {} BYN, {} min", oldName, trial.getName(),
                trial.getPrice(), trial.getLength()));
        }
        QDialog::accept();
    }
    catch (const BarbershopException&) {
        showError(this, shop);
    }
}

MasterProfileDialog::MasterProfileDialog(Barbershop& shopValue, const std::shared_ptr<Master>& masterValue,
    QWidget* parent)
    : QDialog(parent), shop(shopValue), master(masterValue), experienceSpin(makeQt<QSpinBox>()) {
    QFormLayout* form = nullptr;
    QDialogButtonBox* buttons = nullptr;
    buildDialogFrame(this, QString::fromUtf8("Стаж мастера"),
        QString::fromUtf8("Мастер: ") + qs(master->getName()) + QString::fromUtf8(". Уровень и коэффициент цены пересчитаются автоматически. Рейтинг считается только из отзывов клиентов."),
        &form, &buttons, QString::fromUtf8("Сохранить"));
    experienceSpin->setRange(0, 60);
    experienceSpin->setSuffix(QString::fromUtf8(" лет"));
    experienceSpin->setValue(master->getExperience());
    form->addRow(fieldLabel(QString::fromUtf8("Стаж")), experienceSpin);
}

void MasterProfileDialog::accept() {
    try {
        if (!askConfirm(this, QString::fromUtf8("Стаж мастера"),
            QString::fromUtf8("Вы точно хотите изменить стаж мастера «%1»?").arg(qs(master->getName())),
            QString::fromUtf8("Да, сохранить"))) {
            return;
        }
        master->setExperience(experienceSpin->value());
        shop.log("EDIT", std::format("Master '{}': experience {}", master->getName(), master->getExperience()));
        QDialog::accept();
    }
    catch (const BarbershopException&) {
        showError(this, shop);
    }
}

OfferDialog::OfferDialog(AppContext* contextValue, const std::shared_ptr<Master>& masterValue,
    const std::shared_ptr<Service>& preset, QWidget* parent)
    : QDialog(parent), context(contextValue), master(masterValue), serviceCombo(makeQt<QComboBox>()) {
    QFormLayout* form = nullptr;
    QDialogButtonBox* buttons = nullptr;
    buildDialogFrame(this, QString::fromUtf8("Услуга мастера"),
        QString::fromUtf8("Цена и длительность «Авто» означают: базовая цена × коэффициент уровня и стандартная длительность."),
        &form, &buttons, QString::fromUtf8("Сохранить"));
    for (const auto& service : context->shop().getServices()) {
        serviceCombo->addItem(qs(service->getName()) + "  ·  " + money(service->getPrice()), service->getId());
        if (preset && service->getId() == preset->getId()) serviceCombo->setCurrentIndex(serviceCombo->count() - 1);
    }
    priceSpin = makeQt<QDoubleSpinBox>();
    priceSpin->setRange(0.0, 10000.0);
    priceSpin->setDecimals(2);
    priceSpin->setSuffix(" BYN");
    priceSpin->setSpecialValueText(QString::fromUtf8("Авто"));
    durationSpin = makeQt<QSpinBox>();
    durationSpin->setRange(0, MAX_SERVICE_MINUTES);
    durationSpin->setSingleStep(5);
    durationSpin->setSuffix(QString::fromUtf8(" мин"));
    durationSpin->setSpecialValueText(QString::fromUtf8("Стандартная"));
    if (preset) {
        std::shared_ptr<MasterService> offer = master->findOffer(preset->getId());
        if (offer) {
            priceSpin->setValue(offer->getCustomPrice());
            durationSpin->setValue(offer->getCustomDuration());
        }
    }
    form->addRow(fieldLabel(QString::fromUtf8("Услуга")), serviceCombo);
    form->addRow(fieldLabel(QString::fromUtf8("Цена мастера")), priceSpin);
    form->addRow(fieldLabel(QString::fromUtf8("Длительность")), durationSpin);
}

void OfferDialog::accept() {
    try {
        std::shared_ptr<Service> service = findServiceById(context->shop(), serviceCombo->currentData().toInt());
        QString question = QString::fromUtf8("Вы точно хотите сохранить услугу «%1» для мастера «%2»?")
            .arg(qs(service->getName()), qs(master->getName()));
        if (const int keepOld = context->shop().countUpcomingWithOldTerms(*master, *service, priceSpin->value(),
            durationSpin->value()); keepOld > 0) {
            question += QString::fromUtf8("\n\nПредстоящих записей этого мастера на услугу: %1. У них останутся "
                "прежние длительность и цена, новые условия получат только новые записи.").arg(keepOld);
        }
        if (!askConfirm(this, QString::fromUtf8("Услуга мастера"), question, QString::fromUtf8("Да, сохранить"))) {
            return;
        }
        context->shop().setOffer(master, service, priceSpin->value(), durationSpin->value(), context->user());
        QDialog::accept();
    }
    catch (const InvalidDataException&) {
        showError(this, context->shop());
    }
    catch (const BarbershopException&) {
        showError(this, context->shop());
        QDialog::reject();
    }
}
