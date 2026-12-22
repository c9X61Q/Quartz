#pragma once
#include <QPointer>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QWidget>
#include <algorithm>
#include <span>

class CreativeMenu : public QObject {
    QPointer<QWidget> panel;
    std::span<const int> items;
    qreal scroll=0, destination=0;
    QVariantAnimation glide;
    bool dragging=false;

    static constexpr QRect track{175,18,14,112};
    static constexpr int thumbHeight=15;
    int lastRow() const {return std::max(0,(int(items.size())+columns-1)/columns-rows);}
    int travel() const {return lastRow()*pitch;}
    void redraw() {if(panel) panel->update();}

public:
    bool wheel(int pixels,int delta,int guiScale) {
        if((!delta && !pixels) || !travel()) return false;
        if(!dragging) {
            glide.stop();
            if(pixels) {
                // Qt sends trackpad distance in widget pixels. The grid is
                // drawn in logical Minecraft pixels.
                destination=scroll=std::clamp(scroll-pixels/qreal(std::max(1,guiScale)),0.,qreal(travel()));
                redraw();
            } else {
                destination=std::clamp(destination-delta*(pitch/120.),0.,qreal(travel()));
                if(scroll!=destination) {
                    glide.setStartValue(scroll);
                    glide.setEndValue(destination);
                    glide.start();
                }
            }
        }
        return true;
    }
    static constexpr int columns=9, rows=5, pitch=18;
    static constexpr QRect viewport{8,17,columns*pitch,rows*pitch};
    CreativeMenu() {
        glide.setDuration(145);
        glide.setEasingCurve(QEasingCurve::OutCubic);
        connect(&glide,&QVariantAnimation::valueChanged,this,[this](const QVariant &value) {
            scroll=value.toReal();
            redraw();
        });
    }

    void showOn(QWidget *widget) {panel=widget;}
    void detach() {
        glide.stop();
        destination=scroll;
        panel=nullptr;
    }
    void reset(std::span<const int> catalog) {glide.stop();items=catalog;scroll=destination=0;cancelDrag();}
    int offset() const {return qRound(scroll)%pitch;}
    std::span<const int> visibleItems() const {
        int first=columns*(qRound(scroll)/pitch);
        return items.subspan(first,std::min<std::size_t>((rows+(offset()!=0))*columns,items.size()-first));
    }
    bool canScroll() const {return lastRow()>0;}
    QPoint thumb() const {return track.topLeft()+QPoint(0,travel()?qRound((track.height()-17)*scroll/travel()):0);}
    void cancelDrag() {dragging=false;}
    bool press(QPoint pos) {
        if(!track.contains(pos)) return false;
        glide.stop();
        dragging=canScroll();
        move(pos,true);
        return true;
    }
    bool move(QPoint pos,bool leftHeld) {
        if(!dragging) return false;
        if(!leftHeld) cancelDrag();
        else {
            scroll=destination=travel()*std::clamp((pos.y()-track.y()-thumbHeight*.5)/(track.height()-thumbHeight),0.,1.);
            redraw();
        }
        return true;
    }
};
