#include "pointer.hpp"
#include <QCursor>
#if QUARTZ_WAYLAND
#include <QGuiApplication>
#include <QWindow>
#include <cstring>
#include <qpa/qplatformwindow_p.h>
#include "relative-pointer.h"
#include "pointer-constraints.h"
#endif

Pointer::Pointer() {
#if QUARTZ_WAYLAND
    auto *native=qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if(!native) return;
    wayland=true;
    auto registry=wl_display_get_registry(native->display());
    static const wl_registry_listener listener{
        [](void *data,wl_registry *r,uint32_t name,const char *type,uint32_t){
            auto self=static_cast<Pointer*>(data);
            if(!strcmp(type,"zwp_relative_pointer_manager_v1"))
                self->manager=static_cast<zwp_relative_pointer_manager_v1*>(
                    wl_registry_bind(r,name,&zwp_relative_pointer_manager_v1_interface,1));
            if(!strcmp(type,"zwp_pointer_constraints_v1"))
                self->constraints=static_cast<zwp_pointer_constraints_v1*>(
                    wl_registry_bind(r,name,&zwp_pointer_constraints_v1_interface,1));
        },[](void*,wl_registry*,uint32_t){}
    };
    wl_registry_add_listener(registry,&listener,this);
    wl_display_roundtrip(native->display());
    wl_registry_destroy(registry);
#endif
}
Pointer::~Pointer() {
    capture(nullptr,false);
#if QUARTZ_WAYLAND
    if(manager) zwp_relative_pointer_manager_v1_destroy(manager);
    if(constraints) zwp_pointer_constraints_v1_destroy(constraints);
#endif
}
void Pointer::capture(QWidget *widget,bool active) {
    if(grabbed && QWidget::mouseGrabber()==grabbed) grabbed->releaseMouse();
    grabbed.clear();
#if QUARTZ_WAYLAND
    if(relative) zwp_relative_pointer_v1_destroy(relative);
    if(lock) zwp_locked_pointer_v1_destroy(lock);
#endif
    relative=nullptr;
    lock=nullptr;
    locked=false;
    fraction={};
    if(!active) return;
    last=widget->mapFromGlobal(QCursor::pos());
    if(!wayland) {
        widget->grabMouse(QCursor(Qt::BlankCursor));
        grabbed=widget;
        last=widget->rect().center();
        QCursor::setPos(widget->mapToGlobal(last.toPoint()));
        return;
    }
#if QUARTZ_WAYLAND
    auto *window=widget->windowHandle();
    auto native=window?window->nativeInterface<QNativeInterface::Private::QWaylandWindow>():nullptr;
    auto pointer=qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()->pointer();
    if(!manager || !constraints || !native || !native->surface() || !pointer) {
        qWarning("Wayland pointer lock unavailable");
        return;
    }
    lock=zwp_pointer_constraints_v1_lock_pointer(constraints,native->surface(),pointer,
        nullptr,ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT);
    static const zwp_locked_pointer_v1_listener lockEvents{
        [](void *data,zwp_locked_pointer_v1*){static_cast<Pointer*>(data)->locked=true;},
        [](void *data,zwp_locked_pointer_v1*){
            auto self=static_cast<Pointer*>(data);
            self->locked=false;
            self->fraction={};
        }};
    zwp_locked_pointer_v1_add_listener(lock,&lockEvents,this);
    relative=zwp_relative_pointer_manager_v1_get_relative_pointer(manager,pointer);
    static const zwp_relative_pointer_v1_listener motion{
        [](void *data,zwp_relative_pointer_v1*,uint32_t,uint32_t,wl_fixed_t,wl_fixed_t,
           wl_fixed_t dx,wl_fixed_t dy) {
            auto self=static_cast<Pointer*>(data);
            if(self->locked) self->applyDelta({wl_fixed_to_double(dx),wl_fixed_to_double(dy)});
        }};
    zwp_relative_pointer_v1_add_listener(relative,&motion,this);
#endif
}
void Pointer::applyDelta(QPointF delta) {
    fraction+=delta;
    QPoint pixels(int(fraction.x()),int(fraction.y()));
    fraction-=pixels;
    if(!pixels.isNull()) turn(pixels);
}
void Pointer::move(QWidget *widget,QPointF pos) {
    if(relative) return;
    applyDelta(pos-last);
    last=pos;
    if(!wayland && !widget->rect().adjusted(48,48,-48,-48).contains(pos.toPoint())) {
        last=widget->rect().center();
        QCursor::setPos(widget->mapToGlobal(last.toPoint()));
    }
}
