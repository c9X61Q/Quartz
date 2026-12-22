#pragma once
#include "vanilla_light.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <limits>
#include <map>
#include <set>
#include <tuple>
#include <vector>

namespace Circuit {
using Pos=std::array<int,3>;
inline constexpr int plateDelay=20, dispenserDelay=4;
inline constexpr Pos down{0,-1,0},up{0,1,0};
inline constexpr Pos sides[]={{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}};
inline constexpr Pos faces[]={down,up,sides[0],sides[1],sides[2],sides[3]};
inline constexpr Pos add(Pos p,Pos d) {return {p[0]+d[0],p[1]+d[1],p[2]+d[2]};}
inline constexpr Pos opposite(Pos p) {return {-p[0],-p[1],-p[2]};}
inline constexpr bool tracked(int b) {
    return Item::stonePlate(b) || Item::redstoneWire(b) || b==Item::Tnt || Item::dispenser(b) ||
           Item::lever(b) || Item::repeater(b) || Item::redstoneTorch(b);
}
// adm.a(World, pos): normal material/full cube, with exclusions and
// state-dependent exceptions. Quartz currently has only bottom slabs/stairs.
inline constexpr bool supports(int b,bool plate) {
    return VanillaLight::normalCube(b) || b==Item::RedstoneBlock ||
           (Item::snowLayer(b) && Item::snowLayers(b)==7) ||
           (plate && b==Item::OakFence);
}
inline constexpr Pos inputSide(int b) {return Item::horizontalFacing[Item::repeaterMeta(b)&3];}
inline constexpr int repeaterDelay(int b) {return ((Item::repeaterMeta(b)>>2)+1)*2;}
inline constexpr bool leverSupport(int b,Pos outward) {
    return outward==up?supports(b,false):VanillaLight::normalCube(b);
}
inline constexpr bool torchSupport(int b,Pos outward) {
    if(outward==up) return supports(b,false) || b==Item::OakFence || b==Item::Glass;
    return !outward[1] && (VanillaLight::normalCube(b) || b==Item::RedstoneBlock);
}
inline int mountingState(const auto &get,Pos p,Pos face,int yaw,bool torch) {
    const auto on=[&](Pos d) {
        const auto b=get(add(p,opposite(d)));
        return torch?torchSupport(b,d):leverSupport(b,d);
    };
    const auto state=[&](Pos d) {
        const int m=d[0]>0?1:d[0]<0?2:d[2]>0?3:d[2]<0?4:
                    d[1]>0?(torch || !(yaw&1)?5:6):(yaw&1)?0:7;
        return torch?Item::torchState(m,true):Item::Lever0+m;
    };
    if(on(face)) return state(face);
    for(auto d:{sides[0],sides[3],sides[1],sides[2]}) if(on(d)) return state(d);
    return on(up)?state(up):Item::Air;
}
inline constexpr bool opaque(int b) {
    // afh.u uses Material.c() instead of Material.k(). Ice, TNT, and
    // leaves affect the visual connection without conducting power.
    return VanillaLight::normalCube(b) || b==Item::Tnt || b==Item::Ice || Item::leaves(b) || b==Item::RedstoneBlock;
}
inline constexpr bool connectsDirect(int b,Pos d) {
    if(Item::repeater(b)) return inputSide(b)==d || inputSide(b)==opposite(d);
    return Item::redstoneWire(b) || Item::stonePlate(b) || Item::tripwireHook(b) ||
           Item::lever(b) || Item::redstoneTorch(b) || b==Item::RedstoneBlock;
}
enum Connection {None,Side,Up};
inline Connection connection(const auto &get,Pos p,Pos d) {
    const auto other=add(p,d);
    const int b=get(other);
    if(connectsDirect(b,d)) return Side;
    if(!opaque(b)) return Item::redstoneWire(get(add(other,down)))?Side:None;
    return !opaque(get(add(p,up))) && Item::redstoneWire(get(add(other,up)))?Up:None;
}
inline std::array<float,3> color(int power) {
    const float f=power/15.f;
    return {power?f*.6f+.4f:.3f,std::max(0.f,f*f*.7f-.5f),std::max(0.f,f*f*.6f-.7f)};
}
inline unsigned tint(int power) {
    auto c=color(power);
    return (unsigned(c[0]*255)<<16)|(unsigned(c[1]*255)<<8)|unsigned(c[2]*255);
}
inline int emission(const auto &get,Pos pos,Pos face,bool strong,bool wires) {
    const int b=get(pos);
    // The argument is the direction from receiver to source, as in adm.c.
    if(b==Item::PressedStonePlate) return !strong || face==up?15:0;
    if(Item::tripwireHook(b) && (Item::hookMeta(b)&8))
        return !strong || face==Item::horizontalFacing[Item::hookMeta(b)&3]?15:0;
    if(Item::lever(b) && (Item::leverMeta(b)&8))
        return !strong || face==Item::leverDirection(Item::leverMeta(b))?15:0;
    if(Item::repeater(b)) return Item::poweredRepeater(b) && face==inputSide(b)?15:0;
    if(Item::redstoneTorch(b))
        return Item::litRedstoneTorch(b) && face!=Item::leverDirection(Item::torchMeta(b)) && (!strong || face==down)?15:0;
    if(b==Item::RedstoneBlock) return strong?0:15;
    if(!wires || !Item::redstoneWire(b)) return 0;
    const int power=Item::wirePower(b);
    if(!power || face==down) return 0;
    if(face==up) return power;
    int mask=0,query=0;
    const bool above=VanillaLight::normalCube(get(add(pos,up)));
    for(int i=0;i<4;++i) {
        const auto d=sides[i],n=add(pos,d);
        const int side=get(n);
        const bool solid=VanillaLight::normalCube(side);
        if(connectsDirect(side,d) ||
           (solid && !above && Item::redstoneWire(get(add(n,up)))) ||
           (!solid && Item::redstoneWire(get(add(n,down))))) mask|=1<<i;
        if(face==d) query=1<<i;
    }
    return !mask || ((mask&query) && !(mask&(query<4?12:3)))?power:0;
}
inline int received(const auto &get,Pos source,Pos face,bool wires=true) {
    if(!VanillaLight::normalCube(get(source))) return emission(get,source,face,false,wires);
    int level=0;
    for(auto d:faces) level=std::max(level,emission(get,add(source,d),d,true,wires));
    return level;
}
inline int powerAt(const auto &get,Pos p,bool wires=true) {
    int level=0;
    for(auto d:faces) {
        level=std::max(level,received(get,add(p,d),d,wires));
        if(level==15) break;
    }
    return level;
}
inline bool repeaterInput(const auto &get,Pos p,int b) {
    const auto face=inputSide(b),source=add(p,face);
    return received(get,source,face)>0 || Item::wirePower(get(source))>0;
}
inline bool repeaterLocked(const auto &get,Pos p,int b) {
    const auto input=inputSide(b);
    for(auto d:sides) if((d[0]!=0)!=(input[0]!=0)) {
        const auto side=add(p,d);
        if(Item::poweredRepeater(get(side)) && inputSide(get(side))==d) return true;
    }
    return false;
}
inline bool torchInput(const auto &get,Pos p,int b) {
    const auto d=opposite(Item::leverDirection(Item::torchMeta(b)));
    return received(get,add(p,d),d)>0;
}
inline int wireLevel(const auto &get,Pos p) {
    int level=powerAt(get,p,false);
    if(level==15) return level;
    const bool covered=VanillaLight::normalCube(get(add(p,up)));
    for(auto d:sides) {
        const auto n=add(p,d);
        const int b=get(n);
        level=std::max(level,Item::wirePower(b)-1);
        if(!VanillaLight::normalCube(b)) level=std::max(level,Item::wirePower(get(add(n,down)))-1);
        else if(!covered) level=std::max(level,Item::wirePower(get(add(n,up)))-1);
    }
    return level;
}

class Updates {
    using Column=std::pair<int,int>;
    // These blocks are placed explicitly (including structure edits). The
    // index avoids scanning terrain or force-loading chunks on a block tick.
    std::set<Pos> blocks,pending,receivers;
    std::set<Pos> plates;
    std::map<Column,int> plateColumns;
    std::map<Column,std::set<Pos>> waiting;
    std::map<Pos,std::uint64_t> due;
    std::set<std::pair<std::uint64_t,Pos>> plateTicks;
    enum Family {Dispenser=23,Torch=75,Repeater=93};
    struct Tick {
        std::uint64_t due;
        int priority;
        std::uint64_t order;
        Pos pos;
        Family family;
        auto operator<=>(const Tick &) const=default;
    };
    // adw matches by position and block family, including lit/unlit states.
    std::set<std::pair<Pos,Family>> scheduled,executing;
    std::set<Tick> ticks;
    std::deque<std::pair<std::uint64_t,Pos>> torchHistory;
    std::map<Pos,int> extinguishes;
    std::uint64_t time=0,order=0;
    void scheduleComponent(Pos p,Family family,int delay,int priority=0) {
        if(scheduled.emplace(p,family).second) ticks.insert({time+delay,priority,order++,p,family});
    }
    void pruneHistory() {
        while(!torchHistory.empty() && time-torchHistory.front().first>60) {
            auto i=extinguishes.find(torchHistory.front().second);
            if(!--i->second) extinguishes.erase(i);
            torchHistory.pop_front();
        }
    }
    void cancel(Pos p) {
        if(auto it=due.find(p);it!=due.end()) {
            plateTicks.erase({it->second,p});
            due.erase(it);
        }
    }
    void schedule(Pos p,std::uint64_t delay) {
        if(due.emplace(p,time+delay).second) plateTicks.emplace(time+delay,p);
    }
    template<class World> static bool ready(const World &w,Pos p,int r) {
        for(int x=(p[0]-r)>>4;x<=(p[0]+r)>>4;++x)
            for(int z=(p[2]-r)>>4;z<=(p[2]+r)>>4;++z)
                if(!w.cached({x,z})) return false;
        return true;
    }
public:
    void stage(Pos p,int old,int next) {
        if(Item::stonePlate(old)!=Item::stonePlate(next)) {
            Column key{p[0]>>4,p[2]>>4};
            if(Item::stonePlate(next)) {plates.insert(p);++plateColumns[key];}
            else {plates.erase(p);if(!--plateColumns[key]) plateColumns.erase(key);}
        }
        if(Item::stonePlate(old) && next!=Item::PressedStonePlate) cancel(p);
        if(tracked(next)) {
            blocks.insert(p);
            pending.insert(p);
        } else if(tracked(old)) {
            blocks.erase(p);
            pending.erase(p);
            receivers.erase(p);
        }
        if(next==Item::PressedStonePlate) schedule(p,plateDelay);
    }
    void changed(Pos p) {
        if(blocks.empty()) return;
        // Include the wire topology, conducting cubes, and power one block
        // above a dispenser.
        for(int x=-3;x<=3;++x) for(int z=-3+std::abs(x);z<=3-std::abs(x);++z)
            for(int y=-3+std::abs(x)+std::abs(z);y<=3-std::abs(x)-std::abs(z);++y) {
                const Pos n{p[0]+x,p[1]+y,p[2]+z};
                if(blocks.contains(n)) pending.insert(n);
            }
    }
    void resume(Pos p,int delay) {
        cancel(p);
        schedule(p,std::clamp(delay,0,plateDelay));
    }
    void saved(const auto &visit) const {
        for(const auto &[tick,p]:plateTicks) visit(p,int(tick>time?tick-time:0));
    }
    void resumeDispenser(Pos p,int delay) {scheduleComponent(p,Dispenser,std::clamp(delay,0,dispenserDelay));}
    void savedDispensers(const auto &visit) const {
        for(const auto &t:ticks) if(t.family==Dispenser) visit(t.pos,int(t.due>time?t.due-time:0));
    }
    void resumeComponent(Pos p,int family,int delay,int priority) {
        if(family!=Dispenser && family!=Torch && family!=Repeater) return;
        scheduleComponent(p,Family(family),std::clamp(delay,0,160),std::clamp(priority,-3,0));
    }
    void savedComponents(const auto &visit) const {
        for(const auto &t:ticks) visit(t.pos,int(t.family),int(t.due>time?t.due-time:0),t.priority);
    }
    void placedRepeater(const auto &get,Pos p) {
        const int b=get(p);
        if(Item::repeater(b) && repeaterInput(get,p,b)) scheduleComponent(p,Repeater,1);
    }
    bool hasPlate(Pos p) const {return plates.contains(p);}
    void nearPlateColumns(Column center,int radius,const auto &visit) const {
        if(plateColumns.empty()) return;
        std::set<Column> neighbors;
        const auto end=plateColumns.upper_bound({center.first+radius+1,std::numeric_limits<int>::max()});
        for(auto it=plateColumns.lower_bound({center.first-radius-1,std::numeric_limits<int>::min()});it!=end;++it) {
            auto [x,z]=it->first;
            if(std::abs(z-center.second)>radius+1) continue;
            for(int dx=-1;dx<=1;++dx) for(int dz=-1;dz<=1;++dz)
                if(std::abs(x+dx-center.first)<=radius && std::abs(z+dz-center.second)<=radius)
                    neighbors.emplace(x+dx,z+dz);
        }
        for(auto column:neighbors) visit(column);
    }
    void tickPlates(auto &world,const std::set<Pos> &occupied,const auto &sound) {
        ++time;
        auto update=[&](Pos p,bool pressed) {
            const bool contact=occupied.contains(p);
            if(pressed!=contact) {
                world.setLive(p,contact?Item::PressedStonePlate:Item::StonePressurePlate);
                sound(p,contact);
            }
            if(contact) schedule(p,plateDelay);
        };
        for(int n=0;n<1000 && !plateTicks.empty() && plateTicks.begin()->first<=time;++n) {
            const auto p=plateTicks.begin()->second;
            cancel(p);
            if(!ready(world,p,0)) {schedule(p,1);continue;}
            if(world.get(p)==Item::PressedStonePlate) update(p,true);
        }
        for(auto p:occupied)
            if(hasPlate(p) && ready(world,p,0) && world.get(p)==Item::StonePressurePlate) update(p,false);
    }
    void tickComponents(auto &world,const auto &fire,const auto &burned,const auto &settle) {
        if(ticks.empty() || ticks.begin()->due>time) return;
        const auto get=[&](Pos p){return world.get(p);};
        std::vector<Tick> batch;
        for(int n=0;n<1000 && !ticks.empty() && ticks.begin()->due<=time;++n) {
            const auto t=*ticks.begin();
            ticks.erase(ticks.begin());
            scheduled.erase({t.pos,t.family});
            executing.emplace(t.pos,t.family);
            batch.push_back(t);
        }
        pruneHistory();
        for(const auto &t:batch) {
            const auto p=t.pos;
            executing.erase({p,t.family});
            if(!ready(world,p,t.family==Dispenser?1:2)) {
                scheduleComponent(p,t.family,1,t.priority);
                continue;
            }
            const auto b=get(p);
            if(t.family==Dispenser && Item::dispenser(b)) fire(p);
            else if(t.family==Repeater && Item::repeater(b) && !repeaterLocked(get,p,b)) {
                const bool on=Item::poweredRepeater(b),input=repeaterInput(get,p,b);
                if(!on && !input) scheduleComponent(p,Repeater,repeaterDelay(b),-1);
                if(!on || !input) world.setLive(p,Item::repeaterState(Item::repeaterMeta(b),!on));
            } else if(t.family==Torch && Item::redstoneTorch(b)) {
                const bool lit=Item::litRedstoneTorch(b),input=torchInput(get,p,b);
                if(lit && input) {
                    world.setLive(p,Item::torchState(Item::torchMeta(b),false));
                    torchHistory.emplace_back(time,p);
                    if(++extinguishes[p]>=8) {
                        burned(p);
                        scheduleComponent(p,Torch,160);
                    }
                } else if(!lit && !input && (!extinguishes.contains(p) || extinguishes.at(p)<8)) {
                    world.setLive(p,Item::torchState(Item::torchMeta(b),true));
                }
            }
            settle();
        }
    }
    void settle(auto &world,const auto &drop,const auto &prime) {
        const auto get=[&](Pos p){return world.get(p);};
        for(auto it=waiting.begin();it!=waiting.end();) {
            if(world.cached(it->first)) {pending.merge(it->second);it=waiting.erase(it);}
            else ++it;
        }
        auto available=[&](Pos p) {
            for(int x=(p[0]-3)>>4;x<=(p[0]+3)>>4;++x)
                for(int z=(p[2]-3)>>4;z<=(p[2]+3)>>4;++z)
                    if(!world.cached({x,z})) {waiting[{x,z}].insert(p);return false;}
            return true;
        };
        int remaining=32768;
        while(remaining>0 && (!pending.empty() || !receivers.empty())) {
            if(pending.empty()) {
                auto p=*receivers.begin();
                receivers.erase(receivers.begin());
                --remaining;
                if(!available(p)) continue;
                const int b=get(p);
                if(b==Item::Tnt && powerAt(get,p)) prime(p);
                else if(Item::dispenser(b)) {
                    const int meta=Item::dispenserMeta(b);
                    const bool powered=powerAt(get,p) || powerAt(get,add(p,up));
                    if(powered!=bool(meta&8)) {
                        if(powered) scheduleComponent(p,Dispenser,dispenserDelay);
                        world.setLive(p,Item::dispenserState((meta&7)|(powered?8:0)));
                    }
                }
                continue;
            }
            const auto p=*pending.begin();
            pending.erase(pending.begin());
            --remaining;
            if(!blocks.contains(p) || !available(p)) continue;
            const int b=get(p);
            if(b==Item::Tnt || Item::dispenser(b)) receivers.insert(p);
            else if(Item::lever(b) || Item::redstoneTorch(b) || Item::repeater(b)) {
                const bool lever=Item::lever(b),torch=Item::redstoneTorch(b);
                const auto outward=lever?Item::leverDirection(Item::leverMeta(b)):
                                    torch?Item::leverDirection(Item::torchMeta(b)):up;
                const int support=get(add(p,opposite(outward)));
                if(!(lever?leverSupport(support,outward):torch?torchSupport(support,outward):supports(support,false))) {
                    world.editBlock(p,Item::Air);
                    drop(p,Item::asItem(b));
                } else if(torch && Item::litRedstoneTorch(b)==torchInput(get,p,b)) {
                    scheduleComponent(p,Torch,2);
                } else if(!lever && !torch && !repeaterLocked(get,p,b) &&
                          Item::poweredRepeater(b)!=repeaterInput(get,p,b) && !executing.contains({p,Repeater})) {
                    const auto input=inputSide(b);
                    const auto after=get(add(p,opposite(input)));
                    const int priority=Item::repeater(after) && inputSide(after)!=opposite(input)?-3:Item::poweredRepeater(b)?-2:-1;
                    scheduleComponent(p,Repeater,repeaterDelay(b),priority);
                }
            }
            else if(Item::redstoneWire(b) || Item::stonePlate(b)) {
                if(!supports(get(add(p,down)),Item::stonePlate(b))) {
                    world.editBlock(p,Item::Air);
                    drop(p,Item::asItem(b));
                } else if(Item::redstoneWire(b)) {
                    const int next=Item::RedstoneWire0+wireLevel(get,p);
                    if(next!=b) world.setLive(p,next);
                }
            }
        }
    }
};
}
