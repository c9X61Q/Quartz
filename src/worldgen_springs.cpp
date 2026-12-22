#include "worldgen_springs.hpp"

namespace worldgen {
namespace {
using detail::JavaRandom;
using P=SpringPos;
constexpr int block(State value) {return value&4095;}
constexpr int level(State value) {return value>>12;}
constexpr int kind(State value) {
    const int b=block(value);
    return b>=8 && b<=11?b&~1:0;
}
constexpr P operator+(P p,P d) {return {p.x+d.x,p.y+d.y,p.z+d.z};}
constexpr P down{0,-1,0},up{0,1,0},north{0,0,-1},south{0,0,1},west{-1,0,0},east{1,0,0};
// cq.c.HORIZONTAL for search and the EnumSet direction order for spread.
constexpr P searchOrder[]={north,east,south,west};
constexpr P spreadOrder[]={north,south,west,east};
constexpr P notifyOrder[]={west,east,down,up,north,south};
constexpr int chunkAt(int x) {return x>>4;}
constexpr bool inside(P p) {
    return p.y>=0 && p.y<256 && p.x>=-30000000 && p.x<30000000 && p.z>=-30000000 && p.z<30000000;
}

// Material flags for the blocks reached during common Overworld population.
// Leaves, snow blocks, cactus and ice block flow despite partial geometry
// or transparency. Reeds block it too, by an explicit agl exception.
constexpr bool blocksMovement(int id) {
    switch(id) {
    case 0: case 6: case 8: case 9: case 10: case 11: case 30: case 31: case 32:
    case 37: case 38: case 39: case 40: case 50: case 51: case 55: case 59:
    case 63: case 65: case 68: case 69: case 70: case 72: case 75: case 76:
    case 77: case 78: case 83: case 90: case 104: case 105: case 106: case 111:
    case 115: case 127: case 131: case 132: case 141: case 142: case 143: case 171:
    case 175: case 176: case 177:
        return false;
    default:
        return true;
    }
}
constexpr bool blocksFlow(State value) {
    int id=block(value);
    return blocksMovement(id) || id==63 || id==65 || id==83 || id==90;
}

class Flow {
    SpringWorld &world;
    JavaRandom &worldRandom;
    State get(P p) const {return inside(p)?world.get(p):state(0);}
    int at(P p,int fluid) const {
        State s=get(p);
        return kind(s)==fluid?level(s):-1;
    }
    bool canEnter(State s,int fluid) const {
        return kind(s)!=fluid && kind(s)!=10 && !blocksFlow(s);
    }
    bool canSearch(State s,int fluid) const {
        return !blocksFlow(s) && (kind(s)!=fluid || level(s)>0);
    }
    int slope(P p,int depth,int except,int fluid) const {
        int best=1000;
        for(int dir=0;dir<4;++dir) if(dir!=except) {
            P next=p+searchOrder[dir];
            if(!canSearch(get(next),fluid)) continue;
            if(!blocksFlow(get(next+down))) return depth;
            if(depth<4) best=std::min(best,slope(next,depth+1,(dir+2)%4,fluid));
        }
        return best;
    }

    // le.scheduleUpdate invokes a fluid tick synchronously only if every
    // chunk touched by the eight-block neighborhood is already loaded.
    void schedule(P p,int fluid) {
        if(p.y+8<0 || p.y-8>=256) return;
        for(int x=chunkAt(p.x-8);x<=chunkAt(p.x+8);++x)
            for(int z=chunkAt(p.z-8);z<=chunkAt(p.z+8);++z)
                if(!world.loaded(x,z)) return;
        State s=get(p);
        if(block(s)==fluid) tick(p,fluid,level(s),worldRandom);
    }
    void notify(P p) {
        for(auto dir:notifyOrder) {
            const P next=p+dir;
            const State s=get(next);
            if(block(s)==175) {
                // agi checks the other half as well as the lower half's soil.
                // Remove the upper half first (flag 2), then notify from
                // the lower half (flag 3), as the server does.
                const bool upper=(level(s)&8)!=0;
                const P bottom=upper?next+down:next;
                const P top=bottom+up;
                if(upper) {
                    if(block(get(bottom))!=175) set(top,state(0),false);
                } else {
                    const int support=block(get(bottom+down));
                    if(block(get(top))!=175 || (support!=2 && support!=3 && support!=60)) {
                        if(block(get(top))==175) set(top,state(0),false);
                        set(bottom,state(0),true);
                    }
                }
                continue;
            }
            if(!kind(s) || mix(next,s)) continue;
            if(block(s)&1) {
                set(next,state(kind(s),level(s)),false);
                schedule(next,kind(s));
            }
        }
    }
    bool mix(P p,State s) {
        if(kind(s)!=10 || level(s)>4) return false;
        for(auto dir:std::array{up,north,south,west,east}) if(kind(get(p+dir))==8) {
            set(p,state(level(s)==0?49:4),true);
            return true;
        }
        return false;
    }
    void set(P p,State s,bool neighbors,bool immediate=true) {
        if(!inside(p)) return;
        State old=get(p);
        if(s==old) return;
        world.write(p,s);
        if(block(s)!=block(old) && block(s)==kind(s) && kind(s) && !mix(p,s) && immediate)
            schedule(p,kind(s));
        if(neighbors) notify(p);
    }
    void flowTo(P p,int fluid,int amount) {
        if(canEnter(get(p),fluid)) set(p,state(fluid,amount),true);
    }
    void tick(P p,int fluid,int amount,JavaRandom &rng) {
        const int step=fluid==10?2:1;
        if(amount>0) {
            int smallest=8,sources=0;
            for(auto dir:searchOrder) {
                int n=at(p+dir,fluid);
                if(n<0) continue;
                if(!n) ++sources;
                smallest=std::min(smallest,n>=8?0:n);
            }
            int next=smallest+step;
            if(next>=8) next=-1;
            if(int above=at(p+up,fluid);above>=0) next=above>=8?above:above+8;
            State below=get(p+down);
            if(fluid==8 && sources>=2 && (blocksMovement(block(below)) || (kind(below)==8 && !level(below))))
                next=0;
            // Vanilla rolls for delayed lava decay. In the immediate path
            // delay has no bearing on the recursive tick, but the RNG does.
            if(fluid==10 && amount<8 && next<8 && next>amount) rng.integer(4);
            if(next==amount) set(p,state(fluid+1,amount),false);
            else {
                amount=next;
                if(amount<0) set(p,state(0),true);
                else {
                    set(p,state(fluid,amount),false);
                    schedule(p,fluid);
                    notify(p);
                }
            }
        } else set(p,state(fluid+1),false);
        P below=p+down;
        State under=get(below);
        if(canEnter(under,fluid)) {
            if(fluid==10 && kind(under)==8) set(below,state(1),true);
            else flowTo(below,fluid,amount>=8?amount:amount+8);
        } else if(amount>=0 && (!amount || blocksFlow(under))) {
            const int spreading=amount>=8?1:amount+step;
            if(spreading>=8) return;
            std::array<int,4> cost;
            int best=1000;
            for(int i=0;i<4;++i) {
                P next=p+spreadOrder[i];
                cost[i]=1001;
                if(!canSearch(get(next),fluid)) continue;
                // The reverse indices in searchOrder are S, N, E, W.
                constexpr int opposite[]={2,0,1,3};
                cost[i]=blocksFlow(get(next+down))?slope(next,1,opposite[i],fluid):0;
                best=std::min(best,cost[i]);
            }
            for(int i=0;i<4;++i) if(cost[i]==best) flowTo(p+spreadOrder[i],fluid,spreading);
        }
    }
public:
    Flow(SpringWorld &w,JavaRandom &random):world(w),worldRandom(random) {}
    bool spring(P p,int fluid,JavaRandom &rng) {
        if(block(get(p+up))!=1 || block(get(p+down))!=1) return false;
        if(int center=block(get(p));center!=0 && center!=1) return false;
        int stone=0,air=0;
        for(auto dir:searchOrder) {
            int id=block(get(p+dir));
            stone+=id==1;
            air+=id==0;
        }
        if(stone!=3 || air!=1) return false;
        // apr uses flag 2 and places the source before enabling synchronous
        // scheduling. Its first explicit tick always runs, even on an edge.
        set(p,state(fluid),false,false);
        tick(p,fluid,0,rng);
        return true;
    }
};
}

bool generateSpring(SpringWorld &world,detail::JavaRandom &worldRandom,detail::JavaRandom &decorationRandom,
                    SpringPos pos,bool lava) {
    if(!inside(pos)) return false;
    return Flow(world,worldRandom).spring(pos,lava?10:8,decorationRandom);
}

void decorateSprings(SpringWorld &world,detail::JavaRandom &worldRandom,detail::JavaRandom &decorationRandom,
                     int chunkX,int chunkZ) {
    Flow flow(world,worldRandom);
    for(int i=0;i<70;++i) {
        int x=chunkX*16+decorationRandom.integer(16)+8,z=chunkZ*16+decorationRandom.integer(16)+8;
        const bool lava=i>=50;
        int bound=lava?decorationRandom.integer(240)+8:248;
        int y=decorationRandom.integer(decorationRandom.integer(bound)+8);
        const P pos{x,y,z};
        if(inside(pos)) flow.spring(pos,lava?10:8,decorationRandom);
    }
}
}
