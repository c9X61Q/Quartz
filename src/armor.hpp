#pragma once
#include "inventory.hpp"

namespace Armor {
enum Slot {Helmet,Chestplate,Leggings,Boots};
enum Material {Leather,Chainmail,Iron,Diamond,Gold};
enum class Damage {Normal,Lava,Fall,OnFire,Projectile,Magic,Drowning,Explosion};
using Equipment=std::array<ItemStack,4>;

inline constexpr const char *textureNames[]={"leather","chainmail","iron","diamond","gold"};
inline constexpr int points[][4]={{1,3,2,1},{2,5,4,1},{2,6,5,2},{3,8,6,3},{2,5,3,1}};

// yj and zw: vanilla IDs 298 through 317 consist of five sets in slot order.
constexpr int material(int item,int slot) {
    const auto &def=Item::get(item);
    int offset=def.vanilla-298;
    return offset>=0 && offset<20 && offset%4==slot && def.armor==slot?offset/4:-1;
}

inline int rating(const Equipment &equipment) {
    int total=0;
    for(int slot=0;slot<4;++slot) {
        int kind=equipment[slot]?material(equipment[slot].item,slot):-1;
        if(kind>=0) total+=points[kind][slot];
    }
    return total;
}

inline int enchantmentLevel(const ItemStack &stack,int id) {
    for(auto entry:stack.enchantments) if(entry.id==id && entry.level) return entry.level;
    return 0;
}

struct Hit {float damage; int broken=0;};

// pr / wm / zx: use the pre-hit rating and wear every piece by floor(raw / 4),
// with a minimum of one. A piece still protects on the hit that breaks it.
template<class Random>
Hit absorb(Equipment &equipment,float raw,Damage source,Random &random) {
    Hit hit{raw};
    if(raw<=0) return hit;
    if(source!=Damage::Fall && source!=Damage::OnFire && source!=Damage::Magic && source!=Damage::Drowning) {
        hit.damage=raw*(25-rating(equipment))/25.f;
        const int wear=std::max(1,int(raw/4));
        for(int slot=Boots;slot>=Helmet;--slot) {
            auto &stack=equipment[slot];
            if(!stack || material(stack.item,slot)<0) continue;
            const int unbreaking=enchantmentLevel(stack,34);
            for(int point=0;point<wear;++point) {
                // acg: only 40% of armor wear rolls are eligible for Unbreaking.
                if(!unbreaking || random.generateDouble()<.6 || !random.bounded(unbreaking+1))
                    ++stack.damage;
            }
            if(stack.damage>Item::get(stack.item).durability) {
                stack={};
                ++hit.broken;
            }
        }
    }

    // acr / ack: roll enchantment protection on the equipment that survived
    // the hit. Falling bypasses base armor but still allows Feather Falling.
    int protection=0;
    for(int slot=0;slot<4;++slot) {
        const auto &stack=equipment[slot];
        if(!stack || material(stack.item,slot)<0) continue;
        for(auto e:stack.enchantments) {
            if(!e.level) continue;
            int weight=e.id==0?3:e.id==1 && (source==Damage::Lava || source==Damage::OnFire)?5:
                       e.id==2 && source==Damage::Fall?10:e.id==3 && source==Damage::Explosion?6:
                       e.id==4 && source==Damage::Projectile?6:0;
            protection+=(6+e.level*e.level)*weight/12;
        }
    }
    if(protection>0) {
        protection=std::min(25,protection);
        int rolled=(protection+1)/2+random.bounded(protection/2+1);
        hit.damage=hit.damage*(25-std::min(20,rolled))/25.f;
    }
    return hit;
}
}
