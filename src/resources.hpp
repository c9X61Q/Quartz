#pragma once
#include <QImage>
#include <QHash>
#include <QDir>
#include <optional>

class Resources {
    struct Archive {
        QByteArray data;
        QHash<QByteArray,qsizetype> entries;
        explicit Archive(const QString &path);
        std::optional<QByteArray> read(const QByteArray &name) const;
    };
    Archive vanilla;
    std::optional<Archive> pack;
    QString packDirectory;
    std::optional<QByteArray> readPack(const QByteArray &name) const;
public:
    static QString defaultJar() {
        return QDir::homePath() + "/.local/share/SJMCL/.minecraft/versions/1.8.9/1.8.9.jar";
    }
    explicit Resources(const QString &path,const QString &resourcePack={});
    QByteArray read(QByteArray key) const;
    QByteArray original(QByteArray key) const;
    QByteArray indexed(const QString &jar,const QString &key) const;
    QImage originalTexture(QByteArray name) const;
    QImage texture(QByteArray name) const;
};
