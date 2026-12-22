#pragma once
#include <array>
#include <cstdint>

struct Enchantment {std::uint8_t id=0,level=0; bool operator==(const Enchantment&) const=default;};
// One entry per enchantment in 1.8.9, preserving StoredEnchantments list order.
using Enchantments=std::array<Enchantment,25>;
constexpr const char *enchantmentKey(int id) {
    constexpr const char *protection[]={"enchantment.protect.all","enchantment.protect.fire","enchantment.protect.fall",
        "enchantment.protect.explosion","enchantment.protect.projectile","enchantment.oxygen","enchantment.waterWorker",
        "enchantment.thorns","enchantment.waterWalker"};
    constexpr const char *damage[]={"enchantment.damage.all","enchantment.damage.undead","enchantment.damage.arthropods",
        "enchantment.knockback","enchantment.fire","enchantment.lootBonus"};
    constexpr const char *tool[]={"enchantment.digging","enchantment.untouching","enchantment.durability","enchantment.lootBonusDigger"};
    constexpr const char *bow[]={"enchantment.arrowDamage","enchantment.arrowKnockback","enchantment.arrowFire","enchantment.arrowInfinite"};
    if(id>=0 && id<=8) return protection[id];
    if(id>=16 && id<=21) return damage[id-16];
    if(id>=32 && id<=35) return tool[id-32];
    if(id>=48 && id<=51) return bow[id-48];
    if(id==61) return "enchantment.lootBonusFishing";
    if(id==62) return "enchantment.fishingSpeed";
    return nullptr;
}
