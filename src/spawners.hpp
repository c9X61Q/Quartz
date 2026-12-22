#pragma once
#include "animals.hpp"

// add.c/h + all: authority for Quartz's local cages. The render countdown
// (including the reset event) is separate, just as in client/server 1.8.9.
class Spawners {
    worldgen::detail::JavaRandom random{0};
public:
    void restore(std::uint64_t seed,qint64 saved) {
        random=worldgen::detail::JavaRandom(seed^0x7ffcdd1aa0976c1bULL);
        if(saved>=0) random.restoreRawState(std::uint64_t(saved));
    }
    qint64 randomState() const {return qint64(random.rawState());}

    void tick(World &world,Animals::Herd &animals,Vec player,const Box *playerBox,
              int distance,int time,int difficulty,std::uint64_t seed,
              const auto &observe,const auto &burst) {
        if(world.remote()) return;
        const auto [cx,cz]=Animals::chunkAt(player);
        const int radius=std::clamp(distance,2,4);
        EntityLight light(world);
        for(int x=cx-radius;x<=cx+radius;++x) for(int z=cz-radius;z<=cz+radius;++z)
            world.cachedCages({x,z},[&](Cell c,worldgen::AnimalKind kind,int delay) {
                observe(c,kind,delay,false);
                const Vec center{c[0]+.5,c[1]+.5,c[2]+.5};
                if(!playerBox || Animals::distanceSquared(player,center)>=16*16) return;
                if(delay>0) {world.cageDelay(c,delay-1);return;}
                bool reset=false;
                for(int i=0;i<4;++i) {
                    if(animals.cagePopulation(world,c,kind)>=6) {reset=true;break;}
                    const double x1=random.unit(),x2=random.unit();
                    const int y=c[1]+random.integer(3)-1;
                    const double z1=random.unit(),z2=random.unit();
                    const Vec feet{center[0]+(x1-x2)*4,double(y),center[2]+(z1-z2)*4};
                    const float yaw=random.unitFloat()*360.f;
                    if(animals.spawnFromCage(world,kind,feet,yaw,playerBox,time,difficulty,light,random,seed)) {
                        reset=true;
                        burst(c,feet,kind);
                    }
                }
                if(reset) {
                    world.cageDelay(c,200+random.integer(600));
                    observe(c,kind,delay,true);
                }
            });
    }
};
