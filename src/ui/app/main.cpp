#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <QApplication>
#include <QLocale>
#include <QTimer>
#include "ui/app/AppContext.h"
#include "ui/dialogs/LoginDialog.h"
#include "ui/app/MainWindow.h"
#include "ui/utils/Styles.h"
#include "ui/utils/UiUtils.h"
#include "controllers/barbershop.h"
#include "common/config.h"
#include "storage/data_storage.h"
#include "storage/demo_data.h"
#include "exceptions/exceptions.h"

class GuardedApplication : public QApplication {
private:
    Barbershop* shopPointer = nullptr;

public:
    GuardedApplication(int& argc, char** argv) : QApplication(argc, argv) {}

    void setShop(Barbershop* shop) { shopPointer = shop; }

    bool notify(QObject* receiver, QEvent* event) override {
        try {
            return QApplication::notify(receiver, event);
        }
        catch (...) { // NOSONAR: last-resort handler, nothing may escape from the UI
            if (shopPointer != nullptr) showError(activeWindow(), *shopPointer);
            return false;
        }
    }
};

namespace {
    void initializeState(Barbershop& shop, std::string& startNote) {
        std::error_code error;
        if (!std::filesystem::exists(STATE_FILE_NAME, error)) {
            fillDemoData(shop);
            startNote = "No saved state, demo data created";
            return;
        }
        try {
            shop.replaceContent(DataStorage(STATE_FILE_NAME).load());
            startNote = std::string("State loaded from ") + STATE_FILE_NAME;
        }
        catch (const BarbershopException&) {
            showError(nullptr, shop);
            const std::filesystem::path brokenPath = std::filesystem::path(STATE_FILE_NAME).concat(".broken");
            std::filesystem::remove(brokenPath, error);
            std::filesystem::rename(STATE_FILE_NAME, brokenPath, error);
            fillDemoData(shop);
            showWarning(nullptr, QString::fromUtf8("Запуск с демо-данными"),
                QString::fromUtf8("Файл %1 не удалось прочитать, поэтому программа запущена с демо-данными.\n\n"
                    "Повреждённый файл сохранён как %1.broken, дальше данные будут сохраняться автоматически в новый файл.")
                .arg(STATE_FILE_NAME));
            startNote = "The state file could not be loaded, it was renamed, demo data created";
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

    void periodicSave(const Barbershop& shop) {
        try {
            DataStorage(STATE_FILE_NAME).save(shop);
        }
        catch (const BarbershopException&) {
            shop.log("ERROR", "Periodic auto-save failed");
        }
    }
}

int main(int argc, char* argv[]) {
    GuardedApplication app(argc, argv);
    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Belarus));
    QApplication::setStyle("Fusion");
    QApplication::setPalette(Style::darkPalette());
    app.setStyleSheet(Style::sheet());

    Barbershop shop(ss(QString::fromUtf8("Барбершоп «Острое лезвие»")), ss(QString::fromUtf8("Минск, ул. Гинтовта, 5")));
    app.setShop(&shop);

    std::string startNote;
    try {
        initializeState(shop, startNote);
    }
    catch (...) {
        showError(nullptr, shop);
        return 1;
    }
    shop.setJournal(LOG_FILE_NAME);
    shop.log("START", startNote);

    QTimer saveTimer;
    saveTimer.setInterval(30000);
    QObject::connect(&saveTimer, &QTimer::timeout, &app, [&shop]() { periodicSave(shop); });
    saveTimer.start();

    bool running = true;
    while (running) {
        LoginDialog login(shop);
        if (login.exec() != QDialog::Accepted) {
            running = false;
            continue;
        }
        AppContext context(shop, login.loggedInPerson());
        MainWindow window(&context);
        window.show();
        QApplication::exec();
        autoSaveState(shop, "logout");
        running = window.logoutRequested();
    }

    saveTimer.stop();
    autoSaveState(shop, "exit");
    shop.log("EXIT", "Program finished");
    return 0;
}
