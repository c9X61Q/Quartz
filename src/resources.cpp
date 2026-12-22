#include "resources.hpp"
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtEndian>
#include <algorithm>
#include <utility>
#include <zlib.h>
#include <stdexcept>

namespace {
void require(bool ok) {
    if (!ok) throw std::runtime_error("JAR 或资源包 ZIP 无效，或资源文件已损坏");
}
template<typename T> T field(const QByteArray &bytes, qsizetype offset) {
    require(offset >= 0 && offset + qsizetype(sizeof(T)) <= bytes.size());
    return qFromLittleEndian<T>(bytes.constData() + offset);
}
auto u16 = field<quint16>;
auto u32 = field<quint32>;
}

Resources::Archive::Archive(const QString &path) {
    QFile file(path);
    require(file.open(QIODevice::ReadOnly) && file.size() <= 128 * 1024 * 1024);
    data=file.readAll();
    const auto end=data.lastIndexOf("PK\005\006");
    require(end>=0 && end+22+u16(data,end+20)==data.size());
    qsizetype pos=u32(data,end+16);
    for (int i=0;i<u16(data,end+10);++i) {
        require(u32(data,pos)==0x02014b50);
        int len=u16(data,pos+28);
        entries.insert(data.mid(pos+46,len),pos);
        pos+=46+len+u16(data,pos+30)+u16(data,pos+32);
    }
    require(pos == end);
}

std::optional<QByteArray> Resources::Archive::read(const QByteArray &name) const {
    auto pos=entries.value(name,-1);
    if(pos<0) return {};
    qsizetype start=u32(data,pos+42);
    require(u32(data,start)==0x04034b50);
    start+=30+u16(data,start+26)+u16(data,start+28);
    const qsizetype packed=u32(data,pos+20),size=u32(data,pos+24);
    require(start+packed<=data.size() && size<=16*1024*1024);
    QByteArray bytes;
    if (u16(data,pos+10)==0) {
        require(packed==size);
        bytes=data.mid(start,size);
    } else {
        require(u16(data,pos+10)==8);
        bytes.resize(std::max<qsizetype>(1,size));
        z_stream stream{};
        stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.constData()+start));
        stream.avail_in = packed;
        stream.next_out = reinterpret_cast<Bytef*>(bytes.data());
        stream.avail_out = bytes.size();
        require(inflateInit2(&stream,-MAX_WBITS)==Z_OK);
        const int result = inflate(&stream,Z_FINISH);
        inflateEnd(&stream);
        require(result==Z_STREAM_END && stream.total_out==size);
        bytes.resize(size);
    }
    require(crc32(0,reinterpret_cast<const Bytef*>(bytes.constData()),size)==u32(data,pos+16));
    return bytes;
}

Resources::Resources(const QString &path,const QString &resourcePack):vanilla(path) {
    if(resourcePack.isEmpty()) return;
    QFileInfo info(resourcePack);
    if(info.isDir()) packDirectory=info.absoluteFilePath();
    else pack.emplace(resourcePack);
    auto metadata=readPack("pack.mcmeta");
    if(!metadata) throw std::runtime_error("资源包根目录缺少 pack.mcmeta");
    int format=QJsonDocument::fromJson(*metadata).object().value("pack").toObject().value("pack_format").toInt();
    if(format!=1) throw std::runtime_error("请选择 1.8.9 资源包（pack_format 必须为 1）");
}

std::optional<QByteArray> Resources::readPack(const QByteArray &name) const {
    if(pack) return pack->read(name);
    if(packDirectory.isEmpty()) return {};
    QFile file(QDir(packDirectory).filePath(QString::fromUtf8(name)));
    if(!file.exists()) return {};
    require(file.open(QIODevice::ReadOnly) && file.size()<=16*1024*1024);
    return file.readAll();
}

QByteArray Resources::read(QByteArray key) const {
    if(auto override=readPack("assets/minecraft/"+key)) return *override;
    return original(std::move(key));
}

QByteArray Resources::original(QByteArray key) const {
    if(auto bytes=vanilla.read("assets/minecraft/"+key)) return *bytes;
    throw std::runtime_error(("缺少资源 "+key).constData());
}

QImage Resources::texture(QByteArray name) const {
    auto image = QImage::fromData(read("textures/"+name+".png"),"PNG");
    require(!image.isNull());
    // GUI draw calls use the coordinates of the original 1.8.9 sheets.
    if(name=="font/ascii") image=image.scaled(128,128);
    if(name=="gui/widgets" || name=="gui/icons" || name=="gui/container/inventory" ||
       name=="gui/title/minecraft" || name=="colormap/grass") image=image.scaled(256,256);
    return image.convertToFormat(QImage::Format_ARGB32);
}

QByteArray Resources::indexed(const QString &jar,const QString &key) const {
    if(auto over=readPack("assets/minecraft/"+key.toUtf8())) return *over;
    if(auto inJar=vanilla.read("assets/minecraft/"+key.toUtf8())) return *inJar;
    const auto nearby=QDir(QFileInfo(jar).absolutePath()).absoluteFilePath("../../assets");
    for(const QString &root:{nearby,QDir(QFileInfo(defaultJar()).absolutePath()).absoluteFilePath("../../assets")}) {
        QFile index(root+"/indexes/1.8.json");
        if(!index.open(QIODevice::ReadOnly) || index.size()>16*1024*1024) continue;
        auto hash=QJsonDocument::fromJson(index.readAll()).object().value("objects").toObject()
            .value("minecraft/"+key).toObject().value("hash").toString();
        if(hash.size()!=40 || std::any_of(hash.begin(),hash.end(),[](QChar c){
            return !QStringView(u"0123456789abcdef").contains(c);
        })) continue;
        QFile data(root+"/objects/"+hash.first(2)+"/"+hash);
        if(data.open(QIODevice::ReadOnly) && data.size()<16*1024*1024) return data.readAll();
    }
    return {};
}

QImage Resources::originalTexture(QByteArray name) const {
    auto bytes=vanilla.read("assets/minecraft/textures/"+name+".png");
    require(bytes.has_value());
    auto image=QImage::fromData(*bytes,"PNG").convertToFormat(QImage::Format_ARGB32);
    require(!image.isNull());
    return image;
}
