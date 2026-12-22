#pragma once
#include "redstone.hpp"
#include <deque>
#include <optional>
#include <tuple>
#include <utility>

namespace Tripwire {
using Circuit::Pos;
using Circuit::add;
inline constexpr int delay=10,range=41;
inline constexpr int pressed=1,suspended=2,attached=4,disarmed=8;
inline constexpr int output=8;
inline constexpr bool member(int block) {return Item::tripwire(block) || Item::tripwireHook(block);}
inline constexpr Pos direction(int hook) {return Item::horizontalFacing[Item::hookMeta(hook)&3];}
inline constexpr Pos opposite(Pos v) {return {-v[0],-v[1],-v[2]};}
inline constexpr Pos along(Pos start,Pos dir,int n) {
    return {start[0]+n*dir[0],start[1],start[2]+n*dir[2]};
}
inline bool connected(const auto &get,Pos cell,int state,Pos dir) {
    const int neighbor=get(add(cell,dir));
    if(Item::tripwireHook(neighbor)) return direction(neighbor)==opposite(dir);
    return Item::tripwire(neighbor) && !((Item::tripwireMeta(neighbor)^Item::tripwireMeta(state))&suspended);
}
enum class Sound {Engage,Release,Attach,Detach};

class Updates {
    using Column=std::pair<int,int>;
    using Entry=std::pair<Pos,bool>; // cell and whether this is a hook tick
    using Tick=std::tuple<std::uint64_t,std::uint64_t,Entry>;
    struct Change {Pos pos;int old,next;};
    struct Override {Pos pos;int block;}; // a broken segment behaves as powered until the scheduled recheck
    struct Line {
        Pos hook,dir;
        int previous,far=0;
        bool taut=false,powered=false,removed=false;
        std::array<int,range+1> segments{};
    };
    std::set<Pos> components,support;
    std::map<Column,int> wireColumns;
    std::deque<Change> work;
    std::set<Tick> ticks;
    std::set<Entry> scheduled;
    std::uint64_t time=0,order=0;

    static Column column(Pos p) {return {p[0]>>4,p[2]>>4};}
    static bool loaded(const auto &world,Pos p) {return world.cached(column(p));}
    static bool hanging(const auto &world,Pos p) {return !Circuit::supports(world.get(add(p,Circuit::down)),false);}
    void schedule(Pos p,bool hook,int remaining=delay) {
        if(scheduled.emplace(p,hook).second)
            ticks.emplace(time+std::clamp(remaining,0,delay),order++,Entry{p,hook});
    }
    // akj scans through gaps so the opposite hook can be cleared. Only
    // the current notification's segment may stand in for a removed block.
    static std::optional<Line> inspect(const auto &world,Pos hook,int previous,bool removed,
                                       std::optional<Override> change={}) {
        if(!loaded(world,hook)) return {};
        Line line{hook,direction(previous),previous,0,!removed,false,removed};
        const bool isHanging=hanging(world,hook);
        for(int i=1;i<=range;++i) {
            const auto p=along(hook,line.dir,i);
            if(!loaded(world,p)) {
                if(!line.taut && !(Item::hookMeta(previous)&(attached|output))) break;
                return {};
            }
            const int block=world.get(p);
            if(Item::tripwireHook(block)) {
                if(direction(block)==opposite(line.dir)) line.far=i;
                break;
            }
            const bool changed=change && change->pos==p;
            const int segment=changed?change->block:block;
            if(!Item::tripwire(segment)) {line.taut=false;continue;}
            const int meta=Item::tripwireMeta(segment);
            line.segments[i]=segment;
            line.taut&=bool(meta&suspended)==isHanging && (!changed || !(meta&disarmed));
            line.powered|=(meta&(pressed|disarmed))==pressed;
        }
        line.taut&=line.far>1;
        line.powered&=line.taut;
        return line;
    }
    static void apply(auto &world,const Line &line,const auto &sound) {
        const int meta=Item::hookMeta(line.previous);
        const int flags=(line.taut?attached:0)|(line.powered?output:0);
        auto feedback=[&](Pos p) {
            // akj gives power changes priority over changes to attachment.
            if(bool(meta&output)!=line.powered) sound(p,line.powered?Sound::Engage:Sound::Release);
            else if(bool(meta&attached)!=line.taut) sound(p,line.taut?Sound::Attach:Sound::Detach);
        };
        if(line.far) {
            const auto far=along(line.hook,line.dir,line.far);
            world.setCircuitState(far,Item::Hook0+((meta+2)&3)+flags);
            feedback(far);
        }
        feedback(line.hook);
        if(!line.removed) world.setCircuitState(line.hook,Item::Hook0+(meta&3)+flags);
        if(bool(meta&attached)!=line.taut) for(int i=1;i<line.far;++i) if(line.segments[i]) {
            const auto p=along(line.hook,line.dir,i);
            if(Item::tripwire(world.get(p))) {
                const int bits=Item::tripwireMeta(line.segments[i]);
                world.setCircuitState(p,Item::Tripwire0+((bits&~attached)|(line.taut?attached:0)));
            }
        }
    }
    bool notifyWire(auto &world,Pos pos,int block,const auto &sound) {
        std::array<std::optional<Line>,2> plans;
        // aki performs one search per axis, towards south and west.
        for(int side=0;side<2;++side) for(int n=1;n<=range;++n) {
            const auto dir=Item::horizontalFacing[side],p=along(pos,dir,n);
            if(!loaded(world,p)) return false;
            const int neighbor=world.get(p);
            if(Item::tripwireHook(neighbor) && direction(neighbor)==opposite(dir)) {
                plans[side]=inspect(world,p,neighbor,false,Override{pos,block});
                if(!plans[side]) return false;
            }
            if(!Item::tripwire(neighbor)) break;
        }
        for(const auto &line:plans) if(line) {
            schedule(line->hook,true);
            apply(world,*line,sound);
        }
        return true;
    }
    bool applyChange(auto &world,const Change &change,const auto &sound) {
        const auto [p,old,next]=change;
        if(!loaded(world,p)) return false;
        if(Item::tripwire(old) && !Item::tripwire(next)) {
            // A break deferred while a column loads cannot stand in for a
            // real segment that has since been placed at the same position.
            if(Item::tripwire(world.get(p))) return true;
            return notifyWire(world,p,Item::Tripwire0+(Item::tripwireMeta(old)|pressed),sound);
        }
        if(Item::tripwireHook(old) && !Item::tripwireHook(next) && (Item::hookMeta(old)&(attached|output))) {
            if(auto line=inspect(world,p,old,true)) apply(world,*line,sound);
            else return false;
        }
        // A later edit may already have removed the just-placed component.
        const int current=world.get(p);
        if(Item::tripwire(current) && Item::tripwire(next)) {
            return notifyWire(world,p,current,sound);
        }
        if(Item::tripwireHook(current) && Item::tripwireHook(next) && !Item::tripwireHook(old)) {
            if(auto line=inspect(world,p,current,false)) apply(world,*line,sound);
            else return false;
        }
        return true;
    }
public:
    void stage(Pos p,int old,int next) {
        if(member(next)) components.insert(p);
        else components.erase(p);
        if(Item::tripwire(old)!=Item::tripwire(next)) {
            const auto key=column(p);
            if(Item::tripwire(next)) ++wireColumns[key];
            else if(auto it=wireColumns.find(key);it!=wireColumns.end() && !--it->second) wireColumns.erase(it);
        }
    }
    void changed(Pos p,int old,int next) {
        if(member(old) || member(next)) work.push_back({p,old,next});
        if(components.empty()) return;
        for(auto dir:Circuit::faces) {
            const auto neighbor=add(p,dir);
            if(components.contains(neighbor)) support.insert(neighbor);
        }
    }
    bool hasWire(Column p) const {return wireColumns.contains(p);}
    void nearWireColumns(Column center,int radius,const auto &visit) const {
        std::set<Column> neighbors;
        const auto end=wireColumns.upper_bound({center.first+radius+1,std::numeric_limits<int>::max()});
        for(auto it=wireColumns.lower_bound({center.first-radius-1,std::numeric_limits<int>::min()});it!=end;++it) {
            auto [x,z]=it->first;
            if(std::abs(z-center.second)>radius+1) continue;
            for(int dx=-1;dx<=1;++dx) for(int dz=-1;dz<=1;++dz)
                if(std::abs(x+dx-center.first)<=radius && std::abs(z+dz-center.second)<=radius)
                    neighbors.emplace(x+dx,z+dz);
        }
        for(auto p:neighbors) visit(p);
    }
    bool hasWires() const {return !wireColumns.empty();}
    void resume(Pos p,bool hook,int remaining) {schedule(p,hook,remaining);}
    void saved(const auto &visit) const {
        for(const auto &[due,_,key]:ticks) visit(key.first,key.second,int(due>time?due-time:0));
    }
    void resumeChange(Pos p,int old,int next) {
        if(member(old) || member(next)) work.push_back({p,old,next});
    }
    void saveChanges(const auto &visit) const {
        for(const auto &[p,old,next]:work) visit(p,old,next);
    }
    void resumeSupport(Pos p) {if(components.contains(p)) support.insert(p);}
    void saveSupports(const auto &visit) const {for(auto p:support) visit(p);}
    void flush(auto &world,const auto &drop,const auto &sound) {
        // Losing a support block uses the normal break hook (including a
        // wire's tamper pulse), then produces the corresponding item.
        auto checking=std::exchange(support,std::set<Pos>{});
        for(auto p:checking) {
            if(!loaded(world,p)) {support.insert(p);continue;}
            const int b=world.get(p);
            bool remove=false;
            if(Item::tripwire(b)) remove=hanging(world,p)!=bool(Item::tripwireMeta(b)&suspended);
            if(Item::tripwireHook(b)) {
                const auto wall=add(p,opposite(direction(b)));
                if(!loaded(world,wall)) {support.insert(p);continue;}
                remove=!VanillaLight::normalCube(world.get(wall));
            }
            if(remove) {
                world.editBlock(p,Item::Air);
                drop(p,Item::asItem(b));
            }
        }
        for(std::size_t n=0,count=work.size();n<count;++n) {
            const auto event=work.front();work.pop_front();
            if(!applyChange(world,event,sound)) work.push_back(event);
        }
    }
    void tick(auto &world,const std::set<Pos> &occupied,const auto &drop,const auto &sound) {
        ++time;
        flush(world,drop,sound);
        auto touch=[&](Pos p,int wire,bool contact) {
            const int meta=Item::tripwireMeta(wire);
            if(bool(meta&pressed)!=contact) {
                const int next=Item::Tripwire0+((meta&~pressed)|(contact?pressed:0));
                world.setCircuitState(p,next);
                if(!notifyWire(world,p,next,sound)) work.push_back({p,wire,next});
            }
            if(contact) schedule(p,false);
        };
        for(int n=0;n<1000 && !ticks.empty() && std::get<0>(*ticks.begin())<=time;++n) {
            const auto [p,hook]=std::get<2>(*ticks.begin());
            scheduled.erase({p,hook});
            ticks.erase(ticks.begin());
            if(!loaded(world,p)) {schedule(p,hook,1);continue;}
            const int b=world.get(p);
            if(hook && Item::tripwireHook(b)) {
                if(auto line=inspect(world,p,b,false)) apply(world,*line,sound);
                else schedule(p,true,1);
            } else if(!hook && Item::tripwire(b) && (Item::tripwireMeta(b)&pressed))
                touch(p,b,occupied.contains(p));
        }
        for(auto p:occupied) if(loaded(world,p)) {
            const int b=world.get(p);
            if(Item::tripwire(b) && !(Item::tripwireMeta(b)&pressed)) touch(p,b,true);
        }
    }
};
}
