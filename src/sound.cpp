#include "sound.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <algorithm>

namespace {
QJsonObject readObject(const QString &path) {
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly) || file.size()>16*1024*1024) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}
}

Sound::Sound(const QString &jar) {
    // 1.8.9 loads sound files from the asset index next to the versions folder.
    const QString fallback=QDir::homePath()+"/.local/share/SJMCL/.minecraft/assets";
    auto root=QDir(QFileInfo(jar).absolutePath()).absoluteFilePath("../../assets");
    auto index=readObject(root+"/indexes/1.8.json").value("objects").toObject();
    if(index.isEmpty()) {
        root=fallback;
        index=readObject(root+"/indexes/1.8.json").value("objects").toObject();
    }
    auto objectPath=[&](const QString &name) -> QString {
        QString hash=index.value("minecraft/"+name).toObject().value("hash").toString();
        if(hash.size()!=40) return {};
        for(QChar c:hash) if(!QStringView(u"0123456789abcdef").contains(c)) return {};
        return root+"/objects/"+hash.first(2)+"/"+hash;
    };
    const auto definitions=readObject(objectPath("sounds.json"));
    for(auto it=definitions.begin();it!=definitions.end();++it) {
        auto event=it.key();
        const auto definition=it.value().toObject();
        const bool liquid=event.startsWith("liquid.") || event.endsWith(".swim") || event.endsWith(".swim.splash") ||
                          event=="random.fizz";
        const bool weather=definition.value("category")=="weather";
        if(!weather && !event.startsWith("step.") && !event.startsWith("dig.") && !event.startsWith("mob.") &&
           !liquid && !event.startsWith("game.player.") && event!="random.eat" &&
           event!="random.burp" && event!="game.potion.smash" && event!="random.break" && event!="gui.button.press" &&
           event!="game.tnt.primed" && event!="random.explode") continue;
        QList<QUrl> clips;
        for(auto clip:definition.value("sounds").toArray()) {
            auto name=clip.isString()?clip.toString():clip.toObject().value("name").toString();
            auto path=objectPath("sounds/"+name+".ogg");
            if(!path.isEmpty() && QFileInfo::exists(path)) clips.append(QUrl::fromLocalFile(path));
        }
        if(!clips.empty()) events.insert(event,{std::move(clips),definition.value("category")=="block",weather});
    }
    if(events.isEmpty()) qInfo("Minecraft 1.8 sound assets were not found");
}

void Sound::play(const QString &event,float volume,float pitch) {
    const auto files=events.constFind(event);
    if(files==events.cend()) return;
    volume*=master;
    if(files->weather) volume*=weather;
    else if(files->block || event.startsWith("step.") || event.startsWith("dig.")) volume*=blocks;
    else if(event!="gui.button.press" && !event.startsWith("mob.") &&
            !event.startsWith("game.neutral.") && !event.startsWith("game.hostile.")) volume*=players;
    if(volume<=0) return;
    auto &voice=voices[nextVoice++%voices.size()];
    if(!voice) {
        voice=std::make_unique<Voice>();
        QObject::connect(&voice->player,&QMediaPlayer::errorOccurred,&voice->player,
                         [](QMediaPlayer::Error,const QString &message){qWarning()<<"Sound:"<<message;});
    }
    auto url=files->clips.at(QRandomGenerator::global()->bounded(int(files->clips.size())));
    voice->player.stop();
    voice->output.setVolume(std::clamp(volume,0.f,1.f));
    voice->player.setPlaybackRate(pitch);
    voice->player.setSource(url);
    voice->player.play();
}
