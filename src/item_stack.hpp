#pragma once
#include "items.hpp"
#include "enchantments.hpp"
#include <algorithm>
#include <string>

struct ItemStack {
    int item=0,count=0,damage=0;
    Enchantments enchantments{};
    // Protocol slots echo the server tag on right-clicks and transactions.
    // Keep unmodeled fields (e.g. custom names and repair cost) intact.
    std::string wireTag{};
    explicit operator bool() const {return count>0 && item>0;}
    bool same(const ItemStack &other) const {
        return item==other.item && damage==other.damage && enchantments==other.enchantments && wireTag==other.wireTag;
    }
    bool operator==(const ItemStack&) const=default;
    void take(int amount=1) {if((count-=amount)<=0) *this={};}
    ItemStack split(int amount) {
        auto result=*this;
        result.count=std::min(count,amount);
        take(result.count);
        return result;
    }
};
