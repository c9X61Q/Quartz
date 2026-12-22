#pragma once
#include "furnace.hpp"
#include <algorithm>
#include <array>
#include <span>
#include <utility>
#include <vector>

namespace crafting {
inline constexpr int AnyPlanks=-1,AnySand=-2,AnySandstone=-3;
inline bool ingredient(int expected,int actual) {
    if(expected==AnyPlanks) return Item::planks(actual);
    if(expected==AnySand) return actual==Item::Sand || actual==Item::RedSand;
    if(expected==AnySandstone) return actual==Item::Sandstone || actual==Item::SmoothSandstone || actual==Item::ChiseledSandstone;
    return expected==actual;
}
struct Recipe {ItemStack result; int width,height; std::array<int,9> pattern;};
inline const auto& recipes() {
    static const auto values=[] {
        using namespace Item;
        std::vector<Recipe> list;
        auto add=[&](ItemStack out,int w,int h,std::array<int,9> p){list.push_back({out,w,h,p});};
        add({Planks,4},1,1,{Log});
        add({SprucePlanks,4},1,1,{SpruceLog});
        add({BirchPlanks,4},1,1,{BirchLog});
        add({Stick,4},1,2,{AnyPlanks,AnyPlanks});
        add({Arrow,4},1,3,{Flint,Stick,Feather}); // abz
        add({Item::Bow,1},3,3,{0,Stick,String, Stick,0,String, 0,Stick,String});
        add({Table,1},2,2,{AnyPlanks,AnyPlanks,AnyPlanks,AnyPlanks});
        add({Chest,1},3,3,{AnyPlanks,AnyPlanks,AnyPlanks,AnyPlanks,0,AnyPlanks,AnyPlanks,AnyPlanks,AnyPlanks});
        add({Furnace,1},3,3,{Cobble,Cobble,Cobble,Cobble,0,Cobble,Cobble,Cobble,Cobble});
        add({Dispenser,1},3,3,{Cobble,Cobble,Cobble,Cobble,Item::Bow,Cobble,Cobble,Redstone,Cobble});
        add({TripwireHook,2},1,3,{Iron,Stick,AnyPlanks});
        add({Lever,1},1,2,{Stick,Cobble});
        add({RedstoneTorch,1},1,2,{Redstone,Stick});
        add({Repeater,1},3,2,{RedstoneTorch,Redstone,RedstoneTorch,Stone,Stone,Stone});
        add({RedstoneBlock,1},3,3,{Redstone,Redstone,Redstone,Redstone,Redstone,Redstone,Redstone,Redstone,Redstone});
        add({Redstone,9},1,1,{RedstoneBlock});
        add({Shears,1},2,2,{0,Iron,Iron,0});
        add({Bucket,1},3,2,{Iron,0,Iron,0,Iron,0});
        add({Cauldron,1},3,3,{Iron,0,Iron,Iron,0,Iron,Iron,Iron,Iron});
        add({FlowerPot,1},3,2,{Brick,0,Brick,0,Brick,0});
        add({WhiteWool,1},2,2,{String,String,String,String}); // abt: four string
        add({Leather,1},2,2,{RabbitHide,RabbitHide,RabbitHide,RabbitHide});
        add({Clay,1},2,2,{ClayBall,ClayBall,ClayBall,ClayBall});
        add({Snow,1},2,2,{Snowball,Snowball,Snowball,Snowball});
        add({SnowLayerItem,6},3,1,{Snow,Snow,Snow});
        add({BlueClay,8},3,3,{HardenedClay,HardenedClay,HardenedClay,HardenedClay,Lapis,
                              HardenedClay,HardenedClay,HardenedClay,HardenedClay});
        add({Sandstone,1},2,2,{Sand,Sand,Sand,Sand});
        add({RedSandstone,1},2,2,{RedSand,RedSand,RedSand,RedSand});
        add({SmoothSandstone,4},2,2,{Sandstone,Sandstone,Sandstone,Sandstone});
        add({ChiseledSandstone,1},1,2,{SandstoneSlab,SandstoneSlab});
        add({SandstoneSlab,6},3,1,{AnySandstone,AnySandstone,AnySandstone});
        add({SandstoneStairs,4},3,3,{AnySandstone,0,0,AnySandstone,AnySandstone,0,AnySandstone,AnySandstone,AnySandstone});
        add({SpruceStairs,4},3,3,{SprucePlanks,0,0,SprucePlanks,SprucePlanks,0,SprucePlanks,SprucePlanks,SprucePlanks});
        add({OakFence,3},3,2,{Planks,Stick,Planks,Planks,Stick,Planks});
        add({CoarseDirt,4},2,2,{Dirt,Gravel,Gravel,Dirt});
        add({StonePressurePlate,1},2,1,{Stone,Stone});
        add({Bricks,1},2,2,{Brick,Brick,Brick,Brick});
        add({Bread,1},3,1,{Wheat,Wheat,Wheat});
        add({GoldenApple,1},3,3,{Gold,Gold,Gold,Gold,Apple,Gold,Gold,Gold,Gold});
        add({Tnt,1},3,3,{Gunpowder,AnySand,Gunpowder,AnySand,Gunpowder,AnySand,Gunpowder,AnySand,Gunpowder});
        add({Gold,9},1,1,{GoldBlock});
        add({GoldBlock,1},3,3,{Gold,Gold,Gold,Gold,Gold,Gold,Gold,Gold,Gold});
        add({Nugget,9},1,1,{Gold});
        add({Gold,1},3,3,{Nugget,Nugget,Nugget,Nugget,Nugget,Nugget,Nugget,Nugget,Nugget});
        for(auto [m,p,s,a,b]:std::array{
            std::array<int,5>{AnyPlanks,WoodPick,WoodShovel,WoodAxe,WoodSword},
            std::array<int,5>{Cobble,StonePick,StoneShovel,StoneAxe,StoneSword},
            std::array<int,5>{Iron,IronPick,IronShovel,IronAxe,IronSword},
            std::array<int,5>{Diamond,DiamondPick,DiamondShovel,DiamondAxe,DiamondSword},
            std::array<int,5>{Gold,GoldPick,GoldShovel,GoldAxe,GoldSword}}) {
            add({p,1},3,3,{m,m,m,0,Stick,0,0,Stick,0});
            add({s,1},1,3,{m,Stick,Stick});
            add({a,1},2,3,{m,m,m,Stick,0,Stick});
            add({b,1},1,3,{m,m,Stick});
        }
        for(auto [m,first]:std::array{
            std::pair{Leather,298},std::pair{Iron,306},std::pair{Diamond,310},std::pair{Gold,314}}) {
            int h=dungeonItem(first),c=dungeonItem(first+1),l=dungeonItem(first+2),b=dungeonItem(first+3);
            if(!h || !c || !l || !b) continue;
            add({h,1},3,2,{m,m,m,m,0,m});
            add({c,1},3,3,{m,0,m,m,m,m,m,m,m});
            add({l,1},3,3,{m,m,m,m,0,m,m,0,m});
            add({b,1},3,2,{m,0,m,m,0,m});
        }
        // width=0 denotes an unordered list with exactly height occupied cells.
        add({MossyCobble,1},0,2,{Cobble,Vine});
        add({FlintAndSteel,1},0,2,{Iron,Flint});
        add({Andesite,2},0,2,{Diorite,Cobble});
        return list;
    }();
    return values;
}
// abv: test each placement and horizontal reflection, including cells
// outside the pattern. abw: account for each unordered ingredient once.
inline ItemStack match(std::span<const ItemStack> grid,int size) {
    if((size!=2 && size!=3) || grid.size()!=std::size_t(size*size)) return {};
    ItemStack pair[2];
    int used=0;
    for(auto cell:grid) if(cell) {
        if(used<2) pair[used]=cell;
        ++used;
    }
    // abu: unenchanted durability repair, including the five percent bonus.
    if(used==2 && pair[0].item==pair[1].item && pair[0].count==1 && pair[1].count==1) {
        int max=Item::get(pair[0].item).durability;
        if(max) return {pair[0].item,1,std::max(0,pair[0].damage+pair[1].damage-max-max*5/100)};
    }
    for(const auto &r:recipes()) {
        if(!r.width) {
            if(used!=r.height) continue;
            unsigned matched=0;
            for(auto cell:grid) if(cell) for(int i=0;i<r.height;++i) {
                if((matched&(1u<<i)) || !ingredient(r.pattern[i],cell.item)) continue;
                matched|=1u<<i;
                break;
            }
            if(matched==(1u<<r.height)-1) return r.result;
            continue;
        }
        for(int z=0;z<=size-r.height;++z) for(int x=0;x<=size-r.width;++x)
            for(bool mirror:{false,true}) {
                bool valid=true;
                for(int j=0;j<size && valid;++j) for(int i=0;i<size;++i) {
                    int u=i-x,v=j-z;
                    int expected=u>=0 && u<r.width && v>=0 && v<r.height?
                        r.pattern[v*r.width+(mirror?r.width-u-1:u)]:0;
                    auto cell=grid[j*size+i];
                    if(!ingredient(expected,cell?cell.item:0) || (expected==Item::Bow && cell.damage))
                        {valid=false;break;}
                }
                if(valid) return r.result;
            }
    }
    return {};
}
}

class Inventory {
    int width=2;
    std::span<ItemStack> chest;
    FurnaceState *furnace=nullptr;
    ItemStack smelted{};
    struct FurnaceEdit {
        FurnaceState *s;
        ItemStack before,output;
        ItemStack &taken;
        FurnaceEdit(FurnaceState *s,ItemStack &taken)
            :s(s),before(s?s->contents[0]:ItemStack{}),output(s?s->contents[2]:ItemStack{}),taken(taken) {taken={};}
        ~FurnaceEdit() {
            if(!s) return;
            if(!s->contents[0].same(before)) s->cook=0;
            if(output.count>s->contents[2].count) {
                taken=output;
                taken.count-=s->contents[2].count;
            }
        }
    };
    using Slots=std::vector<int>;
    static int room(ItemStack dest,ItemStack source) {
        return !dest || dest.same(source)?std::max(0,Item::limit(source.item)-dest.count):0;
    }
    static void move(ItemStack &source,ItemStack &dest,int amount) {
        int count=std::min({amount,source.count,room(dest,source)});
        if(count<=0) return;
        if(!dest) {dest=source;dest.count=0;}
        dest.count+=count;source.take(count);
    }
    const ItemStack *at(int index) const {
        if(furnace && index>=FurnaceInput && index<=FurnaceOutput) return &furnace->contents[index-FurnaceInput];
        if(index>=ChestSlots && std::size_t(index-ChestSlots)<chest.size()) return &chest[index-ChestSlots];
        if(index>=0 && index<36) return &items[index];
        if(index>=Grid && index<Grid+width*width) return &grid[index-Grid];
        if(width==2 && index>=Armor && index<Armor+4) return &armor[index-Armor];
        return nullptr;
    }
    ItemStack *at(int index) {return const_cast<ItemStack*>(std::as_const(*this).at(index));}
    bool accepts(int index,ItemStack s) const {
        if(furnace && index==FurnaceOutput) return !s;
        if(furnace && index==FurnaceFuel) return !s || s.item==Item::Bucket || smelting::fuel(s.item);
        return !s || index<Armor || index>=Armor+4 || Item::get(s.item).armor==index-Armor;
    }
    int roomAt(int index,ItemStack dest,ItemStack source) const {
        int n=room(dest,source);
        return furnace && index==FurnaceFuel && source.item==Item::Bucket?std::min(n,dest?0:1):n;
    }
    static Slots range(int start,int end,bool reverse=false) {
        Slots indices;
        for(int i=start;i<end;++i) indices.push_back(i);
        if(reverse) std::reverse(indices.begin(),indices.end());
        return indices;
    }
    void merge(ItemStack &s,const Slots &where) {
        for(bool empty:{false,true}) for(int i:where) {
            auto &d=*at(i);
            if(s && bool(d)!=empty && accepts(i,s)) move(s,d,roomAt(i,d,s));
        }
    }
    void consume() {for(int i=0;i<width*width;++i) if(grid[i]) grid[i].take();}
public:
    static constexpr int Grid=36, Armor=45, Result=49, ChestSlots=50, Outside=-999;
    static constexpr int FurnaceInput=80, FurnaceFuel=81, FurnaceOutput=82;
    using ChestContents=std::array<ItemStack,27>;
    std::array<ItemStack,36> items{}; // hotbar, then main inventory
    std::array<ItemStack,9> grid{};
    std::array<ItemStack,4> armor{};
    ItemStack cursor;
    ItemStack takeSmelted() {return std::exchange(smelted,{});}

    void open(bool table) {chest={};furnace=nullptr;width=table?3:2;}
    void openChest(std::span<ItemStack> contents) {width=0;furnace=nullptr;chest=contents;}
    void openFurnace(FurnaceState &state) {width=0;chest={};furnace=&state;}
    int size() const {return width;}
    ItemStack result() const {return crafting::match(std::span(grid).first(width*width),width);}
    ItemStack display(int index) const {
        if(index==Result) return result();
        if(auto *slot=at(index)) return *slot;
        return {};
    }
    bool pickup(ItemStack &stack,bool creative=false) {
        // wm: scan hotbar then backpack for a compatible partial stack
        // before looking for the first empty slot.
        if(!stack) return false;
        for(bool empty:{false,true}) for(auto &dest:items)
            if(stack && bool(dest)!=empty) move(stack,dest,room(dest,stack));
        // A partial transfer in survival mutates the stack, but wm reports
        // false after the final failed insertion. uz then keeps the item
        // entity and does not emit a collect event for that partial transfer.
        if(creative) stack={};
        return !stack;
    }
    // yj: using armor equips it only into an empty matching slot.
    bool equipHeld(int selected) {
        if(selected<0 || selected>=9 || !items[selected]) return false;
        auto &held=items[selected];
        int equip=Item::get(held.item).armor;
        if(equip<0 || armor[equip]) return false;
        move(held,armor[equip],1);
        return true;
    }
    ItemStack shiftCraft() {
        // xq/xy merge as much of the result as fits. Any transfer invokes yf,
        // which consumes the inputs and replaces the result, even if some
        // items from this batch could not fit. xi returns the first stack
        // from before the transfer to the server's transaction check.
        const auto first=result();
        if(!first) return {};
        auto where=range(0,9,true);
        auto main=range(9,36,true);
        where.insert(where.end(),main.begin(),main.end());
        bool changed=false;
        for(auto out=first;out && Item::get(out.item).vanilla==Item::get(first.item).vanilla;out=result()) {
            const int count=out.count;
            merge(out,where);
            if(out.count==count) break;
            changed=true;
            consume();
        }
        return changed?first:ItemStack{};
    }
    void click(int index,bool right,bool shift=false) {
        FurnaceEdit furnaceEdit(furnace,smelted);
        if(index==Result) {
            if(shift) shiftCraft();
            else {
                auto out=result();
                if(out && room(cursor,out)>=out.count) {
                    move(out,cursor,out.count);
                    consume();
                }
            }
            return;
        }
        auto *slot=at(index);
        if(!slot) return;
        if(shift) {
            if(!*slot) return;
            int equip=Item::get(slot->item).armor;
            if(furnace) {
                if(index>=FurnaceInput && index<=FurnaceOutput) {
                    auto where=index==FurnaceOutput?range(0,9,true):range(9,36);
                    auto remainder=index==FurnaceOutput?range(9,36,true):range(0,9);
                    where.insert(where.end(),remainder.begin(),remainder.end());
                    merge(*slot,where);
                } else if(smelting::result(slot->item)) merge(*slot,{FurnaceInput});
                else if(smelting::fuel(slot->item)) merge(*slot,{FurnaceFuel});
                else merge(*slot,index<9?range(9,36):range(0,9));
            } else if(!chest.empty()) {
                // abr: chest -> reverse player order, player -> chest order.
                if(index<36) merge(*slot,range(ChestSlots,ChestSlots+int(chest.size())));
                else {
                    auto where=range(0,9,true);
                    auto main=range(9,36,true);
                    where.insert(where.end(),main.begin(),main.end());
                    merge(*slot,where);
                }
            } else if(width==2 && index<36 && equip>=0 && !armor[equip]) move(*slot,armor[equip],1);
            else if(index>=Grid) {
                auto where=range(9,36);
                auto hotbar=range(0,9);
                where.insert(where.end(),hotbar.begin(),hotbar.end());
                merge(*slot,where);
            } else merge(*slot,index<9?range(9,36):range(0,9));
        } else if(!cursor) {
            move(*slot,cursor,right?(slot->count+1)/2:slot->count);
        } else if(furnace && index==FurnaceOutput) {
            if(*slot && cursor.same(*slot) && room(cursor,*slot)>=slot->count) move(*slot,cursor,slot->count);
        } else if(accepts(index,cursor)) {
            if(!*slot || slot->same(cursor)) move(cursor,*slot,std::min(right?1:cursor.count,roomAt(index,*slot,cursor)));
            else if(!furnace || index!=FurnaceFuel || cursor.item!=Item::Bucket || cursor.count==1) std::swap(*slot,cursor);
        }
    }
    void number(int index,int key) {
        FurnaceEdit furnaceEdit(furnace,smelted);
        if(key<0 || key>=9 || index==key) return;
        auto &hot=items[key];
        if(index==Result) {
            auto out=result();
            if(!out) return;
            if(hot && std::none_of(items.begin(),items.end(),[](auto s){return !s;})) return;
            auto displaced=std::exchange(hot,out);
            pickup(displaced);
            consume();
        } else if(furnace && index>=FurnaceInput && index<=FurnaceOutput) {
            auto &target=*at(index);
            if(hot && target) {
                if(std::none_of(items.begin(),items.end(),[](const auto &s){return !s;})) return;
                auto displaced=hot;
                hot=std::exchange(target,{});
                pickup(displaced);
            } else if(!hot || (accepts(index,hot) && roomAt(index,target,hot)>=hot.count)) std::swap(target,hot);
        } else if(auto *slot=at(index);slot && accepts(index,hot)) std::swap(*slot,hot);
    }
    ItemStack toss(int index,bool whole) {
        FurnaceEdit furnaceEdit(furnace,smelted);
        if(index==Outside) return cursor.split(whole?cursor.count:1);
        if(cursor) return {};
        if(index==Result) {
            auto out=result();
            if(out) consume();
            return out;
        }
        if(auto *slot=at(index)) return slot->split(whole?slot->count:1);
        return {};
    }
    void collect(int index,bool reverse=false) {
        FurnaceEdit furnaceEdit(furnace,smelted);
        if(!cursor || display(index)) return;
        Slots where=furnace?range(FurnaceInput,FurnaceOutput+1):
                    chest.empty()?range(Grid,Grid+width*width):range(ChestSlots,ChestSlots+int(chest.size()));
        if(width==2) for(int i=Armor;i<Armor+4;++i) where.push_back(i);
        for(int i=9;i<36;++i) where.push_back(i);
        for(int i=0;i<9;++i) where.push_back(i);
        if(reverse) std::reverse(where.begin(),where.end());
        for(bool full:{false,true}) for(int i:where) {
            auto &s=*at(i);
            if(s.same(cursor) && (full || s.count<Item::limit(s.item))) move(s,cursor,s.count);
        }
    }
    bool canSpread(int index) const {
        auto s=display(index);
        return cursor && at(index)
            && accepts(index,cursor) && roomAt(index,s,cursor)>0;
    }
    ItemStack spreadPreview(int index,int count,bool right) const {
        auto dest=display(index),source=cursor;
        if(count>0 && canSpread(index)) move(source,dest,std::min(right?1:source.count/count,roomAt(index,dest,source)));
        return dest;
    }
    void spread(std::vector<int> indices,bool right) {
        FurnaceEdit furnaceEdit(furnace,smelted);
        std::erase_if(indices,[&](int i){return !canSpread(i);});
        std::sort(indices.begin(),indices.end());
        indices.erase(std::unique(indices.begin(),indices.end()),indices.end());
        if(indices.empty() || indices.size()>std::size_t(cursor.count)) return;
        int n=right?1:cursor.count/int(indices.size());
        for(int i:indices) move(cursor,*at(i),std::min(n,roomAt(i,*at(i),cursor)));
    }
    std::array<ItemStack,10> close() {
        std::array<ItemStack,10> dropped{};
        dropped[0]=std::exchange(cursor,{});
        for(int i=0;i<9;++i) dropped[i+1]=std::exchange(grid[i],{});
        chest={};
        furnace=nullptr;
        return dropped;
    }
};
