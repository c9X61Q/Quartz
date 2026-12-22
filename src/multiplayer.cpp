#include "multiplayer.hpp"
#include "arrow_attachment.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QRandomGenerator>
#include <QTimer>
#include <bit>
#include <cmath>
#include <QBuffer>
#include <QImageReader>
#include <memory>
#include <stdexcept>
#include <zlib.h>

namespace Multiplayer {
namespace {
constexpr int maxPacket=2*1024*1024, maxFramed=(1<<21)-1;
[[noreturn]] void invalid(const char *reason) {throw std::runtime_error(reason);}

struct Read {
    QByteArrayView bytes;
    qsizetype at=0;
    qsizetype left() const {return bytes.size()-at;}
    QByteArrayView take(qsizetype count) {
        if(count<0 || count>left()) invalid("truncated packet field");
        auto result=bytes.sliced(at,count);at+=count;return result;
    }
    unsigned u8() {return std::uint8_t(take(1).front());}
    int i8() {return std::bit_cast<std::int8_t>(std::uint8_t(u8()));}
    unsigned u16() {auto a=u8();return a*256+u8();}
    int i16() {return std::bit_cast<std::int16_t>(std::uint16_t(u16()));}
    quint32 u32() {auto a=u16();return (a<<16)|u16();}
    int i32() {return std::bit_cast<std::int32_t>(u32());}
    quint64 u64() {auto a=u32();return (quint64(a)<<32)|u32();}
    float f32() {return std::bit_cast<float>(u32());}
    double f64() {return std::bit_cast<double>(u64());}
    int var() {
        quint32 value=0;
        for(int i=0;i<5;++i) {
            unsigned next=u8();
            if(i==4 && next>15) invalid("invalid VarInt");
            value|=(next&127)<<(7*i);
            if(!(next&128)) return std::bit_cast<std::int32_t>(value);
        }
        invalid("invalid VarInt");
    }
    int count(int limit) {
        int n=var();
        if(n<0 || n>limit) invalid("invalid field length");
        return n;
    }
    QString string(int limit) {
        auto text=QString::fromUtf8(take(count(limit*4)));
        if(text.size()>limit) invalid("oversize string");
        return text;
    }
    Column column() {
        Column result{i32(),i32()};
        if(std::abs(double(result.first))>1875001 || std::abs(double(result.second))>1875001)
            invalid("chunk outside world bounds");
        return result;
    }
    Position point() {return {f64(),f64(),f64()};}
    std::array<int,3> fixed() {return {i32(),i32(),i32()};}
    float angle() {return i8()*(360.f/256);}
    void tag(int type,int depth=0) {
        if(depth>32) invalid("NBT nesting limit");
        switch(type) {
        case 1:take(1);break;
        case 2:take(2);break;
        case 3:case 5:take(4);break;
        case 4:case 6:take(8);break;
        case 7:case 11:case 12: {
            int n=i32(),width=type==7?1:type==11?4:8;
            if(n<0 || n>left()/width) invalid("invalid NBT array");
            take(qsizetype(n)*width);break;
        }
        case 8:take(u16());break;
        case 9: {
            int child=u8(),n=i32();
            if(n<0 || n>left() || (n && !child)) invalid("invalid NBT list");
            while(n--) tag(child,depth+1);
            break;
        }
        case 10:
            for(int child;(child=u8());) {take(u16());tag(child,depth+1);}
            break;
        default:invalid("unknown NBT tag");
        }
    }
    QString tagString() {return QString::fromUtf8(take(u16()));} // Only ASCII identifiers are interpreted here.
    std::optional<SpawnerData> spawner() {
        const auto type=u8();
        if(!type) return {};
        take(u16()); // Root name.
        if(type!=10) {tag(type);return {};}
        SpawnerData data;
        for(int child;(child=u8());) {
            const auto name=tagString();
            if(child==8 && name=="EntityId") data.mob=tagString();
            else if(child==2 && name=="Delay") data.delay=i16();
            else if(child==2 && name=="MinSpawnDelay") data.minDelay=i16();
            else if(child==2 && name=="RequiredPlayerRange") data.playerRange=i16();
            else if(child==10 && name=="SpawnData") {
                for(int field;(field=u8());) {
                    const auto key=tagString();
                    if(field==1 && key=="IsBaby") data.baby=u8()!=0;
                    else if(field==1 && key=="IsVillager") data.villager=u8()!=0;
                    else if(field==1 && key=="SkeletonType") data.wither=u8()==1;
                    else tag(field,2);
                }
            } else tag(child,1);
        }
        return data;
    }
    std::vector<std::uint32_t> colorArray() {
        int n=i32();
        if(n<0 || n>left()/4) invalid("invalid firework color array");
        std::vector<std::uint32_t> colors;
        const int count=std::min(n,256);
        colors.reserve(count);
        for(int i=0;i<count;++i) colors.push_back(u32());
        take(qsizetype(n-count)*4);
        return colors;
    }
    void fireworkTag(std::vector<Particle::FireworkStar> &stars) {
        stars.clear();
        for(int type;(type=u8());) {
            const auto key=tagString();
            if(type!=10 || key!="Fireworks") {tag(type,1);continue;}
            for(int field;(field=u8());) {
                const auto name=tagString();
                if(field!=9 || name!="Explosions") {tag(field,2);continue;}
                const int element=u8(),n=i32();
                if(n<0 || n>left() || (n && !element)) invalid("invalid firework star list");
                stars.clear();
                for(int i=0;i<n;++i) {
                    if(element!=10 || i>=64) {tag(element,3);continue;}
                    Particle::FireworkStar star;
                    for(int property;(property=u8());) {
                        const auto name=tagString();
                        if(property==1 && name=="Type") star.type=i8();
                        else if(property==1 && name=="Trail") star.trail=u8()!=0;
                        else if(property==1 && name=="Flicker") star.flicker=u8()!=0;
                        else if(property==11 && name=="Colors") star.colors=colorArray();
                        else if(property==11 && name=="FadeColors") star.fadeColors=colorArray();
                        else tag(property,4);
                    }
                    stars.push_back(std::move(star));
                }
            }
        }
    }
    void stackTag(ItemStack &stack,int id) {
        for(int type;(type=u8());) {
            const auto key=tagString();
            if(type!=9 || key!=(id==403?"StoredEnchantments":"ench")) {tag(type,1);continue;}
            const int element=u8(),count=i32();
            if(count<0 || count>left() || (count && !element)) invalid("invalid enchantment list");
            unsigned next=0;
            for(int i=0;i<count;++i) {
                if(element!=10 || next>=stack.enchantments.size()) {tag(element,2);continue;}
                int enchantment=-1,level=0;
                for(int field;(field=u8());) {
                    const auto name=tagString();
                    if(field==2 && name=="id") enchantment=i16();
                    else if(field==2 && name=="lvl") level=i16();
                    else tag(field,3);
                }
                if(enchantmentKey(enchantment) && level>0)
                    stack.enchantments[next++]={std::uint8_t(enchantment),std::uint8_t(std::min(level,255))};
            }
        }
    }
    ItemStack stack(int *vanillaId=nullptr,std::vector<Particle::FireworkStar> *stars=nullptr) {
        int id=i16();
        if(vanillaId) *vanillaId=id;
        if(stars) stars->clear();
        if(id<0) return {};
        int count=u8(),meta=u16();
        auto decoded=decodeStack(id,count,meta);
        const auto tagStart=at;
        const int type=u8();
        if(type) {
            take(u16());
            if(stars && id==401 && type==10) fireworkTag(*stars);
            else if(decoded && type==10) stackTag(decoded,id);
            else tag(type);
            if(decoded) decoded.wireTag.assign(bytes.data()+tagStart,at-tagStart);
        }
        return decoded;
    }
};

struct Write {
    QByteArray data;
    void u8(unsigned n) {data.append(char(n&255));}
    void u16(unsigned n) {u8(n>>8);u8(n);}
    void u32(quint32 n) {u16(n>>16);u16(n);}
    void u64(quint64 n) {u32(quint32(n>>32));u32(quint32(n));}
    void f32(float n) {u32(std::bit_cast<quint32>(n));}
    void f64(double n) {u64(std::bit_cast<quint64>(n));}
    void var(quint32 n) {
        while(n>=128) {u8((n&127)|128);n>>=7;}
        u8(n);
    }
    void string(const QString &s) {
        auto b=s.toUtf8();
        var(b.size());data.append(b);
    }
    void stack(const ItemStack &s) {
        auto [id,meta]=encodeStack(s);
        u16(id);
        if(id<0) return;
        u8(s.count);u16(meta);
        if(!s.wireTag.empty()) {data.append(s.wireTag.data(),qsizetype(s.wireTag.size()));return;}
        const auto count=std::ranges::count_if(s.enchantments,[](Enchantment e){return e.level!=0;});
        if(!count) {u8(0);return;}
        u8(10);u16(0);
        const QByteArray key=id==403?"StoredEnchantments":"ench";
        u8(9);u16(key.size());data.append(key);u8(10);u32(count);
        for(auto e:s.enchantments) if(e.level) {
            u8(2);u16(2);data.append("id");u16(e.id);
            u8(2);u16(3);data.append("lvl");u16(e.level);
            u8(0);
        }
        u8(0);
    }
};

QString component(const QJsonValue &value,int depth=0) {
    if(depth>16) return {};
    if(value.isString()) return value.toString();
    QString out;
    if(value.isArray()) {
        for(const auto entry:value.toArray()) out+=component(entry,depth+1);
        return out;
    }
    auto object=value.toObject();
    out=object.value("text").toString();
    if(out.isEmpty() && object.contains("translate")) {
        const auto key=object.value("translate").toString();
        QStringList args;
        for(const auto entry:object.value("with").toArray()) args<<component(entry,depth+1);
        if(key=="chat.type.text" && args.size()>=2) out="<"+args[0]+"> "+args[1];
        else if(key=="multiplayer.player.joined") out=args.value(0)+" joined the game";
        else if(key=="multiplayer.player.left") out=args.value(0)+" left the game";
        else out=key+(args.isEmpty()?QString():" "+args.join(' '));
    }
    if(object.contains("extra")) out+=component(object.value("extra"),depth+1);
    return out;
}

QString text(QString json) {
    const auto document=QJsonDocument::fromJson(("["+json+"]").toUtf8());
    auto result=component(document.array().at(0));
    return (result.isEmpty()?json:result).left(2048);
}

int extend(unsigned x,int bits) {
    unsigned sign=1u<<(bits-1);
    return int(x^sign)-int(sign);
}
int columnBytes(unsigned mask,bool sky,bool full) {
    return std::popcount(mask)*(8192+2048+(sky?2048:0))+(full?256:0);
}
bool validPosition(Position pos) {
    return std::isfinite(pos[0]) && std::isfinite(pos[1]) && std::isfinite(pos[2]) &&
        std::abs(pos[0])<=30000000 && std::abs(pos[2])<=30000000 && std::abs(pos[1])<1.e6;
}
void applyFixed(Entity &e,bool spawn=false) {
    for(int j=0;j<3;++j) e.target[j]=e.fixed[j]/32.;
    if(e.arrow) {
        e.arrow->correct(e.target,e.yaw,e.pitch);
        return;
    }
    if(e.thrown) {e.thrown->correct(e.target);return;}
    if(e.tnt) {e.tnt->correct(e.target,spawn);return;}
    if(e.object==76) {
        if(spawn) e.previous=e.target;
        e.display=e.target;return;
    }
    if(e.orb) {
        e.orb->pos=e.target;
        if(spawn) e.orb->last=e.previous=e.display=e.target;
        else e.steps=1;
        return;
    }
    if(e.drop) {
        e.drop->pos=e.target;
        if(spawn) e.drop->last=e.previous=e.display=e.target;
        else e.steps=1; // test the quantized position against terrain on the next tick
        return;
    }
    if(spawn) e.previous=e.display=e.target;
    else e.steps=3;
}
void metadata(Read &r,Entity *e,Particle::Status *particles=nullptr,std::optional<int> *air=nullptr,int *arrows=nullptr) {
    if(e) particles=&e->particles;
    for(unsigned header;(header=r.u8())!=127;) {
        int index=header&31;
        switch(header>>5) {
        case 0: {
            unsigned value=r.u8();
            if(particles && index==0) particles->invisible=(value&32)!=0;
            if(particles && index==8) particles->ambient=value!=0;
            if(index==9) {
                if(arrows) *arrows=Arrow::attachmentCount(value);
                if(e && !e->playerUuid.isEmpty()) e->attachedArrows=Arrow::attachmentCount(value);
            }
            if(e && index==10 && !e->playerUuid.isEmpty()) e->modelParts=value;
            if(e && index==0) {
                e->burning=value&1;e->crouch=value&2;
                if(!e->kind && !e->object) e->useTicks=value&16?std::max(0,e->useTicks):-1;
                if(e->arrow) e->arrow->fire=e->burning?2000:0;
            }
            if(e && e->arrow && index==16) e->arrow->critical=value&1;
            if(e && e->kind==54 && index==12) e->baby=value==1;
            if(e && index==12 && (e->kind==120 || (e->kind>=90 && e->kind<=92) || e->kind==93 ||
                                  e->kind==95 || e->kind==96 || (e->kind>=98 && e->kind<=101)))
                e->baby=std::bit_cast<std::int8_t>(std::uint8_t(value))<0; // ph age watcher
            if(e && e->kind==54 && index==13) e->villager=value==1;
            if(e && e->kind==51 && index==13) e->witherSkeleton=value==1; // wa.cm
            break;
        }
        case 1: {
            const auto value=r.i16();
            if(index==1) {
                if(air) *air=value; // pk: watcher slot 1 is the signed short Air.
                if(e) e->air=value;
            }
            break;
        }
        case 2: {
            auto value=r.u32();
            if(particles && index==7) particles->color=value&0xffffff;
            break;
        }
        case 3:r.take(4);break;
        case 4:r.string(32767);break;
        case 5: {
            auto stack=r.stack(nullptr,e && e->object==76 && index==8?&e->firework:nullptr);
            if(e && e->object==2 && index==10) e->held=stack;
            break;
        }
        case 6:case 7:r.take(12);break;
        }
    }
}
}

// bdg uses the status state of the handshake, then measures a vanilla
// ping/pong round trip. A status probe never logs in or loads a world.
void queryStatus(QObject &owner,Address address,std::function<void(std::optional<Status>)> done) {
    struct State {QByteArray bytes;std::optional<Status> status;QElapsedTimer timer;bool finished=false;};
    auto state=std::make_shared<State>();
    auto socket=new QTcpSocket(&owner);
    socket->setReadBufferSize(131072);
    auto send=[socket](int id,const Write &body={}) {
        Write payload;payload.var(id);payload.data+=body.data;
        Write frame;frame.var(payload.data.size());frame.data+=payload.data;
        socket->write(frame.data);
    };
    auto finish=[socket,state,done=std::move(done)](bool ok) {
        if(std::exchange(state->finished,true)) return;
        socket->abort();socket->deleteLater();
        done(ok?state->status:std::nullopt);
    };
    QObject::connect(socket,&QTcpSocket::connected,socket,[send,address] {
        Write hello;hello.var(47);hello.string(address.host);hello.u16(address.port);hello.var(1);
        send(0,hello);send(0);
    });
    QObject::connect(socket,&QTcpSocket::readyRead,socket,[socket,state,send,finish] {
        state->bytes+=socket->readAll();
        if(state->bytes.size()>131072) {finish(false);return;}
        try {
            while(!state->bytes.isEmpty()) {
                bool lengthReady=false;
                for(qsizetype i=0;i<std::min<qsizetype>(3,state->bytes.size());++i)
                    if(!(std::uint8_t(state->bytes[i])&128)) {lengthReady=true;break;}
                if(!lengthReady) {if(state->bytes.size()>=3) finish(false);return;}
                Read frame{state->bytes};
                const int size=frame.count(131072);
                if(frame.left()<size) return;
                Read packet{frame.take(size)};
                const int id=packet.var();
                if(id==0 && !state->status) {
                    auto data=QJsonDocument::fromJson(packet.string(32767).toUtf8());
                    if(!data.isObject()) {finish(false);return;}
                    const auto root=data.object(),ver=root.value("version").toObject(),players=root.value("players").toObject();
                    const auto description=root.value("description");
                    QString json;
                    if(description.isObject()) json=QString::fromUtf8(QJsonDocument(description.toObject()).toJson(QJsonDocument::Compact));
                    else if(description.isArray()) json=QString::fromUtf8(QJsonDocument(description.toArray()).toJson(QJsonDocument::Compact));
                    else json=QString::fromUtf8(QJsonDocument(QJsonArray{description}).toJson(QJsonDocument::Compact));
                    Status status{json,ver.value("name").toString(),ver.value("protocol").toInt(-1),
                                  players.value("online").toInt(),players.value("max").toInt(),-1,{}};
                    // Only decode the small PNG used by the original server list.
                    const auto icon=root.value("favicon").toString();
                    if(icon.startsWith("data:image/png;base64,") && icon.size()<65536) {
                        auto bytes=QByteArray::fromBase64(icon.sliced(22).toLatin1());
                        QBuffer buffer(&bytes);buffer.open(QIODevice::ReadOnly);
                        QImageReader reader(&buffer,"PNG");
                        if(reader.size()==QSize(64,64)) status.icon=reader.read();
                    }
                    state->status=std::move(status);
                    state->timer.start();
                    Write ping;ping.u64(0);send(1,ping);
                } else if(id==1 && state->status && packet.u64()==0) {
                    state->status->latency=int(state->timer.elapsed());
                    finish(true);
                    return;
                } else {finish(false);return;}
                state->bytes.remove(0,frame.at);
            }
        } catch(const std::exception &) {finish(false);}
    });
    QObject::connect(socket,&QTcpSocket::disconnected,socket,[finish,state]{finish(bool(state->status));});
    QObject::connect(socket,&QTcpSocket::errorOccurred,socket,[finish,state](auto){finish(bool(state->status));});
    QTimer::singleShot(4500,socket,[finish,state]{finish(bool(state->status));});
    socket->connectToHost(address.host,address.port);
}

std::optional<Address> Address::parse(QString input) {
    input=input.trimmed();
    Address address;
    QString port;
    if(input.startsWith('[')) {
        const int end=input.indexOf(']');
        if(end<2) return {};
        address.host=input.mid(1,end-1);
        if(end+1<input.size()) {
            if(input[end+1]!=':' || end+2==input.size()) return {};
            port=input.mid(end+2);
        }
        QHostAddress ipv6;
        if(!ipv6.setAddress(address.host) || ipv6.protocol()!=QAbstractSocket::IPv6Protocol) return {};
    } else if(input.count(':')==1) {
        const auto split=input.indexOf(':');
        address.host=input.left(split);port=input.mid(split+1);
        if(port.isEmpty()) return {};
    } else address.host=input;
    if(address.host.isEmpty() || address.host.size()>253 ||
       address.host.contains(QRegularExpression("[\\s/\\\\?#\\[\\]]"))) return {};
    if(!port.isEmpty()) {
        bool ok=false;
        int number=port.toInt(&ok);
        if(!ok || number<=0 || number>65535) return {};
        address.port=quint16(number);
    }
    return address;
}
quint64 packPosition(BlockPosition pos) {
    return ((quint64(pos[0])&0x3ffffff)<<38)|((quint64(pos[1])&0xfff)<<26)|(quint64(pos[2])&0x3ffffff);
}
BlockPosition unpackPosition(quint64 pos) {
    return {extend(unsigned(pos>>38),26),extend(unsigned((pos>>26)&0xfff),12),extend(unsigned(pos&0x3ffffff),26)};
}

namespace {
struct Variant {int local, id, meta;};
constexpr Variant variants[]={{Item::SprucePlanks,5,1},{Item::BirchPlanks,5,2},{Item::Granite,1,1},
    {Item::Diorite,1,3},{Item::Andesite,1,5},{Item::CoarseDirt,3,1},{Item::Podzol,3,2},
    {Item::RedSand,12,1},{Item::SpruceLog,17,1},{Item::BirchLog,17,2},{Item::SpruceLeaves,18,1},
    {Item::BirchLeaves,18,2},{Item::TallGrass,31,1},{Item::Fern,31,2},{Item::Charcoal,263,1},
    {Item::ChiseledSandstone,24,1},{Item::SmoothSandstone,24,2},{Item::SandstoneSlab,44,1},
    {Item::WhiteClay,159,0},{Item::OrangeClay,159,1},{Item::YellowClay,159,4},{Item::SilverClay,159,8},
    {Item::BlueClay,159,11},{Item::BrownClay,159,12},{Item::RedClay,159,14},{Item::CactusGreen,351,2}};
}
ItemStack decodeStack(int id,int count,int meta) {
    int local=Item::dungeonItem(id);
    for(auto v:variants) if(v.id==id && v.meta==meta) {local=v.local;break;}
    if(id==38 && meta<=8) local=Item::Poppy+meta;
    if(id==175 && meta<=5) local=Item::Sunflower+meta;
    if(!local || !count) return {};
    return {local,std::clamp(count,1,Item::limit(local)),std::clamp(meta,0,Item::get(local).durability)};
}
std::pair<int,int> encodeStack(ItemStack s) {
    if(!s) return {-1,0};
    for(auto v:variants) if(v.local==s.item) return {v.id,v.meta};
    if(s.item>=Item::Poppy && s.item<=Item::OxeyeDaisy) return {38,s.item-Item::Poppy};
    if(s.item>=Item::Sunflower && s.item<=Item::Peony) return {175,s.item-Item::Sunflower};
    const auto &definition=Item::get(s.item);
    return definition.vanilla>0?std::pair{definition.vanilla,s.damage}:std::pair{-1,0};
}

Client::Client(Address address,QString name) {
    socket.setReadBufferSize(maxPacket*2);
    received.start();
    connect(&socket,&QTcpSocket::connected,this,[this,address,name] {
        stage=Login;
        socket.setSocketOption(QAbstractSocket::LowDelayOption,1);
        Write handshake;handshake.var(47);handshake.string(address.host);handshake.u16(address.port);handshake.var(2);
        send(0,handshake.data);
        Write login;login.string(name);send(0,login.data);
    });
    connect(&socket,&QTcpSocket::readyRead,this,[this] {
        received.restart();
        if(stage!=Failed && !drainScheduled) drain();
    });
    connect(&socket,&QTcpSocket::errorOccurred,this,[this](auto reason) {
        // EOF may follow a kick packet in the same TCP burst. Keep its message.
        if(reason!=QAbstractSocket::RemoteHostClosedError) fail(socket.errorString());
    });
    connect(&socket,&QTcpSocket::disconnected,this,[this] {
        if(stage!=Failed && !drainScheduled) drain();
        if(stage!=Failed && !drainScheduled) fail(tr("The server closed the connection."));
    });
    socket.connectToHost(address.host,address.port);
}
Client::~Client() {
    // Closing the socket must not call back into a client being torn down.
    QObject::disconnect(&socket,nullptr,this,nullptr);
    socket.abort();
}
void Client::fail(QString reason) {
    if(stage==Failed) return;
    stage=Failed;error_=std::move(reason);socket.abort();
}
void Client::poll() {
    if(stage!=Failed && received.elapsed()>(stage==Play?45'000:30'000)) fail(tr("The server timed out."));
}
void Client::drain() {
    drainScheduled=false;
    if(stage==Failed) return;
    if(socket.bytesAvailable()>0) input.append(socket.read(maxPacket*3-input.size()));
    QElapsedTimer budget;budget.start();
    try {
        while(consumed<input.size()) {
            quint32 length=0;int width=0;
            for(;width<3 && consumed+width<input.size();++width) {
                unsigned b=std::uint8_t(input[consumed+width]);length|=(b&127)<<(7*width);
                if(!(b&128)) break;
            }
            if(width==3) invalid("invalid packet frame length");
            if(consumed+width>=input.size()) break;
            if(!length || length>unsigned(maxFramed)) invalid("invalid packet size");
            if(consumed+width+1+length>input.size()) break;
            Read frame{QByteArrayView(input).sliced(consumed+width+1,length)};
            consumed+=width+1+length;
            if(compression>=0) {
                int size=frame.count(maxPacket);
                if(size) {
                    if(size<compression) invalid("compressed packet below threshold");
                    QByteArray body(size,Qt::Uninitialized);
                    uLongf actual=size;
                    auto source=frame.take(frame.left());
                    uLong consumedBytes=source.size();
                    if(uncompress2(reinterpret_cast<Bytef*>(body.data()),&actual,
                                   reinterpret_cast<const Bytef*>(source.data()),&consumedBytes)!=Z_OK ||
                       actual!=uLong(size) || consumedBytes!=uLong(source.size())) invalid("invalid compressed packet");
                    process(body);
                } else {
                    if(frame.left()>=compression) invalid("uncompressed packet above threshold");
                    process(frame.take(frame.left()));
                }
            } else process(frame.bytes);
            if(stage==Failed) return;
            if(budget.elapsed()>=5) {
                drainScheduled=true;
                QTimer::singleShot(0,this,[this]{drain();});
                break;
            }
        }
        if(consumed) {input.remove(0,consumed);consumed=0;}
        if(!drainScheduled && socket.state()==QTcpSocket::UnconnectedState) fail(tr("The server closed the connection."));
    } catch(const std::exception &e) {fail(tr("Java 1.8.9 protocol error: %1").arg(QString::fromUtf8(e.what())));}
}

void Client::send(int id,const QByteArray &fields) {
    if(stage!=Login && stage!=Play) return;
    Write payload;payload.var(id);payload.data.append(fields);
    QByteArray body=std::move(payload.data);
    Write frame;
    if(compression>=0) {
        Write envelope;
        if(body.size()>=compression) {
            envelope.var(body.size());
            uLongf actual=compressBound(body.size());
            QByteArray packed(actual,Qt::Uninitialized);
            if(compress2(reinterpret_cast<Bytef*>(packed.data()),&actual,
                         reinterpret_cast<const Bytef*>(body.constData()),body.size(),Z_DEFAULT_COMPRESSION)!=Z_OK)
                return;
            packed.resize(actual);envelope.data.append(packed);
        } else {envelope.var(0);envelope.data.append(body);}
        body=std::move(envelope.data);
    }
    if(socket.bytesToWrite()>maxPacket) {fail(tr("The server stopped reading data."));return;}
    frame.var(body.size());frame.data.append(body);socket.write(frame.data);
}

void Client::process(QByteArrayView body) {
    Read r{body};
    const int id=r.var();
    if(stage==Login) {
        switch(id) {
        case 0:fail(text(r.string(32767)));break;
        case 1:fail(tr("This server requires online authentication. Use a local test server or configure an authorized Minecraft account integration."));break;
        case 2:r.string(36);r.string(16);stage=Play;break;
        case 3:compression=r.count(maxPacket);break;
        default:invalid("unexpected login packet");
        }
        return;
    }
    if(stage!=Play) return;
    auto find=[&](int entityId) -> Entity * {
        auto it=entities.find(entityId);
        return it==entities.end()?nullptr:&it->second;
    };
    auto add=[&](int id,Entity e) {
        if(entities.size()>=4096 && !entities.contains(id)) invalid("too many tracked entities");
        applyFixed(e,true);entities.insert_or_assign(id,e);
    };
    switch(id) { // PLAY IDs and direction: el.b in the 1.8.9 Vineflower output.
    case 0x00: {
        Write response;response.var(r.var());send(0,response.data);break;
    }
    case 0x01: {
        playerId=r.i32();playerParticles={};localAttachedArrows=0;
        int mode=r.u8();dimension=r.i8();
        int difficulty=r.u8();r.u8();r.string(16);r.u8();
        if(events.mode) events.mode(mode&3,difficulty,(mode&8)!=0);
        Write brand;brand.string("MC|Brand");brand.string("Quartz");send(0x17,brand.data);
        break;
    }
    case 0x02: {auto message=r.string(32767);int channel=r.u8();if(events.chat) events.chat(message,channel);break;}
    case 0x03: {r.u64();auto time=std::bit_cast<qint64>(r.u64());if(events.time) events.time(time);break;}
    case 0x04: {
        auto e=find(r.var());int slot=r.i16();auto stack=r.stack();
        if(e && !slot) {
            if(e->held.item!=stack.item && e->held) e->useTicks=-1;
            e->held=std::move(stack);
        }
        if(e && slot>=1 && slot<=4) e->armor[slot-1]=stack;
        break;
    }
    case 0x06: {
        float health=r.f32();int food=r.var();float saturation=r.f32();
        if(!std::isfinite(health) || !std::isfinite(saturation)) invalid("invalid health values");
        if(events.health) events.health(health,food,saturation);
        break;
    }
    case 0x07: {
        dimension=r.i32();int difficulty=r.u8(),mode=r.u8();
        positioned=false;columns=0;entities.clear();lastSlot=-1;
        playerParticles={};localAttachedArrows=0;
        if(events.resetWorld) events.resetWorld();
        if(events.mode) events.mode(mode&3,difficulty,false);
        break;
    }
    case 0x08: {
        auto pos=r.point();float yaw=r.f32(),pitch=r.f32();unsigned flags=r.u8();
        if(!validPosition(pos) || !std::isfinite(yaw) || !std::isfinite(pitch))
            invalid("invalid player position");
        positioned=true;
        if(events.position) events.position(pos,yaw,pitch,flags);
        break;
    }
    case 0x09: {
        int n=r.u8();
        if(n<9 && events.slot) {lastSlot=n;events.slot(-2,n,{});}
        break;
    }
    case 0x0b: {
        const int entity=r.var(),animation=r.u8();
        auto e=find(entity);
        if(e && animation==0) e->swing=6;
        if((animation==4 || animation==5) && events.critical)
            events.critical(entity,animation==5);
        break;
    }
    case 0x0c: {
        int eid=r.var();
        Entity e;e.playerUuid=r.take(16).toByteArray();e.fixed=r.fixed();e.yaw=e.headYaw=r.angle();e.pitch=r.angle();
        e.held=decodeStack(r.i16(),1,0);
        metadata(r,&e);add(eid,e);
        break;
    }
    case 0x0d: { // hy: collected entity and collector, both VarInts
        const int item=r.var(),collector=r.var();
        if(auto it=entities.find(item);it!=entities.end() && (it->second.drop || it->second.orb || it->second.arrow)) {
            const auto snapshot=std::move(it->second);
            entities.erase(it);
            const auto other=collector==playerId?std::nullopt:std::optional{collector};
            if(snapshot.orb && events.orbCollection) events.orbCollection(*snapshot.orb,other);
            if(snapshot.drop && events.itemCollection) events.itemCollection(snapshot.held,*snapshot.drop,other);
            if(snapshot.arrow && events.arrowCollection) events.arrowCollection(*snapshot.arrow,other);
        }
        break;
    }
    case 0x0e: {
        int eid=r.var();Entity e;e.object=r.u8();e.fixed=r.fixed();e.pitch=r.angle();e.yaw=r.angle();
        if(e.object==2) {
            const int data=r.i32();
            auto unit=[] {return float(QRandomGenerator::global()->generateDouble());};
            Position speed{};
            if(data>0) speed={r.i16()/8000.,r.i16()/8000.,r.i16()/8000.};
            else speed={unit()*.2f-.1f,.2f,unit()*.2f-.1f};
            e.drop=ItemDrop::MotionState::at({},speed,unit()*2*std::numbers::pi_v<float>);
            add(eid,std::move(e)); // The stack arrives via metadata slot 10.
        }
        const int thrown=ThrownItem::fromObject(e.object);
        if(e.object==50 || e.object==60 || thrown || e.object==76) {
            // fk: arrows carry their shooter and velocity; lh sends
            // thrown items with data=0 and a separate hm velocity packet.
            const int owner=r.i32();
            Position speed{};
            if(owner>0) speed={r.i16()/8000.,r.i16()/8000.,r.i16()/8000.};
            if(e.object==76) {
                e.rocketVelocity=owner>0?speed:Position{0,.05,0};
            } else if(e.object==60) {
                e.arrow.emplace(Position{},speed,eid);
                if(e.yaw==0 && e.pitch==0 && owner>0) {e.yaw=e.arrow->yaw;e.pitch=e.arrow->pitch;}
            } else if(thrown) {
                // bcy explicitly zeros spawn data for bottles, even if a
                // server provided it. hm supplies the launch velocity.
                const bool inlineVelocity=owner>0 && thrown!=Item::ExperienceBottle;
                e.thrown.emplace(Position{},inlineVelocity?speed:Position{},thrown,QRandomGenerator::global()->generate64());
                e.thrown->ready=inlineVelocity;
            } else {
                // bcy constructs its own full client fuse. The server's
                // actual fuse (e.g. chain ignition) isn't in the object packet.
                const float angle=float(QRandomGenerator::global()->generateDouble()*2*std::numbers::pi);
                e.tnt=Tnt::Primed::launch({},angle);
                if(owner>0) e.tnt->velocity=speed;
            }
            add(eid,std::move(e));
        }
        break;
    }
    case 0x0f: {
        int eid=r.var();Entity e;e.kind=r.u8();e.fixed=r.fixed();e.yaw=r.angle();e.pitch=r.angle();e.headYaw=r.angle();
        r.take(6);metadata(r,&e);add(eid,e);break;
    }
    case 0x11: { // fl: XP orbs are distinct from spawn-object entities.
        const int eid=r.var();
        Entity e;e.fixed=r.fixed();
        const int value=r.i16();
        auto unit=[] {return QRandomGenerator::global()->generateDouble();};
        e.orb=Experience::Orb::launch({},value,eid,unit);
        add(eid,std::move(e));break;
    }
    case 0x12: {
        int target=r.var();
        Position speed{r.i16()/8000.,r.i16()/8000.,r.i16()/8000.};
        if(target==playerId && events.velocity) events.velocity(speed);
        if(auto e=find(target)) {
            if(e->drop) e->drop->velocity=speed;
            if(e->orb) e->orb->velocity=speed;
            if(e->arrow) e->arrow->velocity=speed;
            if(e->thrown) {e->thrown->velocity=speed;e->thrown->ready=true;}
            if(e->tnt) e->tnt->velocity=speed;
            if(e->object==76) e->rocketVelocity=speed;
        }
        break;
    }
    case 0x13: {
        int n=r.count(4096);while(n--) entities.erase(r.var());break;
    }
    case 0x15:case 0x16:case 0x17: {
        auto e=find(r.var());
        if(id!=0x16) {
            for(int axis=0;axis<3;++axis) {
                int delta=r.i8();
                if(e) e->fixed[axis]=int(std::clamp(qint64(e->fixed[axis])+delta,qint64(-960000032),qint64(960000032)));
            }
        }
        if(id!=0x15) {
            float yaw=r.angle(),pitch=r.angle();
            if(e) {e->yaw=yaw;e->pitch=pitch;}
        }
        if(e) applyFixed(*e);
        break;
    }
    case 0x18: {
        auto e=find(r.var());auto fixed=r.fixed();float yaw=r.angle(),pitch=r.angle();
        if(e) {e->fixed=fixed;e->yaw=yaw;e->pitch=pitch;applyFixed(*e);}
        break;
    }
    case 0x19: {
        auto e=find(r.var());float yaw=r.angle();if(e) e->headYaw=yaw;break;
    }
    case 0x1a: {
        auto e=find(r.i32());int status=r.u8();
        if(e && status==2) e->hurt=10;
        if(e && status==3) e->dying=1;
        if(e && status==20 && events.spawnPuff) events.spawnPuff(e->target,e->kind);
        if(e && status==17 && e->object==76 && events.fireworkBurst)
            events.fireworkBurst(e->display,e->rocketVelocity,e->firework);
        if(e && events.mobFeedback && (status==6 || status==7 || (status>=12 && status<=14) || status==18))
            events.mobFeedback(*e,status);
        break;
    }
    case 0x1c: {
        const int entity=r.var();
        auto *tracked=find(entity);
        const int previousAir=tracked?tracked->air:300;
        std::optional<int> air;
        metadata(r,tracked,entity==playerId?&playerParticles:nullptr,&air,entity==playerId?&localAttachedArrows:nullptr);
        if(entity==playerId && air && events.air) events.air(*air);
        else if(tracked && previousAir<0 && air==0 && events.drowning) events.drowning(entity);
        break;
    }
    case 0x1d: { // ib (add entity effect)
        const int entity=r.var(),effect=r.u8(),amplifier=r.u8(),duration=r.var();
        r.u8(); // show particles
        if(entity==playerId && effect==19 && events.poison && duration>0 && duration<=32767)
            events.poison(duration,amplifier);
        if(entity==playerId && effect==13 && events.waterBreathing && duration>0 && duration<=32767)
            events.waterBreathing(duration);
        if(entity==playerId && effect==4 && events.miningFatigue && duration>0 && duration<=32767)
            events.miningFatigue(duration,amplifier);
        break;
    }
    case 0x1e: { // hc (remove entity effect)
        const int entity=r.var(),effect=r.u8();
        if(entity==playerId && effect==19 && events.poison) events.poison(0,0);
        if(entity==playerId && effect==13 && events.waterBreathing) events.waterBreathing(0);
        if(entity==playerId && effect==4 && events.miningFatigue) events.miningFatigue(0,0);
        break;
    }
    case 0x1f: { // ho: bar fraction, level, then cumulative experience.
        const float progress=r.f32();
        const int level=r.var(),total=r.var();
        if(!std::isfinite(progress)) invalid("invalid experience progress");
        if(events.experience) events.experience(std::clamp(progress,0.f,1.f),std::max(level,0),std::max(total,0));
        break;
    }
    case 0x21: {
        auto key=r.column();bool full=r.u8();unsigned mask=r.u16();int bytes=r.count(maxPacket);
        auto data=r.take(bytes);bool sky=dimension==0;
        if(full && !mask && !bytes) {
            if(events.column) events.column(key,true,0,{},sky);
            break;
        }
        if(bytes!=columnBytes(mask,sky,full)) invalid("incorrect chunk payload size");
        if(full) ++columns;
        if(events.column) events.column(key,full,mask,data,sky);
        break;
    }
    case 0x22: {
        auto [x,z]=r.column();
        int n=r.count(65536);
        while(n--) {
            auto packed=r.u16();auto state=r.count(4095);
            if(events.block) events.block({16*x+int(packed>>12),int(packed&255),16*z+int((packed>>8)&15)},state);
        }
        break;
    }
    case 0x23: {
        auto pos=unpackPosition(r.u64());auto state=r.count(4095);
        if(events.block) events.block(pos,state);
        break;
    }
    case 0x24: {
        const auto cell=unpackPosition(r.u64());
        const int action=r.u8(),value=r.u8(),block=r.var();
        if(block==52 && action==1 && events.spawnerReset) events.spawnerReset(cell);
        if(block==25 && events.noteBlock) events.noteBlock(cell,action,value);
        break;
    }
    case 0x26: {
        bool sky=r.u8();int n=r.count(256);
        std::vector<std::pair<Column,unsigned>> headers;headers.reserve(n);
        while(n--) {auto key=r.column();headers.emplace_back(key,r.u16());}
        for(auto [key,mask]:headers) {
            auto data=r.take(columnBytes(mask,sky,true));++columns;
            if(events.column) events.column(key,true,mask,data,sky);
        }
        break;
    }
    case 0x27: {
        const Position center{r.f32(),r.f32(),r.f32()};
        const float strength=r.f32();
        if(!validPosition(center)) invalid("invalid explosion position");
        if(!std::isfinite(strength) || strength<0) invalid("invalid explosion strength");
        // gk truncates the fractional center toward zero, including negatives.
        const BlockPosition cell{int(center[0]),int(center[1]),int(center[2])};
        const int n=r.i32();
        if(n<0 || r.left()!=qint64(n)*3+12) invalid("invalid explosion block count");
        std::vector<BlockPosition> cleared;
        cleared.reserve(n);
        for(int i=0;i<n;++i) cleared.push_back({cell[0]+r.i8(),cell[1]+r.i8(),cell[2]+r.i8()});
        const Position impulse{r.f32(),r.f32(),r.f32()};
        if(!std::ranges::all_of(impulse,[](double v){return std::isfinite(v) && std::abs(v)<=1.001;}))
            invalid("invalid explosion impulse");
        if(events.explosion) events.explosion(center,strength,cleared,impulse);
        break;
    }
    case 0x28: {
        const int event=r.i32();
        const auto cell=unpackPosition(r.u64());
        const int data=r.i32();
        const bool global=r.u8()!=0;
        if(events.worldEffect) events.worldEffect(cell,event,data,global);
        break;
    }
    case 0x2a: { // gr (particle); cy defines the VarInt tail length.
        const int type=r.i32();
        Particle::Packet packet{type,r.u8()!=0,{r.f32(),r.f32(),r.f32()},
                                {r.f32(),r.f32(),r.f32()},r.f32(),r.i32()};
        for(int i=0;i<Particle::arguments(type);++i) packet.args[i]=r.var();
        if(type>=0 && type<=41 && events.particles) events.particles(packet);
        break;
    }
    case 0x2b: {
        int reason=r.u8();float value=r.f32();
        if((reason==1 || reason==2 || reason==7 || reason==8) && events.weather && std::isfinite(value))
            events.weather(reason,value);
        if(reason==3 && std::isfinite(value) && value>=0 && value<4 && events.mode)
            events.mode(int(value),-1,false);
        if(reason==6 && events.arrowHitPlayer) events.arrowHitPlayer();
        if(reason==10 && events.elderCurse) events.elderCurse();
        break;
    }
    case 0x29: {
        auto name=r.string(256);
        Position pos{r.i32()/8.,r.i32()/8.,r.i32()/8.};
        float volume=r.f32(),pitch=r.u8()/63.f;
        if(events.sound && std::isfinite(volume)) events.sound(name,pos,volume,pitch);
        break;
    }
    case 0x2d: {
        int window=r.u8();auto kind=r.string(32);auto title=text(r.string(32767));int slotCount=r.u8();
        if(events.openWindow) events.openWindow(window,kind,title,slotCount);
        break;
    }
    case 0x2e: {
        int window=r.u8();
        if(events.closeWindow) events.closeWindow(window);
        break;
    }
    case 0x2f: {
        int window=r.i8(),index=r.i16();auto stack=r.stack();
        if(events.slot) events.slot(window,index,stack);
        break;
    }
    case 0x30: {
        int window=r.u8(),n=r.u16();if(n>1024) invalid("invalid window size");
        for(int index=0;index<n;++index) {
            auto item=r.stack();
            if(events.slot) events.slot(window,index,item);
        }
        break;
    }
    case 0x35: {
        const auto cell=unpackPosition(r.u64());
        const auto action=r.u8();
        if(action==1 && events.spawner) if(auto data=r.spawner()) events.spawner(cell,std::move(*data));
        break;
    }
    case 0x31: {
        int window=r.u8(),property=r.i16(),value=r.i16();
        if(events.windowProperty) events.windowProperty(window,property,value);
        break;
    }
    case 0x32: {
        int window=r.u8(),serial=r.u16();bool ok=r.u8();
        if(!ok) {
            // bcy acknowledges rejections; the server sends window contents
            // and cursor to replace the prediction.
            Write ack;ack.u8(window);ack.u16(serial);ack.u8(1);send(0x0f,ack.data);
        }
        break;
    }
    case 0x38: {
        int action=r.count(4),n=r.count(4096);
        while(n--) {
            auto uuid=r.take(16).toByteArray();
            if(action==0) {
                auto name=r.string(16);
                int props=r.count(128);
                while(props--) {r.string(32767);r.string(32767);if(r.u8()) r.string(32767);}
                const int mode=r.var();r.var();if(r.u8()) r.string(32767);
                if(players.size()<4096 || players.contains(uuid)) {
                    players.insert_or_assign(uuid,name);playerModes.insert_or_assign(uuid,mode);
                }
            } else if(action==1) {
                const int mode=r.var();
                if(auto it=playerModes.find(uuid);it!=playerModes.end()) it->second=mode;
            } else if(action==2) r.var();
            else if(action==3) {if(r.u8()) r.string(32767);}
            else {players.erase(uuid);playerModes.erase(uuid);}
        }
        break;
    }
    case 0x39: {
        flags=r.u8();flySpeed=r.f32();walkSpeed=r.f32();
        if(!std::isfinite(flySpeed)||!std::isfinite(walkSpeed)) invalid("invalid player abilities");
        if(events.abilities) events.abilities(flags,flySpeed,walkSpeed);
        break;
    }
    case 0x3a: {
        QStringList list;
        int n=r.count(4096);
        while(n--) list.append(r.string(32767));
        if(events.completions) events.completions(std::move(list));
        break;
    }
    case 0x40:fail(text(r.string(32767)));break;
    case 0x48: {
        r.string(32767);
        auto hash=r.string(40);
        Write declined;declined.string(hash);declined.var(1);send(0x19,declined.data);
        break;
    }
    default:break;
    }
}
void Client::tickEntities(const World &world,std::optional<Experience::Target> player) {
    std::vector<Experience::Target> targets;
    if(std::ranges::any_of(entities,[](const auto &pair){return pair.second.orb.has_value();})) {
        if(player && positioned) {player->id=playerId;targets.push_back(*player);}
        for(const auto &[id,e]:entities) if(!e.playerUuid.isEmpty() && !e.dying) {
            const auto it=playerModes.find(e.playerUuid);
            if(it==playerModes.end() || it->second!=3) targets.push_back({id,e.display,e.crouch?1.54f:1.62f});
        }
    }
    for(auto &[_,e]:entities) {
        if(e.orb) {
            auto &orb=*e.orb;
            if(e.steps) {orb.correct(e.target,world);e.steps=0;}
            orb.tick(world,false,targets,[]{return float(QRandomGenerator::global()->generateDouble());},
                [&](const char *name,Vec p,float gain,float pitch) {
                    if(events.sound) events.sound(QString::fromLatin1(name),p,gain,pitch);
                });
            e.previous=orb.last;e.display=orb.pos;
            continue;
        }
        if(e.drop) {
            auto &drop=*e.drop;
            if(e.steps) {drop.correct(e.target,world);e.steps=0;}
            drop.tick(world,false,[&](const char *name,Vec p,float gain,float pitch) {
                if(events.sound) events.sound(QString::fromLatin1(name),p,gain,pitch);
            },[&](Vec p,Vec v){if(events.itemSplash) events.itemSplash(p,v);},
            []{},[]{return float(QRandomGenerator::global()->generateDouble());});
            e.previous=drop.last;e.display=drop.pos;
            continue;
        }
        if(e.tnt) {
            e.tnt->tick(world,[&](Vec p){if(events.tntSmoke) events.tntSmoke(p);});
            continue;
        }
        if(e.object==76) {
            // wt predicts a rocket tick between the server's position corrections.
            auto &v=e.rocketVelocity;
            v[0]*=1.15;v[1]+=.04;v[2]*=1.15;
            for(auto &axis:v) axis=std::clamp(axis,-4.,4.);
            e.previous=e.display;
            bool grounded=false;
            const SmallEntity::Terrain terrain{world};
            e.display=SmallEntity::feet(terrain.move(SmallEntity::bounds(e.display,.25),v,grounded));
            if(events.rocketSpark) {
                auto nozzle=e.display;nozzle[1]-=.3;
                events.rocketSpark(nozzle,v);
            }
            continue;
        }
        if(e.thrown) {
            e.thrown->tick(world,false,[](Vec,Vec,bool){return false;},
                [&](Vec p){if(events.thrownItemImpact) events.thrownItemImpact(*e.thrown,p);},
                [&](Vec p,Vec v){if(events.thrownItemBubbles) events.thrownItemBubbles(p,v);},
                [&](Vec p,Vec v){if(events.thrownItemSplash) events.thrownItemSplash(p,v);});
            continue;
        }
        if(e.arrow) {
            // Only the server decides whether an entity was hit or removed.
            // Predict flight and local terrain contact between position packets.
            e.arrow->tick(world,[](auto,auto,auto){return std::optional<int>{};},
                          [](int,int){return false;},[](Vec,float){},[&](int particle,Vec p,Vec v) {
                              if(events.arrowParticle) events.arrowParticle(particle,p,v);
                          });
            continue;
        }
        if(e.swing) --e.swing;
        if(e.useTicks>=0 && e.useTicks<Bow::maxUse) ++e.useTicks;
        if(e.hurt) --e.hurt;
        if(e.dying && e.dying<20) ++e.dying;
        e.previous=e.display;
        if(e.steps) {
            for(int a=0;a<3;++a) e.display[a]+=(e.target[a]-e.display[a])/e.steps;
            --e.steps;
        }
        const auto distance=std::hypot(e.display[0]-e.previous[0],e.display[2]-e.previous[2]);
        e.walk+=(float(std::min(1.,4*distance))-e.walk)*.4f;
        e.phase+=e.walk;
    }
}
void Client::controls(int distance,int skinMask,QString locale,int chatMode,bool colors) {
    Write w;w.string(locale.left(7));w.u8(std::clamp(distance,2,16));w.u8(std::clamp(chatMode,0,2));w.u8(colors);w.u8(skinMask);
    send(0x15,w.data);
}
void Client::action(int id) {
    Write w;w.var(playerId);w.var(id);w.var(0);send(0x0b,w.data);
}
void Client::movement(Position pos,float yaw,float pitch,bool onGround,bool sneak,bool sprint) {
    if(!positioned || !validPosition(pos)) return;
    if(sneak!=reportedSneak) {action(sneak?0:1);reportedSneak=sneak;}
    if(sprint!=reportedSprint) {action(sprint?3:4);reportedSprint=sprint;}
    Write w;for(auto a:pos) w.f64(a);w.f32(yaw);w.f32(pitch);w.u8(onGround);
    send(0x06,w.data);
}
void Client::motionConfirm(Position pos,float yaw,float pitch) {movement(pos,yaw,pitch,false,reportedSneak,reportedSprint);}
void Client::select(int slot) {
    if(slot==lastSlot || slot<0 || slot>8) return;
    lastSlot=slot;Write w;w.u16(slot);send(0x09,w.data);
}
void Client::flying(bool enabled) {
    if(enabled && !(flags&4)) return;
    Write w;w.u8(enabled?flags|2:flags&~2);w.f32(flySpeed);w.f32(walkSpeed);send(0x13,w.data);
}
void Client::creativeSlot(int index,ItemStack s) {
    Write w;w.u16(index);w.stack(s);send(0x10,w.data);
}
void Client::dig(int action,BlockPosition cell,int side) {
    Write w;w.var(action);w.u64(packPosition(cell));w.u8(side);send(0x07,w.data);
}
void Client::swing() {send(0x0a);}
void Client::rightClick(BlockPosition cell,int side,ItemStack stack,const Position &hit) {
    Write w;w.u64(packPosition(cell));w.u8(side);w.stack(stack);
    for(int i=0;i<3;++i) w.u8(unsigned(std::clamp(int(16*(hit[i]-cell[i])),0,16)));
    send(0x08,w.data);
}
void Client::entity(int id,int action) {Write w;w.var(id);w.var(action);send(0x02,w.data);}
void Client::windowClick(int window,int slot,int button,int mode,ItemStack expected) {
    Write w;w.u8(window);w.u16(slot);w.u8(button);w.u16(++transaction);w.u8(mode);w.stack(expected);
    send(0x0e,w.data);
}
void Client::closeWindow(int window) {Write w;w.u8(window);send(0x0d,w.data);}
void Client::chat(QString line) {Write w;w.string(line.left(100));send(0x01,w.data);}
void Client::complete(QString prefix,std::optional<BlockPosition> target) {
    Write w;w.string(prefix.left(100));w.u8(target.has_value());if(target) w.u64(packPosition(*target));
    send(0x14,w.data);
}
void Client::respawn() {Write w;w.var(0);send(0x16,w.data);}
}
