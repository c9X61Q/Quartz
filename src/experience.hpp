#pragma once
#include "small_entity.hpp"
#include <limits>
#include <span>

namespace Experience {
// wn.ck: points required to complete the current level.
constexpr int toNext(int level) {
    if(level>=30) return int(std::min(112+9LL*(level-30),1LL*std::numeric_limits<int>::max()));
    return level>=15?37+5*(level-15):7+2*level;
}
struct Player {
    int level=0,total=0;
    float progress=0;
    int cooldown=0,lastChime=0;
    void grant(int points,int tick,auto chime) {
        points=std::clamp(points,0,std::numeric_limits<int>::max()-total);
        progress+=float(points)/toNext(level);
        total+=points;
        while(progress>=1.f) {
            progress=(progress-1.f)*toNext(level);
            if(level<std::numeric_limits<int>::max()) ++level;
            if(level%5==0 && tick-lastChime>100) {
                lastChime=tick;
                chime(.75f*std::min(1.f,level/30.f));
            }
            progress/=toNext(level);
        }
    }
    int lostOnDeath() const {return level>=15?100:level*7;}
    bool canCollect(int delay) const {return delay==0 && cooldown==0;}
    void collect(int value,int tick,auto chime) {
        cooldown=2;
        grant(value,tick,chime);
    }
    void tick() {if(cooldown>0) --cooldown;}
};
inline constexpr std::array<int,11> denominations{1,3,7,17,37,73,149,307,617,1237,2477};
constexpr int tileIndex(int value) {
    int i=int(denominations.size())-1;
    while(i>0 && value<denominations[i]) --i;
    return i;
}
constexpr int split(int value) {return denominations[tileIndex(value)];}
inline int orePoints(int item,auto random) {
    using namespace Item;
    switch(item) {
    case CoalOre:return random(3);
    case DiamondOre:return 3+random(5);
    case LapisOre:return 2+random(4);
    case RedstoneOre:return 1+random(5);
    case Spawner: {
        const int a=random(15);
        return 15+a+random(15);
    }
    default:return 0;
    }
}
struct Target {
    int id;
    Vec feet;
    float eyes;
};
struct Orb {
    Vec last{},pos{},velocity{};
    int value=1,id=0,age=0,frame=0,delay=0,health=5,fire=0;
    double size=.5;
    bool grounded=false;
    std::optional<int> target;
    int checked=0;
    static Orb launch(Vec pos,int value,int id,auto unit) {
        Orb orb;
        orb.last=orb.pos=pos;orb.value=value;orb.id=id;
        (void)unit(); // The constructor draws the yaw before the launch velocity.
        orb.velocity={float(unit()*.2f-.1f)*2.f,float(unit()*.2)*2.f,float(unit()*.2f-.1f)*2.f};
        return orb;
    }
    Box bounds(Vec p) const {return SmallEntity::bounds(p,size);}
    bool alive() const {return health>0 && age<6000 && pos[1]>=-64;}
    void correct(Vec p,const World &world) {pos=SmallEntity::Terrain{world}.correct(p,bounds(p));}
    void tick(const World &world,bool server,std::span<const Target> players,auto random,auto sound) {
        last=pos;
        if(!world.cached(SmallEntity::column(pos))) return;
        const SmallEntity::Terrain land{world};
        const auto body=bounds(pos);
        WaterCurrent::apply(world,body,velocity); // pp.W applies the current once and doesn't splash.
        if(server && fire>0) {
            if(fire%20==0) --health;
            --fire;
        }
        if(land.across(SmallEntity::expand(body,{-.1f,-.4f,-.1f}),Item::lava)) {
            if(server) {health-=4;fire=std::max(fire,300);}
        }
        if(delay>0) --delay;
        velocity[1]-=.03f;
        if(Item::lava(land.get(blockAt(pos)))) {
            velocity[1]=.2f;
            const float a=random(),b=random(),c=random(),d=random();
            velocity[0]=(a-b)*.2f;velocity[2]=(c-d)*.2f;
            sound("random.fizz",pos,.4f,2.f+random()*.4f);
        }
        land.pushOut(body,velocity,random); // pp calls pk.j but doesn't set noClip.
        const auto distance=[&](Vec point) {
            double range=0;
            for(int k=0;k<3;++k) range+=(point[k]-pos[k])*(point[k]-pos[k]);
            return range;
        };
        const Target *focus=nullptr;
        if(target) for(const auto &p:players) if(p.id==*target) {focus=&p;break;}
        if(!focus) target.reset();
        if(checked<frame-20+id%100) {
            if(!focus || distance(focus->feet)>64) {
                double nearest=64;
                focus=nullptr;
                for(const auto &p:players) {
                    const auto d=distance(p.feet);
                    if(d<nearest) {nearest=d;focus=&p;}
                }
                target=focus?std::optional{focus->id}:std::nullopt;
            }
            checked=frame;
        }
        if(focus) {
            const Vec pull{(focus->feet[0]-pos[0])/8,
                           (focus->feet[1]+focus->eyes-pos[1])/8,(focus->feet[2]-pos[2])/8};
            const double length=std::sqrt(pull[0]*pull[0]+pull[1]*pull[1]+pull[2]*pull[2]);
            if(length>0 && length<1.) {
                const double power=(1-length)*(1-length)*.1;
                for(int i=0;i<3;++i) velocity[i]+=pull[i]/length*power;
            }
        }
        const auto moved=land.move(body,velocity,grounded);
        pos=SmallEntity::feet(moved);
        if(server) {
            const auto inner=SmallEntity::expand(moved,{-.001,-.001,-.001});
            if(land.across(inner,[](Block b){return b==Item::Cactus;})) --health;
            if(land.across(inner,Item::lava)) {
                --health;
                if(++fire==0) fire=160;
            } else if(fire<=0) fire=-1;
        }
        const float drag=land.drag(pos,grounded);
        velocity[0]*=drag;velocity[1]*=.98f;velocity[2]*=drag;
        if(grounded) velocity[1]*=-.9f;
        ++frame;++age;
    }
};
}
