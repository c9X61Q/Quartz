#pragma once
#include "immersion.hpp"

namespace Breathing {
constexpr int full=300,damagePeriod=20;

// pk.a(Material), ahv.b: the eye test uses a threshold one ninth higher
// than the nominal liquid height. It does not use the smoothed mesh corners.
inline std::optional<bool> eyesInWater(const World &world,Vec eyes) {
    const auto c=blockAt(eyes);
    if(!world.cached({c[0]>>4,c[2]>>4})) return std::nullopt;
    const auto b=world.get(c);
    if(!Item::water(b)) return false;
    return eyes[1]<Immersion::eyeSurface(c,b);
}

struct Air {
    int ticks=full;
    void restore(int value) {ticks=std::clamp(value,1-damagePeriod,full);}
    bool synchronize(int value) {
        const bool burst=ticks<0 && value==0;
        restore(value);
        return burst;
    }
    // pr.K and pr.j(int). Return true even if the resulting damage is
    // rejected by the hurt cooldown: the bubble burst still happens.
    bool tick(std::optional<bool> submerged,bool protectedInWater,int respiration,const auto &roll) {
        if(!submerged) return false;
        if(!*submerged) {ticks=full;return false;}
        if(protectedInWater || (respiration>0 && roll(respiration+1)>0)) return false;
        if(--ticks==-damagePeriod) {ticks=0;return true;}
        return false;
    }
    // avo: the last intact icon is replaced with the popped sprite two
    // ticks before it disappears. Health is currently fixed at one row.
    int bubbles() const {return std::max(0,(ticks+29)/30);}
    int intactBubbles() const {return std::max(0,(ticks+27)/30);}
};
}
