#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <QApplication>
#include <QLocale>
#include <QMessageBox>
#include <QTimer>
#include "AppContext.h"
#include "LoginDialog.h"
#include "MainWindow.h"
#include "Styles.h"
#include "UiUtils.h"
#include "barbershop.h"
#include "config.h"
#include "data_storage.h"
#include "demo_data.h"
#include "exceptions/exceptions.h"

class GuardedApplication : public QApplication {
private:
    Barbershop* shopPointer;

public:
    GuardedApplication(int& argc, char** argv) : QApplication(argc, argv), shopPointer(nullptr) {}

    void setShop(Barbershop* shop) { shopPointer = shop; }

    bool notify(QObject* receiver, QEvent* event) override {
        try {
            return QApplication::notify(receiver, event);
        }
        catch (...) {
            if (shopPointer != nullptr) showError(activeWindow(), *shopPointer);
            return false;
        }
    }
};

namespace {
    Barbershop* periodicShop = nullptr;
    bool periodicEnabled = false;

    bool initializeState(Barbershop& shop, std::string& startNote) {
        std::error_code error;
        if (!std::filesystem::exists(STATE_FILE_NAME, error)) {
            fillDemoData(shop);
            startNote = "No saved state, demo data created";
            return true;
        }
        try {
            shop.replaceContent(DataStorage(STATE_FILE_NAME).load());
            startNote = std::string("State loaded from ") + STATE_FILE_NAME;
            return true;
        }
        catch (const BarbershopException&) {
            showError(nullptr, shop);
            std::string brokenName = std::string(STATE_FILE_NAME) + ".broken";
            std::filesystem::remove(brokenName, error);
            std::filesystem::rename(STATE_FILE_NAME, brokenName, error);
            fillDemoData(shop);
            QMessageBox::information(nullptr, QString::fromUtf8("Запуск с демо-данными"),
                QString::fromUtf8("Файл %1 не удалось прочитать, поэтому программа запущена с демо-данными.\n\n"
                    "Повреждённый файл сохранён как %1.broken, дальше данные будут сохраняться автоматически в новый файл.")
                .arg(STATE_FILE_NAME));
            startNote = "The state file could not be loaded, it was renamed, demo data created";
            return true;
        }
    }

    void autoSaveState(const Barbershop& shop, const char* reason) {
        try {
            DataStorage(STATE_FILE_NAME).save(shop);
            shop.log("AUTOSAVE", std::string("State saved to ") + STATE_FILE_NAME + " (" + reason + ")");
        }
        catch (const BarbershopException&) {
            showError(nullptr, shop);
        }
    }

    void periodicSave() {
        if (!periodicEnabled || periodicShop == nullptr) return;
        try {
            DataStorage(STATE_FILE_NAME).save(*periodicShop);
        }
        catch (const BarbershopException&) {
            periodicShop->log("ERROR", "Periodic auto-save failed");
        }
    }
}

int main(int argc, char* argv[]) {
    GuardedApplication app(argc, argv);
    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Belarus));
    app.setStyle("Fusion");
    app.setPalette(Style::darkPalette());
    app.setStyleSheet(Style::sheet());

    Barbershop shop(ss(QString::fromUtf8("Барбершоп «Острое лезвие»")), ss(QString::fromUtf8("Минск, ул. Гинтовта, 5")));
    app.setShop(&shop);

    std::string startNote;
    bool autoSaveEnabled = false;
    try {
        autoSaveEnabled = initializeState(shop, startNote);
    }
    catch (...) {
        showError(nullptr, shop);
        return 1;
    }
    shop.setJournal(LOG_FILE_NAME);
    shop.log("START", startNote);

    periodicShop = &shop;
    periodicEnabled = autoSaveEnabled;
    QTimer saveTimer;
    saveTimer.setInterval(30000);
    QObject::connect(&saveTimer, &QTimer::timeout, &app, &periodicSave);
    saveTimer.start();

    while (true) {
        LoginDialog login(shop);
        if (login.exec() != QDialog::Accepted) break;

        AppContext context(shop, login.loggedInPerson());
        MainWindow window(&context);
        window.show();
        app.exec();
        if (autoSaveEnabled) autoSaveState(shop, "logout");
        if (!window.logoutRequested()) break;
    }

    periodicEnabled = false;
    if (autoSaveEnabled) autoSaveState(shop, "exit");
    shop.log("EXIT", "Program finished");
    return 0;
}
