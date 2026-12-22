#pragma once
#include "item_stack.hpp"
#include "item_drop.hpp"
#include "experience.hpp"
#include "arrow.hpp"
#include "particle_event.hpp"
#include "thrown_item.hpp"
#include "tnt.hpp"
#include <QByteArrayView>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QImage>
#include <QStringList>
#include <QTcpSocket>
#include <array>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace Multiplayer {
using Position=std::array<double,3>;
using BlockPosition=std::array<int,3>;
using Column=std::pair<int,int>;

struct Address {
    QString host;
    quint16 port=25565;
    static std::optional<Address> parse(QString input);
};
struct Status {
    QString description,version;
    int protocol=-1,online=0,maximum=0,latency=-1;
    QImage icon;
};
void queryStatus(QObject &owner,Address address,std::function<void(std::optional<Status>)> done);
struct Entity {
    int kind=0; // 0 denotes another player. Living mobs use the Java type ID.
    std::array<int,3> fixed{};
    Position previous{},display{},target{};
    float yaw=0,pitch=0,headYaw=0,walk=0,phase=0;
    int steps=0,swing=0,hurt=0,dying=0;
    int air=300,attachedArrows=0;
    unsigned modelParts=0;
    int useTicks=-1;
    bool crouch=false,burning=false,baby=false,villager=false,witherSkeleton=false;
    Particle::Status particles;
    ItemStack held;
    QByteArray playerUuid;
    std::array<ItemStack,4> armor{}; // Boots, leggings, chestplate, helmet (packet order)
    int object=0; // spawn-object type; distinct from living entities
    std::optional<ItemDrop::MotionState> drop;
    std::optional<Experience::Orb> orb;
    std::optional<Arrow::Flight> arrow;
    std::optional<ThrownItem::Flight> thrown;
    std::optional<Tnt::Primed> tnt;
    Position rocketVelocity{};
    std::vector<Particle::FireworkStar> firework;
};
struct SpawnerData {
    QString mob;
    int delay=0,minDelay=200,playerRange=16;
    bool baby=false,villager=false,wither=false;
};
struct Events {
    std::function<void(int,int,bool)> mode;
    std::function<void(Position,float,float,unsigned)> position;
    std::function<void(Position)> velocity;
    std::function<void(Column,bool,unsigned,QByteArrayView,bool)> column;
    std::function<void(BlockPosition,unsigned)> block;
    std::function<void(BlockPosition,SpawnerData)> spawner;
    std::function<void(BlockPosition)> spawnerReset;
    std::function<void(BlockPosition,int,int,bool)> worldEffect;
    std::function<void(BlockPosition,int,int)> noteBlock;
    std::function<void(const Particle::Packet &)> particles;
    std::function<void(Position,float,const std::vector<BlockPosition> &,Position)> explosion;
    std::function<void(Position)> tntSmoke;
    std::function<void(Position,Position)> rocketSpark;
    std::function<void(Position,Position,const std::vector<Particle::FireworkStar> &)> fireworkBurst;
    std::function<void()> elderCurse;
    std::function<void(ThrownItem::Flight &,Position)> thrownItemImpact;
    std::function<void(ItemStack,const ItemDrop::MotionState &,std::optional<int>)> itemCollection;
    std::function<void(const Experience::Orb &,std::optional<int>)> orbCollection;
    std::function<void(const Arrow::Flight &,std::optional<int>)> arrowCollection;
    std::function<void(int,Position,Position)> arrowParticle;
    std::function<void()> arrowHitPlayer;
    std::function<void(float,int,int)> experience;
    std::function<void(Position,Position)> itemSplash;
    std::function<void(Position,Position)> thrownItemBubbles;
    std::function<void(Position,Position)> thrownItemSplash;
    std::function<void(int,bool)> critical;
    std::function<void(const Entity &,int)> mobFeedback;
    std::function<void(int,int)> poison;
    std::function<void(int)> waterBreathing;
    std::function<void(int,int)> miningFatigue;
    std::function<void(int)> air;
    std::function<void(int)> drowning;
    std::function<void(Position,int)> spawnPuff;
    std::function<void(float,int,float)> health;
    std::function<void(int,float,float)> abilities;
    std::function<void(int,int,ItemStack)> slot;
    std::function<void(int,QString,QString,int)> openWindow;
    std::function<void(int)> closeWindow;
    std::function<void(int,int,int)> windowProperty;
    std::function<void(QString,int)> chat;
    std::function<void(QStringList)> completions;
    std::function<void(QString,Position,float,float)> sound;
    std::function<void(qint64)> time;
    std::function<void(int,float)> weather;
    std::function<void()> resetWorld;
};

class Client : public QObject {
    QTcpSocket socket;
    enum Stage {Connecting, Login, Play, Failed} stage=Connecting;
    QByteArray input;
    qsizetype consumed=0;
    bool drainScheduled=false;
    int compression=-1,dimension=0,playerId=0,flags=0;
    bool positioned=false,reportedSneak=false,reportedSprint=false;
    float flySpeed=.05f,walkSpeed=.1f;
    int lastSlot=-1;
    int localAttachedArrows=0;
    QElapsedTimer received;
    QString error_;
    int columns=0;
    quint16 transaction=0;
    void drain();
    void process(QByteArrayView body);
    void send(int id,const QByteArray &body={});
    void action(int id);
    void fail(QString reason);
public:
    Events events;
    Particle::Status playerParticles;
    std::map<int,Entity> entities;
    std::map<QByteArray,QString> players;
    std::map<QByteArray,int> playerModes;
    Client(Address address,QString name);
    ~Client() override;
    QString error() const {return error_;}
    bool loggedIn() const {return stage==Play;}
    bool hasPosition() const {return positioned;}
    int worldDimension() const {return dimension;}
    int localEntityId() const {return playerId;}
    int attachedArrows() const {return localAttachedArrows;}
    int receivedColumns() const {return columns;}
    void poll();
    void tickEntities(const World &world,std::optional<Experience::Target> player);
    void movement(Position pos,float yaw,float pitch,bool onGround,bool sneak=false,bool sprint=false);
    void motionConfirm(Position pos,float yaw,float pitch);
    void controls(int distance,int skinMask,QString locale,int chatMode=0,bool colors=true);
    void select(int slot);
    void flying(bool flying);
    void creativeSlot(int index,ItemStack);
    void dig(int action,BlockPosition cell={},int side=0);
    void swing();
    void rightClick(BlockPosition cell,int side,ItemStack,const Position &hit={});
    void entity(int id,int action);
    void windowClick(int window,int slot,int button,int mode,ItemStack expected={});
    void closeWindow(int window);
    void chat(QString);
    void complete(QString,std::optional<BlockPosition> target={});
    void respawn();
};

BlockPosition unpackPosition(quint64);
quint64 packPosition(BlockPosition);
ItemStack decodeStack(int id,int count,int metadata);
std::pair<int,int> encodeStack(ItemStack);
}
