#pragma once
#include <functional>
#include <memory>
#include <vector>
#include <QRect>
#include <QWidget>
#include "controllers/barbershop.h"
#include "models/datetime.h"

class QScrollBar;
class QTimer;

class ScheduleGrid : public QWidget { // NOSONAR: cohesive domain/UI class, splitting adds no value
    Q_OBJECT

private:
    struct Block {
        QRect rect;
        std::shared_ptr<Appointment> appointment;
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
    std::vector<std::shared_ptr<Master>> columnMasters;
    std::vector<Block> blocks;
    QScrollBar* bar;
    QScrollBar* hbar;
    QTimer* timer;

    struct DragState {
        bool pressed = false;
        bool active = false;
        std::shared_ptr<Appointment> appointment;
        QPoint pressPosition;
        int grabOffsetY = 0;
        int originColumn = -1;
        int originMinute = 0;
        int targetColumn = -1;
        int targetMinute = 0;
        bool valid = false;
    };

    DragState drag;
    std::function<bool(const std::shared_ptr<Appointment>&)> dragPredicate;
    bool masterChangeAllowed = false;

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
    Block buildBlock(const std::shared_ptr<Appointment>& appointment, int column, bool faded) const;
    void updateScrollRange();
    void scrollToDefault();
    void paintHeader(QPainter& painter);
    void paintBody(QPainter& painter);
    void paintBlock(QPainter& painter, const Block& block) const;
    void paintDragGhost(QPainter& painter);
    int blockIndexAt(int x, int contentY) const;
    void updateDragTarget(const QPoint& position);
    bool isDropAllowed() const;
    void autoScrollWhileDragging(const QPoint& position);
    void cancelDrag();

private slots:
    void onScroll();
    void onTick();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

public:
    explicit ScheduleGrid(Barbershop& shopValue, QWidget* parent = nullptr);

    void setDay(const DateTime& value);
    void reload();
    void setShowCancelled(bool value);
    void setOnlyMaster(int masterId);
    int selectedAppointmentId() const;
    void setSelectedAppointmentId(int id);
    void setDragPredicate(const std::function<bool(const std::shared_ptr<Appointment>&)>& predicate);
    void setAllowMasterChange(bool allowed);
    DateTime currentDay() const;

signals:
    void appointmentSelected(int appointmentId);
    void emptySlotActivated(int masterId, int minuteOfDay);
    void appointmentDropped(int appointmentId, int masterId, int minuteOfDay);
};
