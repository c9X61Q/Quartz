#include "worldgen.hpp"

namespace worldgen {
namespace {
using detail::JavaRandom;
struct EnchantRule {
    int id,weight,levels,min,step,max;
    // Negative max encodes the superclass bound 1 + 10 * level + 50.
    int allowed(int power) const {
        int result=0;
        for(int level=1;level<=levels;++level) {
            int low=min+(level-1)*step;
            int high=max<0?51+10*level:low+max;
            if(power>=low && power<=high) result=level;
        }
        return result;
    }
};
// aci's registry order and the bounds of each enchantment subclass.
constexpr EnchantRule rules[]={
    {0,10,4,1,11,20}, {1,5,4,10,8,12}, {2,5,4,5,6,10}, {3,2,4,5,8,12}, {4,5,4,3,6,15},
    {5,2,3,10,10,30}, {6,2,1,1,0,40}, {7,1,3,10,20,-1}, {8,2,3,10,10,15},
    {16,10,5,1,11,20}, {17,5,5,5,8,20}, {18,5,5,5,8,20}, {19,5,2,5,20,-1},
    {20,2,2,10,20,-1}, {21,2,3,15,9,-1}, {32,10,5,1,10,-1}, {33,1,1,15,0,-1},
    {34,5,3,5,8,-1}, {35,2,3,15,9,-1}, {48,10,5,1,10,15}, {49,2,2,12,20,25},
    {50,2,1,20,0,30}, {51,1,1,20,0,30}, {61,2,3,15,9,-1}, {62,2,3,15,9,-1}
};
constexpr bool compatible(int selected,int other) {
    if(selected==other) return false;
    if(selected<=4 && other<=4) return selected==2 || other==2;
    if(selected>=16 && selected<=18 && other>=16 && other<=18) return false;
    // Fortune's base class (acp) supplies this restriction to looting and luck too.
    if((selected==21 || selected==35 || selected==61) && other==33) return false;
    return selected!=33 || other!=35;
}
}
Enchantments randomLootBook(JavaRandom &rng) {
    // ack: the book has enchantability one. nextInt(1) still advances JavaRandom.
    const int extra=1+rng.integer(1);
    const int level=30+extra+rng.integer(1);
    const float first=rng.unitFloat(),second=rng.unitFloat();
    const int power=int(level*(1.f+(first+second-1.f)*.15f)+.5f);
    struct Candidate {int weight; Enchantment enchant;};
    std::array<Candidate,std::size(rules)> candidates{};
    int count=0;
    for(auto rule:rules) if(int rank=rule.allowed(power))
        candidates[count++]={rule.weight,{std::uint8_t(rule.id),std::uint8_t(rank)}};
    // ack uses a Java 8 HashMap keyed by Integer ID. With at most 25
    // entries it grows from 16 to 32 or 64 buckets; the resize threshold
    // is 0.75. Bucket collisions preserve ascending insertion order.
    const int mask=count>24?63:count>12?31:15;
    std::stable_sort(candidates.begin(),candidates.begin()+count,[=](auto a,auto b) {
        return (a.enchant.id&mask)<(b.enchant.id&mask);
    });
    Enchantments result{};
    int used=0;
    auto select=[&] {
        int weight=0;
        for(int i=0;i<count;++i) weight+=candidates[i].weight;
        if(!weight) return;
        int draw=rng.integer(weight);
        for(int i=0;i<count;++i) if((draw-=candidates[i].weight)<0) {
            result[used++]=candidates[i].enchant;
            return;
        }
    };
    if(count) {
        select();
        for(int remaining=power;rng.integer(50)<=remaining;remaining>>=1) {
            count=int(std::remove_if(candidates.begin(),candidates.begin()+count,[&](auto entry) {
                for(int i=0;i<used;++i) if(!compatible(result[i].id,entry.enchant.id)) return true;
                return false;
            })-candidates.begin());
            select();
        }
    }
    return result;
}
namespace {
DungeonChest loot(JavaRandom &rng) {
    struct Entry {int item,max,weight;};
    static constexpr Entry table[]={{329,1,10},{265,4,10},{297,1,10},{296,4,10},
        {289,4,10},{287,4,10},{325,1,10},{322,1,1},{331,4,10},{2256,1,4},
        {2257,1,4},{421,1,10},{418,1,2},{417,1,5},{419,1,1},{403,1,1}};
    constexpr int weight=[] {
        int sum=0;
        for(auto entry:table) sum+=entry.weight;
        return sum;
    }();
    const auto enchantments=randomLootBook(rng);
    DungeonChest result{};
    for(int i=0;i<8;++i) {
        int draw=rng.integer(weight);
        for(auto entry:table) if((draw-=entry.weight)<0) {
            int count=1+rng.integer(entry.max),slot=rng.integer(27);
            result[slot]={std::uint16_t(entry.item),std::uint8_t(count),entry.item==403?enchantments:Enchantments{}};
            break;
        }
    }
    return result;
}
constexpr int block(State s) {return s&4095;}
constexpr bool solid(State s) {
    const int id=block(s);
    return id && (id<8 || id>11) && id!=111 && id!=78 && id!=31 && id!=37 && id!=38 && id!=175;
}
constexpr bool opaque(State s) {
    const int id=block(s);
    return solid(s) && id!=54 && id!=52 && id!=79 && id!=18;
}
constexpr int directions[6][2]={{0,0},{0,0},{0,-1},{0,1},{-1,0},{1,0}};
// cq.c.HORIZONTAL order (north, east, south, west).
constexpr int horizontal[]={2,5,3,4};
}

void dungeon(PopulationArea &area,PopulationPatch &patch,JavaRandom &rng,int x,int y,int z) {
    const int rx=rng.integer(2)+2,rz=rng.integer(2)+2;
    int openings=0;
    auto get=[&](int dx,int dy,int dz) {return area.get(x+dx,y+dy,z+dz);};
    auto rim=[&](int dx,int dz) {return std::abs(dx)==rx+1 || std::abs(dz)==rz+1;};
    for(int dx=-rx-1;dx<=rx+1;++dx) for(int dy=-1;dy<=4;++dy) for(int dz=-rz-1;dz<=rz+1;++dz) {
        State current=get(dx,dy,dz);
        if((dy==-1 || dy==4) && !solid(current)) return;
        if(dy==0 && rim(dx,dz) && !current && !get(dx,1,dz)) ++openings;
    }
    if(openings<1 || openings>5) return;
    auto write=[&](int dx,int dy,int dz,State value) {
        int px=x+dx,py=y+dy,pz=z+dz;
        auto &data=patch.dungeonData[(px>>4)*2+(pz>>4)];
        auto index=std::uint16_t(Primer::index(px&15,py,pz&15));
        auto old=area.get(px,py,pz);
        if(old!=value) {
            if(block(old)!=block(value)) data.erase(index);
            area.set(px,py,pz,value);
            patch.dungeonBlocks[(px>>4)*2+(pz>>4)].push_back({index,value});
        }
        return std::pair<DungeonData&,std::uint16_t>{data,index};
    };
    // api: scan down within each X slice. The block below a wall is read
    // before it is replaced, and the ceiling at +4 is only validated.
    for(int dx=-rx-1;dx<=rx+1;++dx) for(int dy=3;dy>=-1;--dy) for(int dz=-rz-1;dz<=rz+1;++dz) {
        State current=get(dx,dy,dz);
        if(dy!=-1 && !rim(dx,dz)) {
            if(block(current)!=54) write(dx,dy,dz,state(0));
        } else if(!solid(get(dx,dy-1,dz))) write(dx,dy,dz,state(0));
        else if(solid(current) && block(current)!=54) write(dx,dy,dz,state(dy==-1 && rng.integer(4)!=0?48:4));
    }
    for(int chest=0;chest<2;++chest) for(int attempt=0;attempt<3;++attempt) {
        int dx=rng.integer(2*rx+1)-rx,dz=rng.integer(2*rz+1)-rz;
        if(get(dx,0,dz)) continue;
        auto neighbor=[&](int face){return get(dx+directions[face][0],0,dz+directions[face][1]);};
        int walls=0;
        for(int face:horizontal) walls+=solid(neighbor(face));
        if(walls!=1) continue;
        // afs.f: an adjacent chest leaves the default north-facing state.
        int facing=2,wall=0;
        bool adjacent=false;
        for(int face:horizontal) {
            auto value=neighbor(face);
            if(block(value)==54) {adjacent=true;break;}
            if(opaque(value)) {
                if(wall) {wall=0;break;}
                wall=face;
            }
        }
        if(!adjacent) {
            if(wall) facing=wall^1;
            else {
                if(opaque(neighbor(facing))) facing^=1;
                if(opaque(neighbor(facing))) facing=facing==2?5:4;
                if(opaque(neighbor(facing))) facing^=1;
            }
        }
        auto [data,index]=write(dx,0,dz,state(54,facing));
        data.chests[index]=loot(rng);
        break;
    }
    auto [data,index]=write(0,0,0,state(52));
    constexpr DungeonMob mobs[]={DungeonMob::Skeleton,DungeonMob::Zombie,DungeonMob::Zombie,DungeonMob::Spider};
    data.spawners[index]=mobs[rng.integer(4)];
}
}
