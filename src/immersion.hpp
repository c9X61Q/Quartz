#pragma once
#include "view.hpp"

namespace Immersion {
enum Medium {Air,Water,Lava};
inline Medium material(Block block) {
    return Item::water(block)?Water:Item::lava(block)?Lava:Air;
}
// ahv.b / pk.a(Material): the eye threshold is one ninth higher
// than the nominal liquid surface used for fluid rendering.
inline float eyeSurface(Cell cell,Block block) {
    const int level=Item::liquidLevel(block);
    return cell[1]+1-((1+(level>=8?0:level))/9.f-.11111111f);
}
// auz samples the active camera, at the center of the near clip plane.
inline Medium cameraMedium(const World &world,Vec camera,float yaw,float pitch,bool firstPerson) {
    // bfk.f applies a -.1 view translation in first person.
    const auto sample=displacement(camera,lookDirection(yaw,pitch),firstPerson?-.05:.05);
    auto c=blockAt(sample);
    if(!world.cached({c[0]>>4,c[2]>>4})) return Air;
    const auto b=world.get(c);
    const auto medium=material(b);
    if(medium==Air || sample[1]<eyeSurface(c,b)) return medium;
    ++c[1];
    return material(world.get(c));
}
struct Fog {
    std::array<float,3> color{};
    float density=0;
};
// bfk.i/a: EXP fog, before light adaptation and other visual effects.
inline Fog fog(Medium medium,int respiration,bool waterBreathing,float brightness) {
    if(medium==Lava) return {{.6f*brightness,.1f*brightness,0},2.f};
    if(medium==Water) {
        const float level=std::clamp(respiration,0,3);
        const float bonus=waterBreathing?level*.2f*.3f+.6f:level*.2f;
        return {{(.02f+bonus)*brightness,(.02f+bonus)*brightness,(.2f+bonus)*brightness},
                waterBreathing?.01f:.1f-level*.03f};
    }
    return {};
}
}
