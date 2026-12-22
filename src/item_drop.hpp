#pragma once
#include "item_stack.hpp"
#include "small_entity.hpp"
#include <map>
#include <set>

namespace ItemDrop {
using SmallEntity::expand;
using SmallEntity::column;
inline Box bounds(Vec p) {return SmallEntity::bounds(p,.25);}

// uz and the portions of pk used by a 0.25-block item entity.
struct MotionState {
    Vec last{},pos{},velocity{};
    int age=0,ticks=0,delay=0,health=5,fire=0;
    float phase=0;
    bool grounded=false,wet=false;
    static MotionState at(Vec p,Vec v,float phase) {return {p,p,v,0,0,0,5,0,phase};}

    template<class Sound,class Splash,class Combine,class Random>
    void tick(const World &world,bool authoritative,Sound sound,Splash splash,Combine combine,Random random) {
        last=pos;
        if(!world.cached(column(pos))) return;
        const SmallEntity::Terrain land{world};
        auto water=[&] {
            const bool now=WaterCurrent::apply(world,bounds(pos),velocity);
            if(now) {
                if(!wet && ticks>1) splash(pos,velocity);
                fire=0;
            }
            wet=now;
        };
        ++ticks;
        water();
        if(authoritative) {
            if(fire>0) {
                if(fire%20==0) --health;
                --fire;
            }
            if(land.across(expand(bounds(pos),{-.1f,-.4f,-.1f}),Item::lava)) {
                health-=4;fire=std::max(fire,300);
            }
        }
        if(delay>0 && delay!=32767) --delay;
        velocity[1]-=.04f;
        const auto start=bounds(pos);
        const bool inside=land.pushOut(start,velocity,random);
        const auto body=land.move(start,velocity,grounded,inside);
        pos=SmallEntity::feet(body);
        if(authoritative && !inside) {
            const auto inner=expand(body,{-.001,-.001,-.001});
            if(land.across(inner,[](Block block){return block==Item::Cactus;})) --health;
            if(land.across(inner,Item::lava)) {
                --health;
                if(!wet && ++fire==0) fire=160;
            } else if(fire<=0) fire=-1;
        }
        bool moved=false;
        for(int i=0;i<3;++i) moved|=int(last[i])!=int(pos[i]); // Java casts, not floor
        if(moved || ticks%25==0) {
            if(Item::lava(land.get(blockAt(pos)))) {
                velocity[1]=.2f;
                const float a=random(),b=random(),c=random(),d=random();
                velocity[0]=(a-b)*.2f;velocity[2]=(c-d)*.2f;
                sound("random.fizz",pos,.4f,2.f+random()*.4f);
            }
            if(authoritative && health>0 && pos[1]>=-64) combine();
        }
        const float drag=land.drag(pos,grounded);
        velocity[0]*=drag;velocity[1]*=.98f;velocity[2]*=drag;
        if(grounded) velocity[1]*=-.5;
        if(age!=-32768 && age<6000) ++age;
        water();
    }
    // fk/hp position corrections use pk.a(DDDFFIZ), including nudging
    // a quantized AABB above any block it ended up intersecting.
    void correct(Vec target,const World &world) {
        pos=SmallEntity::Terrain{world}.correct(target,bounds(target));
    }
};

struct Entity : MotionState {
    ItemStack stack;
    bool alive() const {return stack && health>0 && age<6000 && pos[1]>=-64;}
    bool merge(Entity &other) {
        if(!alive() || !other.alive() || delay==32767 || other.delay==32767 ||
           age==-32768 || other.age==-32768 || !stack.same(other.stack) ||
           stack.count+other.stack.count>Item::limit(stack.item) ||
           !expand(bounds(pos),{.5,0,.5}).overlap(bounds(other.pos))) return false;
        auto &survivor=stack.count>other.stack.count?*this:other;
        auto &discard=&survivor==this?other:*this;
        survivor.stack.count+=discard.stack.count;
        survivor.delay=std::max(survivor.delay,discard.delay);
        survivor.age=std::min(survivor.age,discard.age);
        discard.stack={};
        return true;
    }
};

template<class Sound,class Splash,class Random>
void tick(std::vector<Entity> &items,const World &world,Sound sound,Splash splash,Random random) {
    std::map<Chunk,std::set<std::size_t>> columns;
    for(std::size_t i=0;i<items.size();++i) columns[column(items[i].pos)].insert(i);
    for(std::size_t i=0;i<items.size();++i) {
        auto &entity=items[i];
        if(!entity.alive()) continue;
        const auto before=column(entity.pos);
        entity.tick(world,true,sound,splash,[&] {
            const auto lo=column(displacement(entity.pos,{-.75,0,-.75}));
            const auto hi=column(displacement(entity.pos,{.75,0,.75}));
            for(int x=lo.first;x<=hi.first && entity.stack;++x)
                for(int z=lo.second;z<=hi.second && entity.stack;++z) {
                    auto it=columns.find({x,z});
                    if(it==columns.end()) continue;
                    for(auto j:it->second) if(i!=j) {
                        entity.merge(items[j]);
                        if(!entity.stack) break;
                    }
                }
        },random);
        if(const auto current=column(entity.pos);before!=current) {
            columns[before].erase(i);
            columns[current].insert(i);
        }
    }
    std::erase_if(items,[](const Entity &e){return !e.alive();});
}

struct CollectionPath {
    Vec start,collectorFeet;
    std::optional<int> collector; // absent means the local player
    int ticks=0;
    static constexpr int lifetime=3;
    Vec sample(Vec feet,float partial) const {
        feet[1]+=.5f;
        float weight=(ticks+partial)/lifetime;weight*=weight;
        Vec p=start;
        for(int i=0;i<3;++i) p[i]+=(feet[i]-p[i])*weight;
        return p;
    }
};
struct Collection {
    ItemStack stack;
    Vec start,collectorFeet;
    std::optional<int> collector;
    int itemAge,ticks=0;
    float phase;
    static constexpr int lifetime=CollectionPath::lifetime;
    Vec sample(Vec feet,float partial) const {
        return CollectionPath{start,collectorFeet,collector,ticks}.sample(feet,partial);
    }
};
}
