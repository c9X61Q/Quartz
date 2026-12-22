#pragma once
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QtWidgets>

// The native client stores its own worlds in Quartz's application data.
struct Saves {
    struct Entry {QString path,name; QDateTime modified;};
    QDir root{QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/saves"};

    static QJsonObject read(const QString &path) {
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly) || file.size()>64*1024*1024) return {};
        return QJsonDocument::fromJson(file.readAll()).object();
    }
    static bool write(const QString &path,const QJsonObject &state) {
        QSaveFile file(path);
        auto data=QJsonDocument(state).toJson(QJsonDocument::Compact);
        return file.open(QIODevice::WriteOnly) && file.write(data)==data.size() && file.commit();
    }
    QString folder(QString name) const {
        name=name.trimmed().left(32);
        for(auto &c:name)
            if(c.unicode()<32 || QStringView(u"\\/:*?\"<>|.").contains(c)) c='_';
        if(name.isEmpty()) name="World";
        static QRegularExpression reserved("^(CON|COM[1-9]?|PRN|AUX|CLOCK\\$|NUL|LPT[1-9])$",
                                            QRegularExpression::CaseInsensitiveOption);
        if(reserved.match(name).hasMatch()) name="_"+name+"_";
        while(root.exists(name)) name+="-";
        return name;
    }
    QList<Entry> list() const {
        QList<Entry> worlds;
        for(const auto &info:root.entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks)) {
            auto path=info.absoluteFilePath()+"/world.json";
            const auto json=read(path);
            if(json.value("format").toInt()==1)
                worlds.append({path,json.value("name").toString(),QFileInfo(path).lastModified()});
        }
        std::sort(worlds.begin(),worlds.end(),[](const auto &a,const auto &b){return a.modified>b.modified;});
        return worlds;
    }
    static QString seed(QString input) {
        if(!input.isEmpty()) {
            bool ok=false;
            static QRegularExpression numeric("^[+-]?[0-9]+$");
            qint64 value=input.toLongLong(&ok);
            if(ok && numeric.match(input).hasMatch()) {
                if(value) return QString::number(value);
            } else {
                quint32 hash=0;
                for(QChar ch:input) hash=31*hash+ch.unicode();
                return QString::number(qint32(hash));
            }
        }
        return QString::number(qint64(QRandomGenerator::global()->generate64()));
    }
};
