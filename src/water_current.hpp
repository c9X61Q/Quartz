#pragma once
#include "view.hpp"
#include "vanilla_light.hpp"

namespace WaterCurrent {
inline Vec normal(Vec v) {
    const double n=std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
    return n<1.e-4?Vec{}:Vec{v[0]/n,v[1]/n,v[2]/n};
}
// pk.W, adm.a(AABB, material, entity), ahv's flow vector. Callers pass
// bounds already contracted as their entity's water contact test requires.
inline bool apply(const World &world,Box box,Vec &velocity) {
    const auto lo=blockAt(box.lo),hi=blockAt(displacement(box.hi,{1,1,1}));
    // ahv reads the adjacent column for the gradient; never start terrain
    // generation on the simulation thread just to sample a current.
    for(int x=(lo[0]-1)>>4;x<=hi[0]>>4;++x) for(int z=(lo[2]-1)>>4;z<=hi[2]>>4;++z)
        if(!world.cached({x,z})) return false;
    Vec current{};
    bool wet=false;
    for(int x=lo[0];x<hi[0];++x) for(int y=lo[1];y<hi[1];++y) for(int z=lo[2];z<hi[2];++z) {
        const Cell c{x,y,z};
        const auto b=world.get(c);
        if(!Item::water(b)) continue;
        wet=true; // adm compares floor(box.maxY + 1) to the liquid height.
        const auto horizontal=horizontalFlow(world,c,b);
        Vec flow{double(horizontal[0]),0,double(horizontal[1])};
        if(Item::liquidLevel(b)>=8) {
            bool wall=false;
            for(int dir=0;dir<4;++dir) {
                auto side=horizontalNeighbor(c,dir);
                for(int dy=0;dy<2;++dy,++side[1]) {
                    const auto neighbor=world.get(side);
                    wall|=VanillaLight::normalCube(neighbor) && neighbor!=Item::Ice;
                }
            }
            if(wall) {flow=normal(flow);flow[1]-=6.;}
        }
        const auto unit=normal(flow);
        for(int i=0;i<3;++i) current[i]+=unit[i];
    }
    current=normal(current);
    for(int i=0;i<3;++i) velocity[i]+=current[i]*.014;
    return wet;
}
}
