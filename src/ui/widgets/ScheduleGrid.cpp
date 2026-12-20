#include "ui/widgets/ScheduleGrid.h"
#include <algorithm>
#include <cmath>
#include <QApplication>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QTimer>
#include <QWheelEvent>
#include "ui/utils/UiUtils.h"
#include "common/config.h"

namespace {
    const int HEADER_HEIGHT = 60;
    const int TIME_WIDTH = 64;
    const int ROW_HEIGHT = 24;
    const int MIN_COLUMN_WIDTH = 190;
    const int BAR_SIZE = 12;

    QColor statusColor(AppointmentStatus status) {
        using enum AppointmentStatus;
        switch (status) {
        case Pending: return QColor("#e0b44c");
        case Confirmed: return QColor("#46c28e");
        case Arrived: return QColor("#55b2e6");
        case NoShow: return QColor("#ef6b70");
        case Cancelled: return QColor("#85858d");
        }
        return QColor("#85858d");
    }
}

ScheduleGrid::ScheduleGrid(Barbershop& shopValue, QWidget* parent)
    : QWidget(parent), shop(shopValue), columnWidthValue(MIN_COLUMN_WIDTH) {
    setMinimumHeight(360);
    setMouseTracking(true);
    setFocusPolicy(Qt::ClickFocus);
    bar = new QScrollBar(Qt::Vertical, this);
    connect(bar, &QScrollBar::valueChanged, this, &ScheduleGrid::onScroll);
    hbar = new QScrollBar(Qt::Horizontal, this);
    connect(hbar, &QScrollBar::valueChanged, this, &ScheduleGrid::onScroll);
    timer = new QTimer(this);
    timer->setInterval(60000);
    connect(timer, &QTimer::timeout, this, &ScheduleGrid::onTick);
    timer->start();
    rebuild();
}

void ScheduleGrid::onScroll() { update(); }
void ScheduleGrid::onTick() { update(); }

int ScheduleGrid::contentHeight() const {
    return (endMinute - startMinute) / GRID_STEP_MINUTES * ROW_HEIGHT + 12;
}

int ScheduleGrid::contentWidth() const {
    return TIME_WIDTH + static_cast<int>(masterIds.size()) * columnWidthValue;
}

int ScheduleGrid::viewportWidth() const { return std::max(0, width() - BAR_SIZE); }

int ScheduleGrid::viewportHeight() const {
    return std::max(0, height() - HEADER_HEIGHT - (hbar->maximum() > 0 ? BAR_SIZE : 0));
}

void ScheduleGrid::placeBars() {
    bool horizontal = hbar->maximum() > 0;
    hbar->setVisible(horizontal);
    bar->setGeometry(width() - BAR_SIZE, HEADER_HEIGHT, BAR_SIZE, viewportHeight());
    hbar->setGeometry(TIME_WIDTH, height() - BAR_SIZE, std::max(0, width() - TIME_WIDTH - BAR_SIZE), BAR_SIZE);
}

int ScheduleGrid::yOf(int minute) const {
    return (minute - startMinute) * ROW_HEIGHT / GRID_STEP_MINUTES;
}

int ScheduleGrid::columnX(int column) const {
    return TIME_WIDTH + column * columnWidthValue;
}

int ScheduleGrid::columnAt(int x) const {
    if (x < TIME_WIDTH) return -1;
    int column = (x - TIME_WIDTH) / columnWidthValue;
    if (column >= static_cast<int>(masterIds.size())) return -1;
    return column;
}

void ScheduleGrid::setDay(const DateTime& value) {
    day = value;
    rebuild();
    scrollToDefault();
}

void ScheduleGrid::reload() {
    int keep = bar->value();
    int keepX = hbar->value();
    rebuild();
    bar->setValue(std::min(keep, bar->maximum()));
    hbar->setValue(std::min(keepX, hbar->maximum()));
}

void ScheduleGrid::setShowCancelled(bool value) {
    showCancelled = value;
    layoutBlocks();
    update();
}

void ScheduleGrid::setOnlyMaster(int masterId) {
    if (onlyMasterId == masterId) return;
    onlyMasterId = masterId;
    reload();
}

int ScheduleGrid::selectedAppointmentId() const { return selectedId; }

void ScheduleGrid::setSelectedAppointmentId(int id) {
    selectedId = id;
    update();
}

void ScheduleGrid::rebuild() {
    masterIds.clear();
    columnMasters.clear();
    int first = 24 * 60;
    int last = 0;
    for (const auto& master : shop.getMasters()) {
        if (onlyMasterId >= 0 && master->getId() != onlyMasterId) continue;
        masterIds.push_back(master->getId());
        columnMasters.push_back(master);
        first = std::min(first, master->getWorkStart());
        last = std::max(last, master->getWorkEnd());
    }
    if (masterIds.empty()) {
        first = 10 * 60;
        last = 20 * 60;
    }
    for (const auto& appointment : shop.getAppointments()) {
        if (appointment->getStart().dayNumber() != day.dayNumber()) continue;
        if (onlyMasterId >= 0 && appointment->getMaster()->getId() != onlyMasterId) continue;
        first = std::min(first, appointment->getStart().minuteOfDay());
        last = std::max(last, std::min(24 * 60, appointment->getStart().minuteOfDay() + appointment->getDuration()));
    }
    startMinute = first / 60 * 60;
    endMinute = (last + 59) / 60 * 60;
    if (endMinute <= startMinute) endMinute = startMinute + 60;
    updateScrollRange();
    layoutBlocks();
    update();
}

void ScheduleGrid::updateScrollRange() {
    int visibleWidth = std::max(0, viewportWidth() - TIME_WIDTH);
    hbar->setRange(0, std::max(0, contentWidth() - TIME_WIDTH - visibleWidth));
    hbar->setPageStep(visibleWidth);
    hbar->setSingleStep(40);
    placeBars();
    int visible = viewportHeight();
    bar->setRange(0, std::max(0, contentHeight() - visible));
    bar->setPageStep(visible);
    bar->setSingleStep(ROW_HEIGHT);
}

void ScheduleGrid::scrollToDefault() {
    int target = 0;
    if (day.dayNumber() == DateTime::now().dayNumber()) {
        int now = DateTime::now().minuteOfDay();
        target = std::max(0, yOf(std::max(startMinute, now - 90)));
    }
    bar->setValue(std::min(target, bar->maximum()));
}

int ScheduleGrid::columnOf(int masterId) const {
    for (std::size_t i = 0; i < masterIds.size(); ++i) {
        if (masterIds[i] == masterId) return static_cast<int>(i);
    }
    return -1;
}

ScheduleGrid::Block ScheduleGrid::buildBlock(const std::shared_ptr<Appointment>& appointment, int column,
    bool faded) const {
    int top = yOf(appointment->getStart().minuteOfDay());
    int height = std::max(26, appointment->getDuration() * ROW_HEIGHT / GRID_STEP_MINUTES - 3);
    int x = columnX(column) + 5;
    int width = columnWidthValue - 10;
    if (faded) {
        x += width / 3;
        width -= width / 3;
    }
    return { QRect(x, top + 1, width, height), appointment, faded };
}

void ScheduleGrid::layoutBlocks() {
    blocks.clear();
    int count = std::max(1, static_cast<int>(masterIds.size()));
    int available = width() - TIME_WIDTH - BAR_SIZE;
    columnWidthValue = std::max(MIN_COLUMN_WIDTH, available / count);

    for (int pass = 0; pass < 2; ++pass) {
        bool fadedPass = pass == 0;
        for (const auto& appointment : shop.getAppointments()) {
            if (appointment->getStart().dayNumber() != day.dayNumber()) continue;
            bool faded = !appointment->occupiesTime();
            if (faded != fadedPass || (faded && !showCancelled)) continue;
            int column = columnOf(appointment->getMaster()->getId());
            if (column >= 0) blocks.push_back(buildBlock(appointment, column, faded));
        }
    }
}

void ScheduleGrid::resizeEvent(QResizeEvent*) {
    layoutBlocks();
    updateScrollRange();
}

void ScheduleGrid::wheelEvent(QWheelEvent* event) {
    if (event->angleDelta().x() != 0 || (event->modifiers() & Qt::ShiftModifier)) {
        int delta = event->angleDelta().x() != 0 ? event->angleDelta().x() : event->angleDelta().y();
        hbar->setValue(hbar->value() - delta / 2);
    }
    else {
        bar->setValue(bar->value() - event->angleDelta().y() / 2);
    }
    event->accept();
}

int ScheduleGrid::blockIndexAt(int x, int contentY) const {
    for (int i = static_cast<int>(blocks.size()) - 1; i >= 0; --i) {
        if (blocks[static_cast<std::size_t>(i)].rect.contains(x, contentY)) return i;
    }
    return -1;
}

void ScheduleGrid::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::RightButton && (drag.pressed || drag.active)) {
        cancelDrag();
        return;
    }
    if (!(event->button() & Qt::LeftButton)) return;
    auto screenX = static_cast<int>(event->position().x());
    int x = screenX + hbar->value();
    auto y = static_cast<int>(event->position().y());
    if (y < HEADER_HEIGHT || screenX < TIME_WIDTH) return;
    int contentY = y - HEADER_HEIGHT + bar->value();
    const int index = blockIndexAt(x, contentY);
    int found = -1;
    drag = DragState();
    if (index >= 0) {
        const Block& block = blocks[static_cast<std::size_t>(index)];
        found = block.appointment->getId();
        if (!block.faded && dragPredicate && dragPredicate(block.appointment)) {
            drag.pressed = true;
            drag.appointment = block.appointment;
            drag.pressPosition = event->position().toPoint();
            drag.grabOffsetY = contentY - block.rect.top();
            drag.originColumn = columnAt(block.rect.center().x());
            drag.originMinute = block.appointment->getStart().minuteOfDay();
        }
    }
    selectedId = found;
    update();
    emit appointmentSelected(found);
}

void ScheduleGrid::mouseMoveEvent(QMouseEvent* event) {
    const QPoint position = event->position().toPoint();
    if (!drag.pressed) {
        const int x = position.x() + hbar->value();
        const int contentY = position.y() - HEADER_HEIGHT + bar->value();
        bool draggable = false;
        if (position.y() >= HEADER_HEIGHT && position.x() >= TIME_WIDTH) {
            const int index = blockIndexAt(x, contentY);
            if (index >= 0) {
                const Block& block = blocks[static_cast<std::size_t>(index)];
                draggable = !block.faded && dragPredicate && dragPredicate(block.appointment);
            }
        }
        if (draggable) setCursor(Qt::OpenHandCursor);
        else unsetCursor();
        return;
    }
    if (!drag.active) {
        if ((position - drag.pressPosition).manhattanLength() < QApplication::startDragDistance()) return;
        drag.active = true;
        setCursor(Qt::ClosedHandCursor);
    }
    autoScrollWhileDragging(position);
    updateDragTarget(position);
    update();
}

void ScheduleGrid::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return;
    const bool wasActive = drag.active;
    const std::shared_ptr<Appointment> appointment = drag.appointment;
    const bool changed = wasActive && drag.targetColumn >= 0
        && (drag.targetColumn != drag.originColumn || drag.targetMinute != drag.originMinute);
    const int column = drag.targetColumn;
    const int minute = drag.targetMinute;
    cancelDrag();
    if (changed && appointment) {
        emit appointmentDropped(appointment->getId(), masterIds[static_cast<std::size_t>(column)], minute);
    }
}

void ScheduleGrid::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape && (drag.pressed || drag.active)) {
        cancelDrag();
        return;
    }
    QWidget::keyPressEvent(event);
}

void ScheduleGrid::cancelDrag() {
    drag = DragState();
    unsetCursor();
    update();
}

void ScheduleGrid::autoScrollWhileDragging(const QPoint& position) {
    const int edge = 26;
    if (position.y() < HEADER_HEIGHT + edge) bar->setValue(bar->value() - 18);
    else if (position.y() > height() - edge) bar->setValue(bar->value() + 18);
    if (position.x() < TIME_WIDTH + edge) hbar->setValue(hbar->value() - 18);
    else if (position.x() > width() - edge) hbar->setValue(hbar->value() + 18);
}

void ScheduleGrid::updateDragTarget(const QPoint& position) {
    const int x = position.x() + hbar->value();
    const int contentY = position.y() - HEADER_HEIGHT + bar->value();
    int column = drag.originColumn;
    if (masterChangeAllowed && !masterIds.empty()) {
        column = std::clamp((x - TIME_WIDTH) / columnWidthValue, 0, static_cast<int>(masterIds.size()) - 1);
    }
    const int duration = drag.appointment->getDuration();
    const auto slot = static_cast<int>(std::lround(static_cast<double>(contentY - drag.grabOffsetY) / ROW_HEIGHT));
    int minute = startMinute + slot * GRID_STEP_MINUTES;
    minute = std::clamp(minute, startMinute, std::max(startMinute, endMinute - duration));
    drag.targetColumn = column;
    drag.targetMinute = minute;
    drag.valid = isDropAllowed();
}

bool ScheduleGrid::isDropAllowed() const {
    if (drag.targetColumn < 0 || !drag.appointment) return false;
    const std::shared_ptr<Master>& master = columnMasters[static_cast<std::size_t>(drag.targetColumn)];
    const int duration = drag.appointment->getDuration();
    const DateTime start = day.withMinuteOfDay(drag.targetMinute);
    if (start < DateTime::now()) return false;
    if (!master->canPerform(*drag.appointment->getService()) || !master->worksAt(start, duration)) return false;
    return std::ranges::none_of(blocks, [this, &start, &master, duration](const Block& block) {
        const std::shared_ptr<Appointment>& other = block.appointment;
        if (other.get() == drag.appointment.get() || other->getMaster().get() != master.get()) return false;
        return other->occupiesTime() && other->overlapsInterval(start, duration);
    });
}

void ScheduleGrid::paintDragGhost(QPainter& painter) {
    if (!drag.active || drag.targetColumn < 0) return;
    Block ghost = buildBlock(drag.appointment, drag.targetColumn, false);
    ghost.rect.moveTop(yOf(drag.targetMinute) + 1);
    const QColor tone = drag.valid ? QColor("#e6c9a2") : QColor("#ef6b70");
    QColor fill = tone;
    fill.setAlpha(70);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#1b1b1f"));
    painter.drawRoundedRect(ghost.rect.adjusted(1, 1, -1, -1), 9, 9);
    painter.setBrush(fill);
    painter.setPen(QPen(tone, 2, Qt::DashLine));
    painter.drawRoundedRect(ghost.rect.adjusted(1, 1, -1, -1), 9, 9);
    painter.setPen(QColor("#f4f4f6"));
    QFont bold = font();
    bold.setPixelSize(12);
    bold.setBold(true);
    painter.setFont(bold);
    const int end = drag.targetMinute + drag.appointment->getDuration();
    painter.drawText(ghost.rect.adjusted(12, 6, -8, -4), Qt::AlignLeft | Qt::AlignTop,
        formatClock(drag.targetMinute) + QString::fromUtf8("–") + formatClock(end));
    painter.drawText(ghost.rect.adjusted(12, 22, -8, -4), Qt::AlignLeft | Qt::AlignTop,
        drag.valid ? QString::fromUtf8("Отпустите, чтобы перенести") : QString::fromUtf8("Здесь нельзя"));
}

void ScheduleGrid::setDragPredicate(const std::function<bool(const std::shared_ptr<Appointment>&)>& predicate) {
    dragPredicate = predicate;
}

void ScheduleGrid::setAllowMasterChange(bool allowed) { masterChangeAllowed = allowed; }

DateTime ScheduleGrid::currentDay() const { return day; }

void ScheduleGrid::mouseDoubleClickEvent(QMouseEvent* event) {
    if (!(event->button() & Qt::LeftButton)) return;
    auto screenX = static_cast<int>(event->position().x());
    int x = screenX + hbar->value();
    auto y = static_cast<int>(event->position().y());
    if (y < HEADER_HEIGHT || screenX < TIME_WIDTH) return;
    int contentY = y - HEADER_HEIGHT + bar->value();
    if (blockIndexAt(x, contentY) >= 0) return;
    int column = columnAt(x);
    if (column < 0) return;
    int minute = startMinute + contentY / ROW_HEIGHT * GRID_STEP_MINUTES;
    if (minute < endMinute) {
        emit emptySlotActivated(masterIds[column], minute);
    }
}

void ScheduleGrid::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor("#0d0d0f"));
    paintBody(painter);
    paintHeader(painter);
}

void ScheduleGrid::paintHeader(QPainter& painter) {
    int right = viewportWidth();
    painter.fillRect(QRect(0, 0, width(), HEADER_HEIGHT), QColor("#111113"));
    painter.setPen(QColor("#2c2c32"));
    painter.drawLine(0, HEADER_HEIGHT - 1, width(), HEADER_HEIGHT - 1);

    painter.save();
    painter.setClipRect(QRect(TIME_WIDTH, 0, std::max(0, right - TIME_WIDTH), HEADER_HEIGHT));
    painter.translate(-hbar->value(), 0);
    for (std::size_t i = 0; i < columnMasters.size(); ++i) {
        const std::shared_ptr<Master>& master = columnMasters[i];
        int x = columnX(static_cast<int>(i));
        painter.setPen(QColor("#2c2c32"));
        painter.drawLine(x, 0, x, HEADER_HEIGHT);

        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#e6c9a2"));
        painter.drawEllipse(QRect(x + 12, 14, 32, 32));
        QFont initialsFont = font();
        initialsFont.setPixelSize(12);
        initialsFont.setBold(true);
        painter.setFont(initialsFont);
        painter.setPen(QColor("#1b1509"));
        painter.drawText(QRect(x + 12, 14, 32, 32), Qt::AlignCenter, initials(master->getName()));

        int textX = x + 52;
        int textWidth = std::max(10, columnWidthValue - 60);
        QFont nameFont = font();
        nameFont.setPixelSize(13);
        nameFont.setBold(true);
        painter.setFont(nameFont);
        painter.setPen(QColor("#f1f1f1"));
        QFontMetrics nameMetrics(nameFont);
        painter.drawText(QRect(textX, 12, textWidth, 18), Qt::AlignLeft | Qt::AlignVCenter,
            nameMetrics.elidedText(qs(master->getName()), Qt::ElideRight, textWidth));

        QFont infoFont = font();
        infoFont.setPixelSize(11);
        painter.setFont(infoFont);
        bool dayOff = master->getDayOff() == day.dayOfWeek();
        painter.setPen(dayOff ? QColor("#ef6b70") : QColor("#8e8e97"));
        QString info = dayOff ? QString::fromUtf8("Выходной")
            : levelText(master->classify()) + QString::fromUtf8("  ") + ratingShort(shop, *master);
        QFontMetrics infoMetrics(infoFont);
        painter.drawText(QRect(textX, 31, textWidth, 16), Qt::AlignLeft | Qt::AlignVCenter,
            infoMetrics.elidedText(info, Qt::ElideRight, textWidth));
    }
    painter.restore();

    painter.fillRect(QRect(0, 0, TIME_WIDTH, HEADER_HEIGHT), QColor("#111113"));
    painter.setPen(QColor("#2c2c32"));
    painter.drawLine(0, HEADER_HEIGHT - 1, TIME_WIDTH, HEADER_HEIGHT - 1);
    QFont small = font();
    small.setPixelSize(10);
    small.setBold(true);
    painter.setFont(small);
    painter.setPen(QColor("#8e8e97"));
    painter.drawText(QRect(0, 0, TIME_WIDTH, HEADER_HEIGHT), Qt::AlignCenter, QString::fromUtf8("ВРЕМЯ"));
}

void ScheduleGrid::paintBody(QPainter& painter) {
    int right = contentWidth();
    painter.save();
    painter.setClipRect(QRect(TIME_WIDTH, HEADER_HEIGHT, std::max(0, viewportWidth() - TIME_WIDTH), viewportHeight()));
    painter.translate(-hbar->value(), HEADER_HEIGHT - bar->value());

    auto columns = static_cast<int>(masterIds.size());
    int bodyHeight = contentHeight();

    for (int i = 0; i < columns; ++i) {
        const std::shared_ptr<Master>& master = columnMasters[static_cast<std::size_t>(i)];
        int x = columnX(i);
        QRect column(x, 0, columnWidthValue, bodyHeight);
        QBrush hatch(QColor("#1b1b1f"), Qt::BDiagPattern);
        if (master->getDayOff() == day.dayOfWeek()) {
            painter.fillRect(column, QColor("#101012"));
            painter.fillRect(column, hatch);
            continue;
        }
        int workTop = yOf(master->getWorkStart());
        int workBottom = yOf(master->getWorkEnd());
        painter.fillRect(QRect(x, workTop, columnWidthValue, workBottom - workTop), QColor("#121214"));
        painter.fillRect(QRect(x, 0, columnWidthValue, workTop), QColor("#0d0d0f"));
        painter.fillRect(QRect(x, 0, columnWidthValue, workTop), hatch);
        painter.fillRect(QRect(x, workBottom, columnWidthValue, bodyHeight - workBottom), QColor("#0d0d0f"));
        painter.fillRect(QRect(x, workBottom, columnWidthValue, bodyHeight - workBottom), hatch);
    }

    QFont timeFont = font();
    timeFont.setPixelSize(11);
    painter.setFont(timeFont);
    for (int minute = startMinute; minute <= endMinute; minute += GRID_STEP_MINUTES) {
        int y = yOf(minute);
        if (minute % 60 == 0) {
            painter.setPen(QColor("#2c2c32"));
            painter.drawLine(TIME_WIDTH, y, right, y);
        }
        else if (minute % 30 == 0) {
            painter.setPen(QPen(QColor("#222226"), 1, Qt::DashLine));
            painter.drawLine(TIME_WIDTH, y, right, y);
        }
    }

    painter.setPen(QColor("#2c2c32"));
    for (int i = 0; i <= columns; ++i) {
        painter.drawLine(columnX(i), 0, columnX(i), bodyHeight);
    }

    for (const Block& block : blocks) {
        const bool beingDragged = drag.active && block.appointment.get() == drag.appointment.get();
        if (beingDragged) painter.setOpacity(0.35);
        paintBlock(painter, block);
        if (beingDragged) painter.setOpacity(1.0);
    }
    paintDragGhost(painter);

    DateTime now = DateTime::now();
    if (day.dayNumber() == now.dayNumber() && now.minuteOfDay() >= startMinute && now.minuteOfDay() <= endMinute) {
        int y = yOf(now.minuteOfDay());
        painter.setPen(QPen(QColor("#ef6b70"), 2));
        painter.drawLine(TIME_WIDTH, y, right, y);
    }

    if (columns == 0) {
        painter.setPen(QColor("#8e8e97"));
        painter.drawText(QRect(TIME_WIDTH, 40, viewportWidth(), 40), Qt::AlignCenter, QString::fromUtf8("Мастера ещё не добавлены"));
    }
    painter.restore();

    painter.save();
    painter.setClipRect(QRect(0, HEADER_HEIGHT, TIME_WIDTH, viewportHeight()));
    painter.translate(0, HEADER_HEIGHT - bar->value());
    painter.fillRect(QRect(0, 0, TIME_WIDTH, bodyHeight), QColor("#0d0d0f"));
    painter.setFont(timeFont);
    painter.setPen(QColor("#8e8e97"));
    for (int minute = startMinute; minute <= endMinute; minute += 60) {
        painter.drawText(QRect(0, yOf(minute) - 8, TIME_WIDTH - 12, 16), Qt::AlignRight | Qt::AlignVCenter,
            formatClock(minute));
    }
    if (day.dayNumber() == now.dayNumber() && now.minuteOfDay() >= startMinute && now.minuteOfDay() <= endMinute) {
        painter.setBrush(QColor("#ef6b70"));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QPoint(TIME_WIDTH - 4, yOf(now.minuteOfDay())), 4, 4);
    }
    painter.setPen(QColor("#2c2c32"));
    painter.drawLine(TIME_WIDTH, 0, TIME_WIDTH, bodyHeight);
    painter.restore();
}

void ScheduleGrid::paintBlock(QPainter& painter, const Block& block) const {
    const std::shared_ptr<Appointment>& appointment = block.appointment;

    QColor base = statusColor(appointment->getStatus());
    QColor fill = base;
    fill.setAlpha(block.faded ? 28 : 52);
    QRect r = block.rect;

    painter.setPen(Qt::NoPen);
    painter.setBrush(block.faded ? QColor("#17171a") : QColor("#16161a"));
    painter.drawRoundedRect(r, 9, 9);
    painter.setBrush(fill);
    painter.drawRoundedRect(r, 9, 9);

    QPainterPath path;
    path.addRoundedRect(r, 9, 9);
    painter.save();
    painter.setClipPath(path, Qt::IntersectClip);
    painter.fillRect(QRect(r.left(), r.top(), 4, r.height()), base);
    painter.restore();

    if (appointment->getId() == selectedId) {
        painter.setPen(QPen(QColor("#e6c9a2"), 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(r.adjusted(1, 1, -1, -1), 9, 9);
    }

    int left = r.left() + 14;
    int textWidth = std::max(10, r.width() - 22);
    QString range = formatClock(appointment->getStart().minuteOfDay()) + "–"
        + formatClock(appointment->getEnd().minuteOfDay());
    QString clientName = qs(appointment->getClient()->getName());
    if (appointment->isFirstVisit()) clientName += QString::fromUtf8("  · новый");

    QFont nameFont = font();
    nameFont.setPixelSize(12);
    nameFont.setBold(true);
    QFont smallFont = font();
    smallFont.setPixelSize(11);
    QFontMetrics nameMetrics(nameFont);
    QFontMetrics smallMetrics(smallFont);
    QColor textColor = block.faded ? QColor("#8e8e97") : QColor("#f1f1f1");

    if (r.height() < 50) {
        painter.setFont(nameFont);
        painter.setPen(textColor);
        QString line = range.left(5) + "  " + clientName + "  ·  " + qs(appointment->getService()->getName());
        painter.drawText(QRect(left, r.top(), textWidth, r.height()), Qt::AlignLeft | Qt::AlignVCenter,
            nameMetrics.elidedText(line, Qt::ElideRight, textWidth));
        return;
    }

    painter.setFont(smallFont);
    painter.setPen(QColor("#8e8e97"));
    painter.drawText(QRect(left, r.top() + 6, textWidth, 15), Qt::AlignLeft | Qt::AlignVCenter, range);

    QString statusLabel = statusText(appointment->getStatus());
    if (appointment->isPaid()) statusLabel += QString::fromUtf8(" · оплачено");
    painter.setPen(base);
    painter.drawText(QRect(left, r.top() + 6, textWidth, 15), Qt::AlignRight | Qt::AlignVCenter,
        smallMetrics.elidedText(statusLabel, Qt::ElideRight, std::max(10, textWidth - 72)));

    painter.setFont(nameFont);
    painter.setPen(textColor);
    painter.drawText(QRect(left, r.top() + 22, textWidth, 17), Qt::AlignLeft | Qt::AlignVCenter,
        nameMetrics.elidedText(clientName, Qt::ElideRight, textWidth));

    painter.setFont(smallFont);
    painter.setPen(QColor("#b9b9c0"));
    painter.drawText(QRect(left, r.top() + 39, textWidth, 15), Qt::AlignLeft | Qt::AlignVCenter,
        smallMetrics.elidedText(qs(appointment->getService()->getName()), Qt::ElideRight, textWidth));
}
