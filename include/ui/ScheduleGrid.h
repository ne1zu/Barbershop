#pragma once
#include <vector>
#include <QRect>
#include <QWidget>
#include "barbershop.h"
#include "datetime.h"

class QScrollBar;
class QTimer;

class ScheduleGrid : public QWidget { // NOSONAR: cohesive domain/UI class, splitting adds no value
    Q_OBJECT

private:
    struct Block {
        QRect rect;
        int appointmentId;
        bool faded;
    };

    Barbershop& shop;
    DateTime day = DateTime::now();
    bool showCancelled = false;
    int onlyMasterId = -1;
    int selectedId = -1;
    int startMinute = 10 * 60;
    int endMinute = 20 * 60;
    int columnWidthValue;
    std::vector<int> masterIds;
    std::vector<Block> blocks;
    QScrollBar* bar;
    QScrollBar* hbar;
    QTimer* timer;

    int contentHeight() const;
    int contentWidth() const;
    int viewportHeight() const;
    int viewportWidth() const;
    void placeBars();
    int yOf(int minute) const;
    int columnX(int column) const;
    int columnAt(int x) const;
    void rebuild();
    void layoutBlocks();
    int columnOf(int masterId) const;
    Block buildBlock(const Appointment& appointment, int column, bool faded) const;
    void updateScrollRange();
    void scrollToDefault();
    void paintHeader(QPainter& painter);
    void paintBody(QPainter& painter);
    void paintBlock(QPainter& painter, const Block& block) const;

private slots:
    void onScroll();
    void onTick();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

public:
    explicit ScheduleGrid(Barbershop& shopValue, QWidget* parent = nullptr);

    void setDay(const DateTime& value);
    void reload();
    void setShowCancelled(bool value);
    void setOnlyMaster(int masterId);
    int selectedAppointmentId() const;
    void setSelectedAppointmentId(int id);

signals:
    void appointmentSelected(int appointmentId);
    void emptySlotActivated(int masterId, int minuteOfDay);
};
