#include "ui/widgets/BookingPanel.h"
#include "ui/app/QtOwnership.h"
#include <algorithm>
#include <QButtonGroup>
#include <QComboBox>
#include <QCompleter>
#include <QDateEdit>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QTime>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>
#include "ui/dialogs/EntityDialogs.h"
#include "ui/utils/UiUtils.h"
#include "common/config.h"
#include "exceptions/exceptions.h"
#include "common/utils.h"

namespace {
    // «Любое» или время ЧЧ:ММ: из списка или вписанное вручную, с любыми минутами.
    int parseDesiredMinute(const QString& text) {
        const QString value = text.trimmed();
        if (value.isEmpty() || value == QString::fromUtf8("Любое")) return -1;
        const QTime time = QTime::fromString(QString(value).replace('.', ':'), "H:mm");
        if (!time.isValid()) {
            throw InvalidDataException("желаемое время", "введите время в формате ЧЧ:ММ или выберите «Любое»");
        }
        return time.hour() * 60 + time.minute();
    }

    struct TabShell {
        QWidget* page;
        QVBoxLayout* layout;
        QFrame* card;
        QGridLayout* form;
    };

    TabShell makeTabShell() {
        TabShell shell{};
        shell.page = makeQt<QWidget>();
        shell.layout = new QVBoxLayout(shell.page);
        shell.layout->setContentsMargins(0, 14, 0, 0);
        shell.layout->setSpacing(14);
        shell.card = makeCard();
        shell.form = new QGridLayout(shell.card);
        shell.form->setContentsMargins(20, 18, 20, 18);
        shell.form->setHorizontalSpacing(16);
        shell.form->setVerticalSpacing(8);
        return shell;
    }
}

BookingPanel::BookingPanel(AppContext* contextValue, bool staffModeValue, QWidget* parent)
    : QWidget(parent), context(contextValue), staffMode(staffModeValue), clientRow(makeQt<QWidget>()),
        clientCombo(makeQt<QComboBox>()), tabs(makeQt<QTabWidget>()) {
    auto* root = makeScrollContent(this, QMargins(0, 0, 0, 0), 14);

    bannerLabel = makeLabel(QString::fromUtf8("Онлайн-запись для вашего аккаунта недоступна. Обратитесь к администратору барбершопа."),
        "dangerBanner");
    bannerLabel->setWordWrap(true);
    bannerLabel->setVisible(false);
    root->addWidget(bannerLabel);

    auto* clientLayout = new QHBoxLayout(clientRow);
    clientLayout->setContentsMargins(0, 0, 0, 0);
    clientLayout->setSpacing(10);
    clientLayout->addWidget(makeLabel(QString::fromUtf8("КЛИЕНТ"), "fieldLabel"));
    clientCombo->setEditable(true);
    clientCombo->setInsertPolicy(QComboBox::NoInsert);
    clientCombo->setMinimumWidth(320);
    clientCombo->completer()->setFilterMode(Qt::MatchContains);
    clientCombo->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    clientLayout->addWidget(clientCombo, 1);
    QPushButton* newClientButton = makeButton(QString::fromUtf8("+ Новый клиент"), "ghost");
    clientLayout->addWidget(newClientButton);
    clientRow->setVisible(staffMode);
    root->addWidget(clientRow);

    tabs->addTab(buildManualTab(), QString::fromUtf8("Выбрать время"));
    tabs->addTab(buildSmartTab(), QString::fromUtf8("Умный подбор"));
    root->addWidget(tabs, 1);

    connect(newClientButton, &QPushButton::clicked, this, &BookingPanel::onNewClient);
    connect(clientCombo, &QComboBox::currentIndexChanged, this, &BookingPanel::onClientChanged);
    connect(masterCombo, &QComboBox::currentIndexChanged, this, &BookingPanel::onMasterChanged);
    connect(serviceCombo, &QComboBox::currentIndexChanged, this, &BookingPanel::onServiceChanged);
    connect(dateEdit, &QDateEdit::dateChanged, this, &BookingPanel::onDateChanged);
    connect(slotGroup, &QButtonGroup::idClicked, this, &BookingPanel::onSlotChosen);
    connect(smartService, &QComboBox::currentIndexChanged, this, &BookingPanel::onSmartServiceChanged);
    connect(optionGroup, &QButtonGroup::idClicked, this, &BookingPanel::onOptionChosen);
    connect(tabs, &QTabWidget::currentChanged, this, &BookingPanel::onTabChanged);

    refresh();
}

Barbershop& BookingPanel::shop() const { return context->shop(); }

QWidget* BookingPanel::buildManualTab() {
    const TabShell shell = makeTabShell();
    QWidget* page = shell.page;
    auto* layout = shell.layout;
    QFrame* card = shell.card;
    auto* form = shell.form;
    masterCombo = makeQt<QComboBox>();
    serviceCombo = makeQt<QComboBox>();
    dateEdit = makeQt<QDateEdit>(QDate::currentDate());
    dateEdit->setCalendarPopup(true);
    dateEdit->setDisplayFormat("dd.MM.yyyy");
    dateEdit->setMinimumDate(QDate::currentDate());
    form->addWidget(makeLabel(QString::fromUtf8("МАСТЕР"), "fieldLabel"), 0, 0);
    form->addWidget(makeLabel(QString::fromUtf8("УСЛУГА"), "fieldLabel"), 0, 1);
    form->addWidget(makeLabel(QString::fromUtf8("ДАТА"), "fieldLabel"), 0, 2);
    form->addWidget(masterCombo, 1, 0);
    form->addWidget(serviceCombo, 1, 1);
    form->addWidget(dateEdit, 1, 2);
    form->setColumnStretch(0, 2);
    form->setColumnStretch(1, 3);
    form->setColumnStretch(2, 1);
    infoLabel = makeLabel(QString(), "muted");
    infoLabel->setWordWrap(true);
    form->addWidget(infoLabel, 2, 0, 1, 3);
    layout->addWidget(card);

    QFrame* slotsCard = makeCard();
    auto* slotsOuter = new QVBoxLayout(slotsCard);
    slotsOuter->setContentsMargins(20, 18, 20, 18);
    slotsOuter->setSpacing(10);
    slotsOuter->addWidget(makeLabel(QString::fromUtf8("Свободное время"), "sectionTitle"));
    slotsHint = makeLabel(QString(), "muted");
    slotsHint->setWordWrap(true);
    slotsOuter->addWidget(slotsHint);
    slotsHost = makeQt<QWidget>();
    slotsLayout = new QGridLayout(slotsHost);
    slotsLayout->setContentsMargins(0, 0, 0, 0);
    slotsLayout->setSpacing(8);
    slotsOuter->addWidget(slotsHost);
    slotGroup = new QButtonGroup(this);
    slotGroup->setExclusive(true);
    layout->addWidget(slotsCard);

    bookButton = makeButton(QString::fromUtf8("Выберите время"), "primary");
    bookButton->setProperty("kind", "primary");
    bookButton->setMinimumHeight(44);
    bookButton->setEnabled(false);
    connect(bookButton, &QPushButton::clicked, this, &BookingPanel::onBook);
    layout->addWidget(bookButton);
    layout->addStretch(1);
    return page;
}

QWidget* BookingPanel::buildSmartTab() {
    const TabShell shell = makeTabShell();
    QWidget* page = shell.page;
    auto* layout = shell.layout;
    QFrame* card = shell.card;
    auto* form = shell.form;
    smartService = makeQt<QComboBox>();
    smartMaster = makeQt<QComboBox>();
    daysSpin = makeQt<QSpinBox>();
    daysSpin->setRange(1, MAX_SEARCH_DAYS);
    daysSpin->setValue(7);
    daysSpin->setSuffix(QString::fromUtf8(" дн."));
    timeCombo = makeQt<QComboBox>();
    timeCombo->setMaxVisibleItems(12);
    timeCombo->setEditable(true);
    timeCombo->setInsertPolicy(QComboBox::NoInsert);
    timeCombo->lineEdit()->setMaxLength(8);
    timeCombo->lineEdit()->setPlaceholderText(QString::fromUtf8("ЧЧ:ММ"));
    populateSmartTimes();
    form->addWidget(makeLabel(QString::fromUtf8("УСЛУГА"), "fieldLabel"), 0, 0);
    form->addWidget(makeLabel(QString::fromUtf8("МАСТЕР"), "fieldLabel"), 0, 1);
    form->addWidget(makeLabel(QString::fromUtf8("ИСКАТЬ ВПЕРЁД"), "fieldLabel"), 0, 2);
    form->addWidget(makeLabel(QString::fromUtf8("ЖЕЛАЕМОЕ ВРЕМЯ"), "fieldLabel"), 0, 3);
    form->addWidget(smartService, 1, 0);
    form->addWidget(smartMaster, 1, 1);
    form->addWidget(daysSpin, 1, 2);
    // Стиль приложения не рисует стрелку у списка, поэтому рядом отдельная кнопка, открывающая список.
    QWidget* timeBox = makeQt<QWidget>();
    auto* timeLayout = new QHBoxLayout(timeBox);
    timeLayout->setContentsMargins(0, 0, 0, 0);
    timeLayout->setSpacing(6);
    QPushButton* timeButton = makeButton(QString::fromUtf8("▾"), "ghost");
    timeButton->setFixedWidth(46);
    timeButton->setStyleSheet("padding: 0px;");
    timeButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    timeButton->setToolTip(QString::fromUtf8("Выбрать время из списка"));
    timeLayout->addWidget(timeCombo, 1);
    timeLayout->addWidget(timeButton);
    connect(timeButton, &QPushButton::clicked, timeCombo, &QComboBox::showPopup);
    form->addWidget(timeBox, 1, 3);
    form->setColumnStretch(0, 3);
    form->setColumnStretch(1, 3);
    form->setColumnStretch(2, 1);
    form->setColumnStretch(3, 1);
    QLabel* explain = makeLabel(QString::fromUtf8(
        "Система сравнит свободное время всех подходящих мастеров и покажет 5 лучших вариантов. "
        "Score (0-100) учитывает близость к желаемому времени, скорость записи, рейтинг мастера, "
        "плотность графика и цену."), "mutedSmall");
    explain->setWordWrap(true);
    form->addWidget(explain, 2, 0, 1, 4);
    QPushButton* findButton = makeButton(QString::fromUtf8("Подобрать время"), "primary");
    findButton->setMinimumHeight(40);
    form->addWidget(findButton, 3, 0, 1, 4);
    connect(findButton, &QPushButton::clicked, this, &BookingPanel::onFind);
    layout->addWidget(card);

    auto* results = makeQt<QWidget>();
    resultsLayout = new QVBoxLayout(results);
    resultsLayout->setContentsMargins(0, 0, 0, 0);
    resultsLayout->setSpacing(10);
    layout->addWidget(results);
    optionGroup = new QButtonGroup(this);
    layout->addStretch(1);
    return page;
}

void BookingPanel::selectComboById(QComboBox* combo, int id) const {
    for (int i = 0; i < combo->count(); ++i) {
        if (combo->itemData(i).toInt() == id) {
            combo->setCurrentIndex(i);
            return;
        }
    }
}

std::shared_ptr<Client> BookingPanel::currentClient() const {
    if (!staffMode) return context->client();
    int index = clientCombo->findText(clientCombo->currentText());
    if (index < 0) return nullptr;
    return findClientById(shop(), clientCombo->itemData(index).toInt());
}

std::shared_ptr<Master> BookingPanel::currentMaster() const {
    if (masterCombo->currentIndex() < 0) return nullptr;
    return findMasterById(shop(), masterCombo->currentData().toInt());
}

std::shared_ptr<Service> BookingPanel::currentService() const {
    if (serviceCombo->currentIndex() < 0) return nullptr;
    return findServiceById(shop(), serviceCombo->currentData().toInt());
}

void BookingPanel::populateClients() {
    int keep = -1;
    if (const std::shared_ptr<Client> selected = currentClient(); selected) keep = selected->getId();
    clientCombo->clear();
    for (const auto& client : shop().getClients()) {
        QString text = qs(client->getName()) + "  —  " + qs(client->getPhone());
        if (client->isBanned()) text += QString::fromUtf8("  (заблокирован)");
        clientCombo->addItem(text, client->getId());
    }
    clientCombo->setCurrentIndex(-1);
    clientCombo->lineEdit()->setPlaceholderText(QString::fromUtf8("Начните вводить имя или телефон клиента"));
    if (keep >= 0) selectComboById(clientCombo, keep);
}

void BookingPanel::populateMasters(QComboBox* combo, bool includeAny) const {
    int keep = combo->currentIndex() >= 0 ? combo->currentData().toInt() : -1;
    combo->clear();
    if (includeAny) combo->addItem(QString::fromUtf8("Любой мастер"), -1);
    for (const auto& master : shop().getMasters()) {
        if (context->isMaster() && master.get() != context->master().get()) continue;
        combo->addItem(qs(master->getName()) + "  ·  " + levelText(master->classify()), master->getId());
    }
    if (keep >= 0) selectComboById(combo, keep);
    if (combo->currentIndex() < 0 && combo->count() > 0) combo->setCurrentIndex(0);
    combo->setEnabled(!context->isMaster());
}

void BookingPanel::populateManualServices() {
    int keep = serviceCombo->currentIndex() >= 0 ? serviceCombo->currentData().toInt() : -1;
    serviceCombo->clear();
    if (const std::shared_ptr<Master> master = currentMaster(); master) {
        for (const auto& offer : master->getOffers()) {
            std::shared_ptr<Service> service = offer->getService();
            serviceCombo->addItem(qs(service->getName()) + "  ·  " + money(master->calculatePrice(*service))
                + "  ·  " + QString::fromUtf8("%1 мин").arg(master->calculateDuration(*service)), service->getId());
        }
    }
    if (keep >= 0) selectComboById(serviceCombo, keep);
    if (serviceCombo->currentIndex() < 0 && serviceCombo->count() > 0) serviceCombo->setCurrentIndex(0);
}

void BookingPanel::populateSmartServices() {
    int keep = smartService->currentIndex() >= 0 ? smartService->currentData().toInt() : -1;
    smartService->clear();
    for (const auto& service : shop().getServices()) {
        bool offered = false;
        for (const auto& master : shop().getMasters()) {
            if (context->isMaster() && master.get() != context->master().get()) continue;
            if (master->canPerform(*service)) offered = true;
        }
        if (offered) smartService->addItem(qs(service->getName()), service->getId());
    }
    if (keep >= 0) selectComboById(smartService, keep);
    if (smartService->currentIndex() < 0 && smartService->count() > 0) smartService->setCurrentIndex(0);
}

void BookingPanel::populateSmartMasters() {
    smartMaster->clear();
    smartMaster->addItem(QString::fromUtf8("Любой мастер"), -1);
    if (smartService->currentIndex() < 0) return;
    std::shared_ptr<Service> service = findServiceById(shop(), smartService->currentData().toInt());
    if (!service) return;
    for (const auto& master : shop().getMasters()) {
        if (context->isMaster() && master.get() != context->master().get()) continue;
        if (!master->canPerform(*service)) continue;
        smartMaster->addItem(qs(master->getName()) + "  ·  " + money(master->calculatePrice(*service)), master->getId());
    }
    if (context->isMaster() && smartMaster->count() > 1) smartMaster->setCurrentIndex(1);
}

// Желаемое время: «Любое» и все начала слотов с шагом сетки в пределах рабочих часов мастеров.
void BookingPanel::populateSmartTimes() {
    const QString keep = timeCombo->count() > 0 ? timeCombo->currentText() : QString();
    int from = DEFAULT_WORK_START;
    int to = DEFAULT_WORK_END;
    if (shop().getMasters().getCount() > 0) {
        from = 24 * 60;
        to = 0;
        for (const auto& master : shop().getMasters()) {
            from = std::min(from, master->getWorkStart());
            to = std::max(to, master->getWorkEnd());
        }
    }
    timeCombo->clear();
    timeCombo->addItem(QString::fromUtf8("Любое"), -1);
    for (int minute = from; minute < to; minute += GRID_STEP_MINUTES) {
        timeCombo->addItem(formatClock(minute), minute);
    }
    const int index = timeCombo->findText(keep);
    if (index >= 0 || keep.isEmpty()) timeCombo->setCurrentIndex(std::max(index, 0));
    else timeCombo->setEditText(keep);
}

void BookingPanel::syncSmartWithManual() {
    std::shared_ptr<Master> manual = currentMaster();
    std::shared_ptr<Service> manualService = currentService();
    updating = true;
    if (manualService) selectComboById(smartService, manualService->getId());
    populateSmartMasters();
    if (manual && !context->isMaster()) selectComboById(smartMaster, manual->getId());
    updating = false;
}

void BookingPanel::onTabChanged(int index) {
    if (index != 1) return;
    syncSmartWithManual();
    clearOptions();
}

void BookingPanel::refresh() {
    updating = true;
    populateClients();
    populateMasters(masterCombo, false);
    populateManualServices();
    populateSmartServices();
    populateSmartMasters();
    populateSmartTimes();
    updating = false;

    bool banned = !staffMode && context->client() && context->client()->isBanned();
    bannerLabel->setVisible(banned);
    tabs->setEnabled(!banned);

    updateSlots();
}

void BookingPanel::presetClient(const std::shared_ptr<Client>& client) {
    if (!client) return;
    updating = true;
    selectComboById(clientCombo, client->getId());
    updating = false;
    updateSlots();
}

void BookingPanel::selectMaster(int masterId) {
    updating = true;
    selectComboById(masterCombo, masterId);
    populateManualServices();
    updating = false;
    tabs->setCurrentIndex(0);
    updateSlots();
}

void BookingPanel::presetSlot(int masterId, const QDate& date, int minuteOfDay) {
    updating = true;
    selectComboById(masterCombo, masterId);
    populateManualServices();
    if (date >= dateEdit->minimumDate()) dateEdit->setDate(date);
    updating = false;
    desiredMinute = minuteOfDay;
    tabs->setCurrentIndex(0);
    updateSlots();
}

void BookingPanel::onClientChanged() {
    if (!updating) updateSlots();
}

void BookingPanel::onNewClient() {
    ClientDialog dialog(shop(), this);
    if (dialog.exec() != QDialog::Accepted) return;
    std::shared_ptr<Client> client = dialog.createdClient();
    populateClients();
    if (client) selectComboById(clientCombo, client->getId());
}

void BookingPanel::onMasterChanged() {
    if (updating) return;
    updating = true;
    populateManualServices();
    updating = false;
    updateSlots();
}

void BookingPanel::onServiceChanged() {
    if (!updating) updateSlots();
}

void BookingPanel::onDateChanged() {
    if (!updating) updateSlots();
}

void BookingPanel::clearSlots() {
    const QList<QAbstractButton*> old = slotGroup->buttons();
    for (QAbstractButton* button : old) slotGroup->removeButton(button);
    clearLayout(slotsLayout);
    times.clear();
    selectedSlot = -1;
    bookButton->setEnabled(false);
    bookButton->setText(QString::fromUtf8("Выберите время"));
}

void BookingPanel::updateSlots() {
    clearSlots();
    std::shared_ptr<Master> master = currentMaster();
    std::shared_ptr<Service> service = currentService();
    if (!master || !service) {
        infoLabel->setText(QString());
        slotsHint->setText(QString::fromUtf8("Выберите мастера и услугу."));
        slotsHint->setVisible(true);
        return;
    }
    std::shared_ptr<Client> client = currentClient();
    double price = master->calculatePrice(*service);
    int duration = master->calculateDuration(*service);
    QString info = QString::fromUtf8("Цена: %1  ·  длительность: %2 мин").arg(money(price)).arg(duration);
    if (client && client->getDiscountPercent() > 0) {
        info += QString::fromUtf8("  ·  скидка клиента %1%, к оплате %2")
            .arg(client->getDiscountPercent()).arg(money(roundMoney(price * client->getPriceFactor())));
    }
    infoLabel->setText(info);

    DateTime day = toDateTime(dateEdit->date());
    if (master->getDayOff() == day.dayOfWeek()) {
        slotsHint->setText(QString::fromUtf8("У мастера в этот день выходной (%1). Выберите другую дату.")
            .arg(weekdayName(day.dayOfWeek())));
        slotsHint->setVisible(true);
        return;
    }
    times = findFreeStartTimes(shop(), *master, client.get(), day, duration);
    if (times.empty()) {
        slotsHint->setText(QString::fromUtf8("На эту дату свободного времени нет. Попробуйте другой день или умный подбор."));
        slotsHint->setVisible(true);
        return;
    }
    slotsHint->setVisible(false);
    const int columns = 7;
    int preferred = -1;
    for (int i = 0; i < static_cast<int>(times.size()); ++i) {
        auto* chip = makeQt<QPushButton>(formatClock(times[i].minuteOfDay()));
        chip->setObjectName("chip");
        chip->setCheckable(true);
        chip->setCursor(Qt::PointingHandCursor);
        slotGroup->addButton(chip, i);
        slotsLayout->addWidget(chip, i / columns, i % columns);
        if (times[i].minuteOfDay() == desiredMinute) preferred = i;
    }
    if (preferred >= 0) {
        slotGroup->button(preferred)->setChecked(true);
        onSlotChosen(preferred);
    }
}

void BookingPanel::onSlotChosen(int index) {
    if (index < 0 || index >= static_cast<int>(times.size())) return;
    selectedSlot = index;
    desiredMinute = times[index].minuteOfDay();
    bookButton->setEnabled(true);
    bookButton->setText(QString::fromUtf8("Записаться на %1, %2")
        .arg(formatDay(times[index]), formatClock(times[index].minuteOfDay())));
}

void BookingPanel::finishBooking(const std::shared_ptr<Appointment>& appointment) {
    QString text = QString::fromUtf8("%1\n%2 · %3\nВремя: %4\nЦена: %5")
        .arg(qs(appointment->getClient()->getName()), qs(appointment->getService()->getName()),
            qs(appointment->getMaster()->getName()), formatDayTime(appointment->getStart()),
            money(appointment->getPrice()));
    if (int discount = appointment->getClient()->getDiscountPercent(); discount > 0) {
        text += QString::fromUtf8("\nСкидка %1% будет применена при оплате.").arg(discount);
    }
    showSuccess(this, QString::fromUtf8("Запись создана"), text);
    emit booked();
}

void BookingPanel::onBook() {
    try {
        std::shared_ptr<Client> client = currentClient();
        if (!client) throw InvalidDataException("клиент", "выберите клиента из списка");
        if (client->isBanned()) throw ClientBannedException(client->getName());
        std::shared_ptr<Master> master = currentMaster();
        std::shared_ptr<Service> service = currentService();
        if (!master || !service || selectedSlot < 0) throw InvalidDataException("время", "выберите время записи");
        if (!askConfirm(this, QString::fromUtf8("Подтверждение записи"),
            QString::fromUtf8("Вы точно хотите создать запись?\n\n%1 · %2\n%3 · %4").arg(qs(client->getName()),
                qs(service->getName()), qs(master->getName()), formatDayTime(times[selectedSlot])),
            QString::fromUtf8("Да, записать"))) {
            return;
        }
        std::shared_ptr<Appointment> appointment =
            shop().book(client, master, service, times[selectedSlot], context->user());
        updateSlots();
        finishBooking(appointment);
    }
    catch (const BarbershopException&) {
        showError(this, shop());
        updateSlots();
    }
}

void BookingPanel::onSmartServiceChanged() {
    if (updating) return;
    populateSmartMasters();
    clearOptions();
}

void BookingPanel::clearOptions() {
    const QList<QAbstractButton*> old = optionGroup->buttons();
    for (QAbstractButton* button : old) optionGroup->removeButton(button);
    clearLayout(resultsLayout);
    options.clear();
    primaryCount = 0;
}

void BookingPanel::onFind() {
    try {
        std::shared_ptr<Client> client = currentClient();
        if (!client) throw InvalidDataException("клиент", "выберите клиента из списка");
        if (client->isBanned()) throw ClientBannedException(client->getName());
        if (smartService->currentIndex() < 0) throw InvalidDataException("услуга", "нет доступных услуг");
        SlotRequest request;
        request.client = client;
        request.service = findServiceById(shop(), smartService->currentData().toInt());
        int masterId = smartMaster->currentData().toInt();
        request.master = masterId < 0 ? nullptr : findMasterById(shop(), masterId);
        request.firstDay = DateTime::now();
        request.days = daysSpin->value();
        request.preferredMinute = parseDesiredMinute(timeCombo->currentText());
        options = suggestSlots(shop(), request);
        primaryCount = static_cast<int>(options.size());
        if (request.master && !context->isMaster()) {
            SlotRequest others = request;
            others.master = nullptr;
            const int extraLimit = 3;
            int added = 0;
            for (const SlotOption& option : suggestSlots(shop(), others)) {
                if (option.master->getId() == request.master->getId()) continue;
                options.push_back(option);
                if (++added >= extraLimit) break;
            }
        }
        showOptions();
    }
    catch (const BarbershopException&) {
        clearOptions();
        showError(this, shop());
    }
}

void BookingPanel::showOptions() {
    const QList<QAbstractButton*> old = optionGroup->buttons();
    for (QAbstractButton* button : old) optionGroup->removeButton(button);
    clearLayout(resultsLayout);

    if (options.empty()) {
        QLabel* none = makeLabel(QString::fromUtf8(
            "Свободного времени не найдено. Увеличьте период поиска или выберите другого мастера."), "dangerBanner");
        none->setWordWrap(true);
        resultsLayout->addWidget(none);
        return;
    }
    bool onlyChosen = primaryCount < static_cast<int>(options.size()) || primaryCount == 0;
    if (primaryCount == 0) {
        QLabel* none = makeLabel(QString::fromUtf8(
            "У выбранного мастера свободного времени не найдено. Ниже варианты у других мастеров."), "dangerBanner");
        none->setWordWrap(true);
        resultsLayout->addWidget(none);
    }
    else {
        resultsLayout->addWidget(makeLabel(onlyChosen
            ? QString::fromUtf8("Лучшие варианты у выбранного мастера")
            : QString::fromUtf8("Лучшие варианты"), "sectionTitle"));
    }

    for (int i = 0; i < static_cast<int>(options.size()); ++i) {
        if (i == primaryCount && primaryCount > 0) {
            resultsLayout->addWidget(makeLabel(QString::fromUtf8("Также можно записаться к другим мастерам"), "sectionTitle"));
        }
        const SlotOption& option = options[i];
        auto* card = makeQt<QFrame>();
        card->setObjectName("optionCard");
        auto* row = new QHBoxLayout(card);
        row->setContentsMargins(18, 14, 18, 14);
        row->setSpacing(16);

        QLabel* rank = makeLabel("#" + QString::number(i + 1), "rankBubble");
        rank->setFixedSize(34, 34);
        rank->setAlignment(Qt::AlignCenter);
        row->addWidget(rank);

        auto* info = makeQt<QVBoxLayout>();
        info->setSpacing(2);
        info->addWidget(makeLabel(fullDayTitle(option.start) + "  ·  " + formatClock(option.start.minuteOfDay()),
            "sectionTitle"));
        info->addWidget(makeLabel(qs(option.master->getName()) + "  ·  " + levelText(option.master->classify())
            + QString::fromUtf8("  ·  ") + ratingShort(context->shop(), *option.master), "muted"));
        row->addLayout(info, 1);

        auto* priceBox = makeQt<QVBoxLayout>();
        priceBox->setSpacing(2);
        priceBox->addWidget(makeLabel(QString::fromUtf8("ЦЕНА"), "statTitle"));
        priceBox->addWidget(makeLabel(money(option.price), "infoValue"));
        row->addLayout(priceBox);

        auto* scoreBox = makeQt<QVBoxLayout>();
        scoreBox->setSpacing(4);
        auto* scoreLine = makeQt<QHBoxLayout>();
        scoreLine->addWidget(makeLabel(QString::fromUtf8("ОЦЕНКА"), "statTitle"));
        scoreLine->addStretch(1);
        scoreLine->addWidget(makeLabel(QString::number(option.score), "scoreValue"));
        scoreBox->addLayout(scoreLine);
        auto* bar = makeQt<QProgressBar>();
        bar->setRange(0, 100);
        bar->setValue(option.score);
        bar->setTextVisible(false);
        bar->setMinimumWidth(120);
        scoreBox->addWidget(bar);
        row->addLayout(scoreBox);

        QPushButton* choose = makeButton(QString::fromUtf8("Записаться"), "primary");
        optionGroup->addButton(choose, i);
        row->addWidget(choose);
        resultsLayout->addWidget(card);
    }
}

void BookingPanel::onOptionChosen(int index) {
    if (index < 0 || index >= static_cast<int>(options.size())) return;
    try {
        std::shared_ptr<Client> client = currentClient();
        if (!client) throw InvalidDataException("клиент", "выберите клиента из списка");
        if (client->isBanned()) throw ClientBannedException(client->getName());
        std::shared_ptr<Service> service = findServiceById(shop(), smartService->currentData().toInt());
        SlotOption option = options[index];
        if (!askConfirm(this, QString::fromUtf8("Подтверждение записи"),
            QString::fromUtf8("Вы точно хотите создать запись?\n\n%1 · %2\n%3 · %4").arg(qs(client->getName()),
                qs(service->getName()), qs(option.master->getName()), formatDayTime(option.start)),
            QString::fromUtf8("Да, записать"))) {
            return;
        }
        std::shared_ptr<Appointment> appointment =
            shop().book(client, option.master, service, option.start, context->user());
        clearOptions();
        updateSlots();
        finishBooking(appointment);
    }
    catch (const BarbershopException&) {
        showError(this, shop());
    }
}

NewBookingDialog::NewBookingDialog(AppContext* contextValue, QWidget* parent)
    : QDialog(parent), panel(makeQt<BookingPanel>(contextValue, true)) {
    setWindowTitle(QString::fromUtf8("Новая запись"));
    resize(900, 720);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(26, 22, 18, 20);
    root->setSpacing(12);
    root->addWidget(makeLabel(QString::fromUtf8("Новая запись"), "loginTitle"));
    root->addWidget(panel, 1);
    connect(panel, &BookingPanel::booked, this, &QDialog::accept);
}

void NewBookingDialog::presetClient(const std::shared_ptr<Client>& client) { panel->presetClient(client); }

void NewBookingDialog::presetSlot(int masterId, const QDate& date, int minuteOfDay) {
    panel->presetSlot(masterId, date, minuteOfDay);
}

BookingPage::BookingPage(AppContext* contextValue, QWidget* parent)
    : PageBase(contextValue, parent), panel(makeQt<BookingPanel>(contextValue, false)) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 20, 20, 20);
    root->addWidget(panel);
    connect(panel, &BookingPanel::booked, this, &BookingPage::onBooked);
}

QString BookingPage::title() const { return QString::fromUtf8("Запись на стрижку"); }
void BookingPage::refresh() { panel->refresh(); }
void BookingPage::selectMaster(int masterId) { panel->selectMaster(masterId); }
void BookingPage::onBooked() { emit dataChanged(); }
