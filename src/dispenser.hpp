#pragma once
#include "arrow.hpp"
#include "thrown_item.hpp"

namespace Dispenser {
using Contents=std::array<ItemStack,9>;
inline int facing(Cell p,Vec eyes,int horizontal) {
    // als: horizontal range is measured against the block corner.
    if(std::abs(float(eyes[0])-p[0])<2.f && std::abs(float(eyes[2])-p[2])<2.f) {
        if(eyes[1]-p[1]>2.) return 1;
        if(eyes[1]<p[1]) return 0;
    }
    constexpr int opposite[]{2,5,3,4}; // player yaw: south, west, north, east
    return opposite[horizontal&3];
}
inline int choose(const Contents &contents,worldgen::detail::JavaRandom &random) {
    int found=-1,seen=0;
    for(int i=0;i<int(contents.size());++i)
        if(contents[i] && random.integer(++seen)==0) found=i;
    return found;
}
inline Vec mouth(Cell cell,Cell direction) {
    return {cell[0]+.5+.7*direction[0],cell[1]+.5+.7*direction[1],cell[2]+.5+.7*direction[2]};
}
inline std::pair<Vec,Vec> ordinary(Cell cell,Cell direction,worldgen::detail::JavaRandom &random) {
    auto pos=mouth(cell,direction);
    pos[1]-=direction[1]?.125:.15625;
    const auto speed=random.unit()*.1+.2;
    Vec velocity{direction[0]*speed,.2f,direction[2]*speed};
    for(auto &v:velocity) v+=random.gaussian()*.0075f*6;
    return {pos,velocity};
}
inline Vec heading(Cell direction,int item,worldgen::detail::JavaRandom &random) {
    Vec velocity{double(direction[0]),direction[1]+.1f,double(direction[2])};
    const auto norm=Arrow::length(velocity);
    const bool bottle=item==Item::ExperienceBottle;
    const float speed=bottle?1.1f*1.25f:1.1f,scatter=bottle?6.f*.5f:6.f;
    for(auto &v:velocity) {
        const auto gaussian=random.gaussian();
        const int sign=item==Item::Arrow && random.boolean()?-1:1;
        v=(v/norm+gaussian*sign*.0075f*scatter)*speed;
    }
    return velocity;
}
inline Arrow::Flight arrow(Cell cell,Cell direction,std::uint64_t seed) {
    Arrow::Flight shot(mouth(cell,direction),{},seed);
    shot.velocity=heading(direction,Item::Arrow,shot.random);
    shot.aim();
    shot.pickup=1;
    return shot;
}
inline ThrownItem::Flight thrown(Cell cell,Cell direction,int item,std::uint64_t seed) {
    ThrownItem::Flight shot(mouth(cell,direction),{},item,seed);
    shot.velocity=heading(direction,item,shot.random);
    shot.yaw=ThrownItem::Flight::degrees(std::atan2(shot.velocity[0],shot.velocity[2]));
    shot.hasThrower=false;
    return shot;
}
inline int smoke(Cell dir) {return (dir[0]+1)+(dir[2]+1)*3;}
}
