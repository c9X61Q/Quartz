#pragma once
#include <QPointer>
#include <QWidget>
#include <functional>
struct zwp_pointer_constraints_v1;
struct zwp_relative_pointer_manager_v1;
struct zwp_relative_pointer_v1;
struct zwp_locked_pointer_v1;

class Pointer {
    zwp_pointer_constraints_v1 *constraints=nullptr;
    zwp_relative_pointer_manager_v1 *manager=nullptr;
    zwp_relative_pointer_v1 *relative=nullptr;
    zwp_locked_pointer_v1 *lock=nullptr;
    QPointer<QWidget> grabbed;
    QPointF fraction,last;
    bool wayland=false,locked=false;
    void applyDelta(QPointF delta);
public:
    std::function<void(QPoint)> turn;
    Pointer();
    ~Pointer();
    void capture(QWidget *widget,bool active);
    void move(QWidget *widget,QPointF pos);
};
