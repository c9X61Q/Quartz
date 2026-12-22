#pragma once
#include <QtWidgets>
#include <array>

// Canonical keys drive the simulation; physical bindings are a client preference.
class Controls {
public:
    struct Key { int action,original; const char *name; };
    static constexpr Key keys[]={
        {Qt::Key_W,Qt::Key_W,"key.forward"},{Qt::Key_A,Qt::Key_A,"key.left"},
        {Qt::Key_S,Qt::Key_S,"key.back"},{Qt::Key_D,Qt::Key_D,"key.right"},
        {Qt::Key_Space,Qt::Key_Space,"key.jump"},{Qt::Key_Shift,Qt::Key_Shift,"key.sneak"},
        {Qt::Key_Control,Qt::Key_Control,"key.sprint"},{Qt::Key_E,Qt::Key_E,"key.inventory"},
        {-1,-1,"key.attack"},{-2,-2,"key.use"},{-4,-4,"key.pickItem"},{Qt::Key_Q,Qt::Key_Q,"key.drop"},
        {Qt::Key_T,Qt::Key_T,"key.chat"},{Qt::Key_Slash,Qt::Key_Slash,"key.command"},{Qt::Key_Tab,Qt::Key_Tab,"key.playerlist"},
        {Qt::Key_F2,Qt::Key_F2,"key.screenshot"},{Qt::Key_F5,Qt::Key_F5,"key.togglePerspective"},
        {Qt::Key_F11,Qt::Key_F11,"key.fullscreen"},{Qt::Key_F8,0,"key.smoothCamera"},
        {Qt::Key_F6,Qt::Key_F6,"key.streamStartStop"},{Qt::Key_F7,Qt::Key_F7,"key.streamPauseUnpause"},
        {Qt::Key_1,Qt::Key_1,"key.hotbar.1"},{Qt::Key_2,Qt::Key_2,"key.hotbar.2"},{Qt::Key_3,Qt::Key_3,"key.hotbar.3"},
        {Qt::Key_4,Qt::Key_4,"key.hotbar.4"},{Qt::Key_5,Qt::Key_5,"key.hotbar.5"},{Qt::Key_6,Qt::Key_6,"key.hotbar.6"},
        {Qt::Key_7,Qt::Key_7,"key.hotbar.7"},{Qt::Key_8,Qt::Key_8,"key.hotbar.8"},{Qt::Key_9,Qt::Key_9,"key.hotbar.9"}
    };
    std::array<int,std::size(keys)> bound{};
    explicit Controls(const QSettings &prefs) {
        for(size_t i=0;i<bound.size();++i) bound[i]=prefs.value("keybind/"+QString(keys[i].name),keys[i].original).toInt();
    }
    void set(int i,int key,QSettings &prefs) {
        bound[i]=key;
        prefs.setValue("keybind/"+QString(keys[i].name),key);
    }
    int action(int physical) const {
        for(size_t i=0;i<bound.size();++i) if(physical && physical==bound[i]) return keys[i].action;
        return 0;
    }
    static QByteArray label(int code) {
        switch(code) {
        case 0:return "—";
        case -1:return "LMB";
        case -2:return "RMB";
        case -4:return "MMB";
        default:return QKeySequence(code).toString().toUtf8();
        }
    }
};
