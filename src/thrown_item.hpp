#pragma once
#include "arrow.hpp"
#include "water_current.hpp"

namespace ThrownItem {
inline constexpr std::array items{Item::Snowball,Item::Egg,Item::ExperienceBottle};
inline constexpr int variant(int item) {
    for(int i=0;i<int(items.size());++i) if(items[i]==item) return i;
    return -1;
}
inline constexpr bool supported(int item) {return variant(item)>=0;}
inline constexpr int fromObject(int object) {
    switch(object) {
    case 61:return Item::Snowball;
    case 62:return Item::Egg;
    case 75:return Item::ExperienceBottle;
    default:return Item::Air;
    }
}
inline constexpr const char *saveKey(int item) {
    switch(item) {
    case Item::Egg:return "eggs";
    case Item::ExperienceBottle:return "experienceBottles";
    default:return "snowballs";
    }
}
// xb draws from the world RNG before constructing any of the orbs.
inline void bottleImpact(Vec at,worldgen::detail::JavaRandom &worldRandom,
                         const auto &smash,const auto &award) {
    smash(blockAt(at),0);
    const int first=worldRandom.integer(5);
    award(at,3+first+worldRandom.integer(5));
}
// wy uses a .25x.25 body, and pk.W grows it vertically by -.4F.
inline bool water(const World &world,Vec p,Vec &velocity) {
    return WaterCurrent::apply(world,{{p[0]-.124,p[1]+.25-.4f+.001,p[2]-.124},
                                     {p[0]+.124,p[1]+.4f-.001,p[2]+.124}},velocity);
}

struct Flight {
    Vec pos{},previous{},velocity{};
    worldgen::detail::JavaRandom random{0};
    int item=Item::Snowball;
    float yaw=0;
    int airTicks=0;
    bool gone=false,ready=true,inWater=false,ticked=false,hasThrower=true;

    Flight()=default;
    Flight(Vec at,Vec speed,int type=Item::Snowball,std::uint64_t seed=0)
        :pos(at),previous(at),velocity(speed),random(seed),item(type) {}
    static Flight launch(Vec eyes,float yaw,float pitch,std::uint64_t seed,int item=Item::Snowball) {
        const float y=yaw/180.f*std::numbers::pi_v<float>,p=pitch/180.f*std::numbers::pi_v<float>;
        const bool bottle=item==Item::ExperienceBottle;
        const float vertical=bottle?(pitch-20.f)/180.f*std::numbers::pi_v<float>:p;
        eyes[0]-=trig(y,true)*.16f;eyes[1]-=.1f;eyes[2]-=trig(y)*.16f;
        Vec speed{-trig(y)*trig(p,true)*.4f,-trig(vertical)*.4f,trig(y,true)*trig(p,true)*.4f};
        const float magnitude=Arrow::length(speed);
        Flight shot(eyes,{},item,seed);
        for(auto &v:speed) v=(v/magnitude+shot.random.gaussian()*.0075f)*(bottle?.7f:1.5f);
        shot.velocity=speed;
        shot.yaw=degrees(std::atan2(speed[0],speed[2]));
        return shot;
    }
    static float degrees(double radians) {return float(radians*180/std::numbers::pi_v<float>);}
    // wz draws the second number only after the egg succeeds at hatching.
    int hatch() {return random.integer(8)==0?(random.integer(32)==0?4:1):0;}
    Vec shellVelocity() {
        return {(random.unitFloat()-.5)*.08,(random.unitFloat()-.5)*.08,(random.unitFloat()-.5)*.08};
    }
    void correct(Vec at) {pos=previous=at;}
    Box bounds(Vec at) const {return {{at[0]-.125,at[1],at[2]-.125},{at[0]+.125,at[1]+.25,at[2]+.125}};}
    void tick(const World &world,bool authoritative,const auto &onEntity,const auto &poof,const auto &bubbles,const auto &splash) {
        previous=pos;
        if(gone || !ready) return;
        if(pos[1]<-64) {gone=true;return;}
        // Include neighbors queried by fluid flow and block shapes. No
        // synchronous terrain generation if the shot outruns streaming.
        const auto endGuess=displacement(pos,velocity);
        const auto low=blockAt({std::min(pos[0],endGuess[0])-1.2,pos[1],std::min(pos[2],endGuess[2])-1.2});
        const auto high=blockAt({std::max(pos[0],endGuess[0])+1.2,pos[1],std::max(pos[2],endGuess[2])+1.2});
        for(int x=low[0]>>4;x<=high[0]>>4;++x) for(int z=low[2]>>4;z<=high[2]>>4;++z)
            if(!world.cached({x,z})) return;

        airTicks=std::min(airTicks+1,5);
        const bool wet=water(world,pos,velocity);
        if(ticked && wet && !inWater) splash(pos,velocity);
        ticked=true;inWater=wet;
        const auto end=displacement(pos,velocity);
        // wy uses the default ray, so even selectable plants can stop it.
        const auto block=pickBlock(world,pos,end);
        const bool entity=authoritative && onEntity(pos,block?block->point:end,hasThrower && airTicks<5);
        if(entity || block) {
            // Impact uses the pre-move position. A remote bottle waits for
            // the server's world event; wx/wz emit their poofs locally.
            if(authoritative || item!=Item::ExperienceBottle) poof(pos);
            if(authoritative) gone=true;
        }
        pos=end;
        yaw+=std::remainder(degrees(std::atan2(velocity[0],velocity[2]))-yaw,360.f)*.2f;
        if(wet) bubbles(displacement(pos,velocity,-.25),velocity);
        for(auto &v:velocity) v*=wet?.8f:.99f;
        velocity[1]-=item==Item::ExperienceBottle?.07f:.03f;
    }
    QJsonObject save() const {
        QJsonObject state{{"pos",QJsonArray{pos[0],pos[1],pos[2]}},{"vel",QJsonArray{velocity[0],velocity[1],velocity[2]}}};
        if(!hasThrower) state["hasThrower"]=false;
        if(item==Item::Egg) {
            state["yaw"]=yaw;
            state["random"]=qint64(random.rawState());
        }
        return state;
    }
    static std::optional<Flight> restore(const QJsonObject &object,int item=Item::Snowball,std::uint64_t seed=0) {
        const auto p=object["pos"].toArray(),v=object["vel"].toArray();
        if(p.size()!=3 || v.size()!=3) return {};
        Flight shot({}, {}, item, seed);
        shot.hasThrower=object["hasThrower"].toBool(true);
        for(int i=0;i<3;++i) {
            shot.pos[i]=p[i].toDouble(INFINITY);shot.velocity[i]=v[i].toDouble(INFINITY);
            if(std::abs(shot.pos[i])>30'000'000 || std::abs(shot.velocity[i])>16) return {};
        }
        if(shot.pos[1]<-64 || shot.pos[1]>4096) return {};
        shot.previous=shot.pos;
        if(item==Item::Egg) {
            shot.yaw=float(std::remainder(object["yaw"].toDouble(),360.));
            if(auto raw=object["random"].toInteger(-1);raw>=0 && raw<(1LL<<48)) shot.random.restoreRawState(raw);
        }
        return shot; // wy does not persist the thrower's first five air ticks.
    }
};

inline float pitch(float uniform) {return .4f/(uniform*.4f+.8f);}
}
