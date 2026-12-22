#pragma once
#include "bow.hpp"
#include "particle_event.hpp"
#include "view.hpp"
#include <QJsonArray>
#include <QJsonObject>

namespace Arrow {
constexpr std::uint64_t localShooter=UINT64_MAX;
inline float length(Vec v) {return float(std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]));}
inline float angle(double y,double x) {return float(std::atan2(y,x)*180/double(std::numbers::pi_v<float>));}

// aug.a(aui,aui) tests intersections with the boundary, even when the
// segment starts inside. An overlap without crossing a face is not a hit.
inline std::optional<double> entityIntercept(Box box,Vec start,Vec end) {
    constexpr float margin=.3f;
    double nearest=2;
    for(int axis=0;axis<3;++axis) {
        const double d=end[axis]-start[axis];
        if(d*d<1.0000000116860974e-7) continue;
        for(double plane:{box.lo[axis]-margin,box.hi[axis]+margin}) {
            const double t=(plane-start[axis])/d;
            if(t<0 || t>1 || t>=nearest) continue;
            bool inside=true;
            for(int i=0;i<3;++i) if(i!=axis) {
                const auto p=start[i]+(end[i]-start[i])*t;
                inside&=p>=box.lo[i]-margin && p<=box.hi[i]+margin;
            }
            if(inside) nearest=t;
        }
    }
    return nearest<=1?std::optional(nearest):std::nullopt;
}

inline bool water(const World &world,Vec p) {
    // pk.W contracts both ends by .4F. aug sorts the resulting reversed
    // vertical extents (.4F and .5F-.4F) before the final .001 inset.
    const Box probe{{p[0]-.249,p[1]+.501-.4f,p[2]-.249},
                    {p[0]+.249,p[1]+.4f-.001,p[2]+.249}};
    const auto lo=blockAt(probe.lo),hi=blockAt(probe.hi);
    for(int x=lo[0];x<=hi[0];++x) for(int z=lo[2];z<=hi[2];++z) for(int y=lo[1];y<=hi[1];++y)
        if(Item::water(world.get({x,y,z}))) return true;
    return false;
}

struct Flight {
    Vec pos{},previous{},velocity{};
    Cell embeddedCell{-1,-1,-1};
    Block embeddedBlock=Item::Air;
    float yaw=0,pitch=0,previousYaw=0,previousPitch=0;
    double damage=2;
    std::uint64_t shooter=0;
    int groundTicks=0,airTicks=0,shake=0,fire=0,punch=0,pickup=0;
    bool embedded=false,gone=false,critical=false;
    worldgen::detail::JavaRandom random{0};

    Flight()=default;
    Flight(Vec start,Vec speed,std::uint64_t randomSeed=0):pos(start),previous(start),velocity(speed),random(randomSeed) {
        aim();
    }
    float horizontal() const {return float(std::sqrt(velocity[0]*velocity[0]+velocity[2]*velocity[2]));}
    void aim() {
        previousYaw=yaw=angle(velocity[0],velocity[2]);
        previousPitch=pitch=angle(velocity[1],horizontal());
    }
    // wq(adm,pr,float), using the player's eye origin and the same signed
    // Gaussian spread as the aimed skeleton constructor.
    static Flight player(Vec eyes,float yaw,float pitch,float draw,const ItemStack &bow,bool creative,std::uint64_t seed) {
        constexpr float pi=std::numbers::pi_v<float>;
        const float y=yaw/180.f*pi,p=pitch/180.f*pi;
        eyes[0]-=trig(y,true)*.16f;eyes[1]-=.1f;eyes[2]-=trig(y)*.16f;
        Vec direction{-trig(y)*trig(p,true),-trig(p),trig(y,true)*trig(p,true)};
        const float magnitude=length(direction),speed=(draw*2.f)*1.5f;
        Flight shot(eyes,{},seed);
        for(int i=0;i<3;++i) {
            const double spread=shot.random.gaussian();
            const int sign=shot.random.boolean()?-1:1;
            shot.velocity[i]=(direction[i]/magnitude+spread*sign*.0075f)*speed;
        }
        shot.aim();
        shot.shooter=localShooter;
        shot.critical=draw==1.f;
        if(const auto power=Bow::level(bow,48)) shot.damage+=power*.5+.5;
        shot.punch=Bow::level(bow,49);
        shot.fire=Bow::level(bow,50)?2000:0;
        shot.pickup=Bow::unlimited(creative,bow)?2:1;
        return shot;
    }
    static std::optional<Flight> skeleton(Vec eyes,Vec target,float targetHeight,float factor,
                                          int difficulty,std::uint64_t shooter,std::uint64_t seed,
                                          worldgen::detail::JavaRandom &shooterRandom) {
        eyes[1]-=.1f;
        Vec delta{target[0]-eyes[0],target[1]+targetHeight/3.f-eyes[1],target[2]-eyes[2]};
        const double horizontal=float(std::sqrt(delta[0]*delta[0]+delta[2]*delta[2]));
        if(horizontal<1e-7) return {};
        Flight shot({eyes[0]+delta[0]/horizontal,eyes[1],eyes[2]+delta[2]/horizontal},{},seed);
        delta[1]+=float(horizontal*.2f);
        const float magnitude=length(delta);
        const float inaccuracy=14-difficulty*4;
        for(int i=0;i<3;++i) {
            auto gaussian=shot.random.gaussian();
            const int sign=shot.random.boolean()?-1:1;
            shot.velocity[i]=(delta[i]/magnitude+gaussian*sign*.0075f*inaccuracy)*1.6f;
        }
        shot.aim();
        shot.shooter=shooter;
        shot.damage=factor*2.f+(shooterRandom.gaussian()*.25+difficulty*.11f);
        return shot;
    }
    void correct(Vec at,float angleYaw,float anglePitch) {
        pos=previous=at;previousYaw=yaw=angleYaw;previousPitch=pitch=anglePitch;
    }
    Box bounds(Vec at) const {return {{at[0]-.25,at[1],at[2]-.25},{at[0]+.25,at[1]+.5,at[2]+.25}};}
    bool collectible(Box player,bool creative) const {
        for(int i:{0,2}) {player.lo[i]-=1;player.hi[i]+=1;}
        player.lo[1]-=.5;player.hi[1]+=.5;
        return !gone && embedded && !shake && (pickup==1 || (pickup==2 && creative)) && player.overlap(bounds(pos));
    }
    int impactDamage() {
        int amount=std::max(0,int(std::ceil(length(velocity)*damage)));
        if(critical) amount+=random.integer(amount/2+2);
        return amount;
    }
    void applyPunch(Vec &movement) const {
        const auto speed=horizontal();
        if(punch>0 && speed>0) {
            movement[0]+=velocity[0]*punch*.6f/speed;
            movement[1]+=.1;
            movement[2]+=velocity[2]*punch*.6f/speed;
        }
    }
    void hitSound(const auto &sound) {sound(pos,1.2f/(random.unitFloat()*.2f+.9f));}
    void tick(const World &world,const auto &findTarget,const auto &onHit,const auto &sound) {
        tick(world,findTarget,onHit,sound,[](int,Vec,Vec){});
    }
    void tick(const World &world,const auto &findTarget,const auto &onHit,const auto &sound,const auto &particle) {
        tick(world,findTarget,onHit,sound,particle,[](Cell){});
    }
    void tick(const World &world,const auto &findTarget,const auto &onHit,const auto &sound,const auto &particle,const auto &onBlock) {
        previous=pos;previousYaw=yaw;previousPitch=pitch;
        if(gone) return;
        const auto cell=blockAt(pos);
        if(!world.cached({cell[0]>>4,cell[2]>>4})) return;
        auto end=displacement(pos,velocity);
        if(!embedded && world.natural()) {
            // Block rays can query neighbor cells for stairs and fences.
            // Freeze at the streaming boundary instead of generating terrain
            // on the game thread or clipping through an unloaded wall.
            const int x0=int(std::floor(std::min(pos[0],end[0])-1))>>4,x1=int(std::floor(std::max(pos[0],end[0])+1))>>4;
            const int z0=int(std::floor(std::min(pos[2],end[2])-1))>>4,z1=int(std::floor(std::max(pos[2],end[2])+1))>>4;
            for(int x=x0;x<=x1;++x) for(int z=z0;z<=z1;++z) if(!world.cached({x,z})) return;
        }
        if(shake) --shake;
        if(fire) --fire;
        if(fire && water(world,pos)) fire=0;
        if(embedded) {
            if(!world.cached({embeddedCell[0]>>4,embeddedCell[2]>>4})) return;
            if(world.get(embeddedCell)==embeddedBlock) {gone=++groundTicks>=1200;return;}
            embedded=false;groundTicks=airTicks=0;
            for(auto &v:velocity) v*=random.unitFloat()*.2f;
            return;
        }
        ++airTicks;
        // wq moves its coordinate fields before the water check, but only
        // replaces its bounding box afterward. Sample the old box for drag.
        const bool wet=water(world,pos);
        const auto block=pickBlock(world,pos,end,BlockPick::Projectile);
        if(block) end=block->point;
        if(auto target=findTarget(pos,end,airTicks<5?std::optional(shooter):std::nullopt)) {
            if(onHit(*target,impactDamage())) {
                hitSound(sound);gone=true;return;
            }
            for(auto &v:velocity) v*= -.1f;
            yaw+=180;previousYaw+=180;airTicks=0;
        } else if(block) {
            embedded=true;embeddedCell=block->cell;embeddedBlock=world.get(embeddedCell);shake=7;critical=false;
            for(int i=0;i<3;++i) velocity[i]=float(end[i]-pos[i]);
            if(const auto speed=length(velocity);speed>1e-7f) pos=displacement(pos,velocity,-double(.05f)/speed);
            hitSound(sound);
            onBlock(embeddedCell);
        }
        if(critical)
            for(int i=0;i<4;++i) particle(Particle::Critical,displacement(pos,velocity,i*.25),
                                         {-velocity[0],-velocity[1]+.2,-velocity[2]});
        pos=displacement(pos,velocity);
        if(wet) {
            fire=0;
            for(int i=0;i<4;++i) particle(Particle::Bubble,displacement(pos,velocity,-.25),velocity);
        }
        yaw=angle(velocity[0],velocity[2]);
        pitch=angle(velocity[1],horizontal());
        auto smooth=[](float &old,float value) {
            while(value-old< -180.f) old-=360.f;
            while(value-old>=180.f) old+=360.f;
            return old+(value-old)*.2f;
        };
        yaw=smooth(previousYaw,yaw);pitch=smooth(previousPitch,pitch);
        for(auto &v:velocity) v*=wet?.6f:.99f;
        velocity[1]-=.05f;
        gone=pos[1]<-64;
    }
    QJsonObject save() const {
        return {{"pos",QJsonArray{pos[0],pos[1],pos[2]}},{"vel",QJsonArray{velocity[0],velocity[1],velocity[2]}},
                {"rot",QJsonArray{yaw,pitch}},{"block",QJsonArray{embeddedCell[0],embeddedCell[1],embeddedCell[2],embeddedBlock}},
                {"ground",embedded},{"life",groundTicks},{"air",airTicks},{"shake",shake},{"damage",damage},
                {"shooter",QString::number(shooter)},{"random",qint64(random.rawState())},
                {"pickup",pickup},{"punch",punch},{"fire",fire},{"critical",critical}};
    }
    static std::optional<Flight> restore(const QJsonObject &data) {
        auto p=data["pos"].toArray(),v=data["vel"].toArray(),r=data["rot"].toArray(),b=data["block"].toArray();
        if(p.size()!=3 || v.size()!=3 || r.size()!=2 || b.size()!=4) return {};
        Flight shot;
        for(int i=0;i<3;++i) {
            shot.pos[i]=p[i].toDouble(INFINITY);shot.velocity[i]=v[i].toDouble(INFINITY);
            shot.embeddedCell[i]=b[i].toInt(30000001);
            if(std::abs(shot.pos[i])>30000000 || std::abs(shot.velocity[i])>16 ||
               std::abs(double(shot.embeddedCell[i]))>30000000) return {};
        }
        if(shot.pos[1]<-64 || shot.pos[1]>4096) return {};
        shot.correct(shot.pos,float(std::remainder(r[0].toDouble(),360.)),float(std::remainder(r[1].toDouble(),360.)));
        shot.embeddedBlock=Block(std::clamp(b[3].toInt(),0,65535));
        shot.embedded=data["ground"].toBool();shot.groundTicks=std::clamp(data["life"].toInt(),0,1199);
        shot.airTicks=std::clamp(data["air"].toInt(),0,1'000'000);shot.shake=std::clamp(data["shake"].toInt(),0,7);
        shot.damage=std::clamp(data["damage"].toDouble(2),0.,130.);
        shot.pickup=std::clamp(data["pickup"].toInt(),0,2);
        shot.punch=std::clamp(data["punch"].toInt(),0,255);
        shot.fire=std::clamp(data["fire"].toInt(),0,32767);
        shot.critical=data["critical"].toBool() && !shot.embedded;
        shot.shooter=data["shooter"].toString().toULongLong();
        shot.random.restoreRawState(std::uint64_t(data["random"].toInteger()));
        return shot;
    }
};
}
