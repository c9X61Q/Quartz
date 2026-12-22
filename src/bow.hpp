#pragma once
#include "item_stack.hpp"

namespace Bow {
constexpr int maxUse=72000;
// yt and bfn use the same draw curve; only release rejects a short draw.
inline float charge(float elapsed) {
    const float t=elapsed/20.f;
    return std::min(1.f,(t*t+t*2.f)/3.f);
}
inline bool releases(float draw) {return draw>=.1;}
inline int tile(int ticks) {return ticks>=18?Item::BowPull2:ticks>13?Item::BowPull1:Item::BowPull0;}
inline float pitch(float random,float draw) {return 1.f/(random*.4f+1.2f)+draw*.5f;}
inline int level(const ItemStack &s,int id) {
    for(auto enchantment:s.enchantments) if(enchantment.id==id && enchantment.level) return enchantment.level;
    return 0;
}
inline auto ammo(auto &inventory) {
    return std::ranges::find_if(inventory,[](const ItemStack &stack){return stack && stack.item==Item::Arrow;});
}
inline bool canDraw(bool creative,const auto &inventory) {
    return creative || ammo(inventory)!=inventory.end();
}
inline bool unlimited(bool creative,const ItemStack &bow) {return creative || level(bow,51)>0;}
}
