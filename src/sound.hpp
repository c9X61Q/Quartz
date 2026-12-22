#pragma once

#include <QAudioOutput>
#include <QHash>
#include <QMediaPlayer>
#include <array>
#include <memory>

class Sound {
    struct Event {
        QList<QUrl> clips;
        bool block=false,weather=false;
    };
    struct Voice {
        QAudioOutput output;
        QMediaPlayer player;
        Voice() {player.setAudioOutput(&output);}
    };
    QHash<QString,Event> events;
    std::array<std::unique_ptr<Voice>,8> voices;
    size_t nextVoice=0;
public:
    float master=1,blocks=1,players=1,weather=1;
    explicit Sound(const QString &jar);
    void play(const QString &event,float volume=1.f,float pitch=1.f);
};
