#pragma once
#include "items.hpp"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <set>

// Runtime Overworld block ticks, independent of the synchronous population
// callbacks and random streams in worldgen_springs.cpp.
class LiquidTicks {
    using Pos=std::array<int,3>;
    using Block=std::uint16_t;
    struct Tick {
        std::uint64_t due,order;
        Pos pos;
        auto operator<=>(const Tick &) const=default;
    };
    std::set<Tick> queue;
    std::map<Pos,std::set<Tick>::iterator> scheduled;
    std::uint64_t time=0,order=0,random=0;
    std::function<void(Pos)> feedback;
    static constexpr std::uint64_t multiplier=25214903917ULL,randomMask=(1ULL<<48)-1;
    static constexpr Pos down{0,-1,0},up{0,1,0};
    static constexpr Pos sides[]={{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}}; // EnumSet order
    static constexpr Pos neighbors[]={{-1,0,0},{1,0,0},down,up,{0,0,-1},{0,0,1}};
    static Pos offset(Pos p,Pos d) {return {p[0]+d[0],p[1]+d[1],p[2]+d[2]};}
    static Block get(const auto &world,Pos p) {return inside(p)?world.get(p):Block(Item::Air);}
    static bool blocksFlow(Block b) {return solidMaterial(b) || b==Item::Reeds;}
    static int delay(Block b) {return Item::lava(b)?30:5;}
    static int levelOf(Block b,bool lava) {
        return (lava?Item::lava(b):Item::water(b))?Item::liquidLevel(b):-1;
    }
    static bool canFlowInto(Block b,bool lava) {
        return levelOf(b,lava)<0 && !Item::lava(b) && !blocksFlow(b);
    }
    static bool canSearch(Block b,bool lava) {return !blocksFlow(b) && levelOf(b,lava)!=0;}
    void cancel(Pos p) {
        if(auto it=scheduled.find(p);it!=scheduled.end()) {
            queue.erase(it->second);
            scheduled.erase(it);
        }
    }
    void schedule(Pos p,int ticks) {
        if(scheduled.contains(p) || !inside(p)) return;
        auto entry=queue.insert({time+unsigned(ticks),order++,p}).first;
        scheduled.emplace(p,entry);
    }
    bool harden(auto &world,Pos p,Block b) {
        if(!Item::lava(b) || Item::liquidLevel(b)>4) return false;
        for(auto d:neighbors) {
            if(d==down || !Item::water(get(world,offset(p,d)))) continue;
            cancel(p);
            world.setLive(p,Item::liquidSource(b)?Item::Obsidian:Item::Cobble);
            if(feedback) feedback(p); // ahv.e: the former lava cell
            // Removing lava cannot introduce another water contact. It can
            // change the route for an adjacent fluid on its next tick.
            for(auto n:neighbors) {
                auto adjacent=offset(p,n);
                if(auto id=get(world,adjacent);Item::liquid(id)) schedule(adjacent,delay(id));
            }
            return true;
        }
        return false;
    }
    void notify(auto &world,Pos p) {
        for(auto d:neighbors) {
            auto adjacent=offset(p,d);
            if(auto b=get(world,adjacent);Item::liquid(b) && !harden(world,adjacent,b))
                schedule(adjacent,delay(b));
        }
    }
    void flowInto(auto &world,Pos p,bool lava,int level,const auto &washDrop) {
        if(!inside(p)) return;
        auto b=get(world,p);
        if(!canFlowInto(b,lava)) return;
        if(lava && b && feedback) feedback(p);
        auto lower=offset(p,down),upper=offset(p,up);
        if(b==Item::UpperPlant && Item::doublePlant(get(world,lower))) {
            if(!lava) washDrop(lower,get(world,lower));
            edit(world,lower,Item::Air);
        } else if(!lava && b && !Item::snowLayer(b)) washDrop(p,b);
        if(Item::doublePlant(b) && get(world,upper)==Item::UpperPlant) edit(world,upper,Item::Air);
        edit(world,p,Block(Item::fromLiquidLevel(lava,level)));
    }
    static int slope(const auto &world,Pos p,int depth,int from,bool lava) {
        int best=1000;
        for(int dir=0;dir<4;++dir) if(dir!=(from^1)) {
            auto n=offset(p,sides[dir]);
            if(!canSearch(get(world,n),lava)) continue;
            if(!blocksFlow(get(world,offset(n,down)))) return depth;
            if(depth<4) best=std::min(best,slope(world,n,depth+1,dir,lava));
        }
        return best;
    }
    void update(auto &world,Pos p,Block b,const auto &washDrop) {
        bool lava=Item::lava(b);
        int step=lava?2:1,level=Item::liquidLevel(b);
        auto below=offset(p,down);
        auto under=get(world,below);
        if(level>0) {
            int smallest=8,sources=0;
            for(auto d:sides) {
                int n=levelOf(get(world,offset(p,d)),lava);
                if(n<0) continue;
                sources+=n==0;
                smallest=std::min(smallest,n>=8?0:n);
            }
            int next=smallest+step;
            if(next>=8) next=-1;
            if(int above=levelOf(get(world,offset(p,up)),lava);above>=0) next=above>=8?above:above+8;
            if(!lava && sources>=2 && (solidMaterial(under) || levelOf(under,false)==0)) next=0;
            int wait=delay(b);
            if(lava && level<8 && next<8 && next>level) {
                random=(random*multiplier+11)&randomMask;
                if(random>>46) wait*=4;
            }
            if(next!=level) {
                level=next;
                world.setLive(p,level<0?Item::Air:Item::fromLiquidLevel(lava,level));
                if(level>=0) schedule(p,wait);
                notify(world,p);
                under=get(world,below);
            }
        }
        if(canFlowInto(under,lava)) {
            if(lava && Item::water(under)) {
                edit(world,below,Item::Stone);
                if(feedback) feedback(below); // agl: the former water cell
            }
            else flowInto(world,below,lava,level>=8?level:level+8,washDrop);
        } else if(level>=0 && (level==0 || blocksFlow(under))) {
            int spread=level>=8?1:level+step;
            if(spread>=8) return;
            std::array<int,4> cost;
            for(int dir=0;dir<4;++dir) {
                auto n=offset(p,sides[dir]);
                cost[dir]=1001;
                if(canSearch(get(world,n),lava))
                    cost[dir]=blocksFlow(get(world,offset(n,down)))?slope(world,n,1,dir,lava):0;
            }
            int best=*std::min_element(cost.begin(),cost.end());
            if(best>1000) return;
            for(int dir=0;dir<4;++dir) if(cost[dir]==best) flowInto(world,offset(p,sides[dir]),lava,spread,washDrop);
        }
    }
public:
    static bool inside(Pos p) {
        return p[1]>=0 && p[1]<256 && p[0]>=-30000000 && p[0]<30000000 && p[2]>=-30000000 && p[2]<30000000;
    }
    static bool solidMaterial(Block b) {
        return Item::stonePlate(b) || (Item::solid(b) && b!=Item::FlowerPot);
    }
    void reset(std::uint64_t seed) {
        scheduled.clear();queue.clear();time=order=0;
        random=(seed^multiplier)&randomMask;
    }
    void setFeedback(std::function<void(Pos)> callback) {feedback=std::move(callback);}
    void edit(auto &world,Pos p,Block id,bool still=false) {
        if(!inside(p) || world.get(p)==id) return;
        cancel(p);
        world.setLive(p,id);
        if(Item::liquid(id) && !harden(world,p,id) && !still) schedule(p,delay(id));
        notify(world,p);
    }
    void tick(auto &world,const auto &washDrop) {
        ++time;
        // le processes at most 1000 due entries per game tick. Neighbor
        // changes may schedule further work, always for a later game tick.
        for(int i=0;i<1000 && !queue.empty() && queue.begin()->due<=time;++i) {
            auto p=queue.begin()->pos;
            cancel(p);
            if(!world.liquidNeighborhoodReady(p)) {
                schedule(p,20);
                continue;
            }
            if(auto b=get(world,p);Item::liquid(b) && !harden(world,p,b)) update(world,p,b,washDrop);
        }
    }
    template<class F> void pending(F visit) const {
        for(const auto &tick:queue) visit(tick.pos,int(tick.due>time?tick.due-time:0));
    }
    void resume(const auto &world,Pos p,int ticks) {
        if(Item::liquid(get(world,p))) schedule(p,std::clamp(ticks,0,120));
    }
    std::uint64_t randomState() const {return random;}
    void restoreRandom(std::uint64_t value) {random=value&randomMask;}
};
