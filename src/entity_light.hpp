#pragma once
#include "vanilla_light.hpp"
#include "world.hpp"

// A local query over loaded blocks. Store vertical sky profiles only for
// this pass, so a later block edit never leaves a stale light value behind.
// This supplies gameplay checks without waiting for a chunk's render mesh.
class EntityLight {
    const World &world;
    struct Column {
        int height;
        std::array<std::uint8_t,256> sky{};
    };
    std::map<Chunk,Column> columns;

    int directSky(Cell p) {
        auto [it,fresh]=columns.try_emplace({p[0],p[2]});
        auto &column=it->second;
        if(fresh) {
            column.height=world.cachedHeightBound({p[0]>>4,p[2]>>4});
            int light=15;
            for(int y=column.height-1;y>=0 && light;--y) {
                const int opacity=VanillaLight::opacity(world.get({p[0],y,p[2]}));
                light=std::max(0,light-(light==15?opacity:std::max(1,opacity)));
                column.sky[y]=std::uint8_t(light);
            }
        }
        return p[1]>=column.height?15:column.sky[p[1]];
    }
public:
    explicit EntityLight(const World &world):world(world) {}
    bool seesSky(Cell p) {
        return World::inside(p) && world.cached({p[0]>>4,p[2]>>4}) && directSky(p)==15;
    }

    // adm.k / amy.a: use unattenuated time-of-day sky light combined with
    // block light. Propagate laterally in order of remaining light budget.
    // The caller supplies a threshold; light below it cannot change the result.
    bool atLeast(Cell start,int threshold,int skyReduction=0,bool includeBlock=true,bool sky=true) {
        if(!World::inside(start) || !world.cached({start[0]>>4,start[2]>>4}) || threshold>15) return false;
        if(threshold<=0) return true;
        if(sky && directSky(start)>=threshold+skyReduction) return true;
        if(includeBlock && VanillaLight::emission(world.get(start))>=threshold) return true;
        if(includeBlock) {
            const int reach=15-threshold;
            includeBlock=false;
            for(int x=(start[0]-reach)>>4;x<=(start[0]+reach)>>4;++x)
                for(int z=(start[2]-reach)>>4;z<=(start[2]+reach)>>4;++z)
                    includeBlock|=world.cachedMayEmit({x,z});
        }
        if(!sky && !includeBlock) return false;
        const int maximumCost=15-threshold-(includeBlock?0:skyReduction);
        if(maximumCost<1) return false;
        std::array<std::vector<Cell>,15> queue;
        std::map<Cell,int> cost;
        queue[0].push_back(start);
        cost.emplace(start,0);
        for(int i=0;i<=maximumCost;++i) for(const Cell cell:queue[i]) {
            if(cost.find(cell)->second!=i) continue;
            Block block=world.get(cell);
            int emission=VanillaLight::emission(block);
            if((sky && directSky(cell)>=threshold+i+skyReduction) ||
               (includeBlock && emission>=threshold+i)) return true;
            int opacity=VanillaLight::opacity(block);
            if(emission && opacity==15) opacity=1; // adm.a(cj,ads): luminous opaque block
            const int next=i+std::max(1,opacity);
            if(next>maximumCost) continue;
            for(int axis=0;axis<3;++axis) for(int step:{-1,1}) {
                Cell adjacent=cell;
                adjacent[axis]+=step;
                if(!World::inside(adjacent) || !world.cached({adjacent[0]>>4,adjacent[2]>>4})) continue;
                auto [it,added]=cost.try_emplace(adjacent,next);
                if(!added && it->second<=next) continue;
                it->second=next;
                queue[next].push_back(adjacent);
            }
        }
        return false;
    }
    bool blockAtLeast(Cell p,int threshold) {return atLeast(p,threshold,0,true,false);}
    int level(Cell p,int skyReduction=0) {
        int lo=0,hi=16;
        while(hi-lo>1) {
            const int middle=(lo+hi)/2;
            if(atLeast(p,middle,skyReduction)) lo=middle;
            else hi=middle;
        }
        return lo;
    }
    int skyLevel(Cell p) {
        int lo=0,hi=16;
        while(hi-lo>1) {
            const int middle=(lo+hi)/2;
            if(atLeast(p,middle,0,false,true)) lo=middle;
            else hi=middle;
        }
        return lo;
    }
};
