#pragma once
#include "world.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

using Vec=std::array<double,3>;

// Vineflower 1.8.9 aug.a/b/c(aug,double), aug.b(aug).
struct Box {
    Vec lo,hi;
    static Box player(Vec feet,double radius=.3f) {
        auto [x,y,z]=feet;
        return {{x-radius,y,z-radius},{x+radius,y+1.8f,z+radius}};
    }
    static Box cube(Vec p) {return {p,{p[0]+1,p[1]+1,p[2]+1}};}
    static Box block(Cell c,int id) {
        auto [lo,hi]=Item::bounds(id);
        if(id==Item::Cactus) hi[1]-=1/16.; // afo's collision box; selection reaches the top.
        for(int i=0;i<3;++i) {lo[i]+=c[i];hi[i]+=c[i];}
        return {lo,hi};
    }
    bool overlap(const Box &b,int except=-1) const {
        for(int i=0;i<3;i++)
            if(i!=except && (b.hi[i]<=lo[i] || b.lo[i]>=hi[i])) return false;
        return true;
    }
    double clip(const Box &body,int axis,double d) const {
        if(!overlap(body,axis)) return d;
        if(d>0 && body.hi[axis]<=lo[axis]) return std::min(d,lo[axis]-body.hi[axis]);
        if(d<0 && body.lo[axis]>=hi[axis]) return std::max(d,hi[axis]-body.lo[axis]);
        return d;
    }
    Box shifted(Vec v) const {
        Box result=*this;
        for(int i=0;i<3;i++) {result.lo[i]+=v[i]; result.hi[i]+=v[i];}
        return result;
    }
};

inline float trig(float radians,bool cosine=false) {
    static const auto table=[] {
        std::array<float,65536> a{};
        for(int i=0;i<65536;++i) a[i]=std::sin(i*std::numbers::pi*2/65536);
        return a;
    }();
    float scaled=radians*10430.378f;
    return table[int(scaled+(cosine?16384.f:0.f))&65535];
}

struct Motion {
    enum class Medium {Air,Water,Lava};
    Box body=Box::player({48.5,4,48.5});
    Vec velocity{};
    bool grounded=true,blocked=false;
    int jumpDelay=0;
    Vec feet() const {
        return {(body.lo[0]+body.hi[0])/2,body.lo[1],(body.lo[2]+body.hi[2])/2};
    }
    template<class Lookup> static void obstacles(Box box,Vec delta,Lookup get,auto visit) {
        Cell low,high;
        for(int k=0;k<3;k++) {
            low[k]=std::floor(box.lo[k]+std::min(0.,delta[k]));
            high[k]=std::floor(box.hi[k]+std::max(0.,delta[k]));
        }
        for(int x=low[0];x<=high[0];x++)
            for(int z=low[2];z<=high[2];z++)
                for(int y=low[1]-1;y<=high[1];y++) {
                    Cell c{x,y,z};
                    auto id=get(c);
                    if(!id || (y<low[1] && id!=Item::OakFence)) continue;
                    auto add=[&](Item::Bounds shape) {
                        for(int i=0;i<3;++i) {shape.lo[i]+=c[i];shape.hi[i]+=c[i];}
                        visit(Box{shape.lo,shape.hi});
                    };
                    if(Item::stairs(id)) stairBoxes(c,id,get,add);
                    else if(Item::snowLayer(id)) {
                        if(id!=Item::SnowLayer1) add(Item::bounds(id-1));
                    } else if(id==Item::SandstoneSlab) add(Item::bounds(id));
                    else if(id==Item::OakFence) {
                        auto bounds=fenceBounds(c,get,1.5);
                        add({{bounds.lo[0],0,6/16.},{bounds.hi[0],1.5,10/16.}});
                        if(bounds.lo[2]<6/16. || bounds.hi[2]>10/16.)
                            add({{6/16.,0,bounds.lo[2]},{10/16.,1.5,bounds.hi[2]}});
                    } else if(id==Item::Cauldron) {
                        add({{0,0,0},{1,5/16.,1}});
                        add({{0,0,0},{2/16.,1,1}});add({{14/16.,0,0},{1,1,1}});
                        add({{0,0,0},{1,1,2/16.}});add({{0,0,14/16.},{1,1,1}});
                    } else visit(Box::block(c,id));
                }
    }

    // pk.d(DDD): full-cube branch, no fluids, web or partial step shapes.
    template<class Lookup> void move(Lookup get,bool sneak) {
        auto delta=velocity;
        auto &[x,y,z]=delta;
        if(grounded && sneak) {
            auto unsupported=[&](double dx,double dz) {
                Box below=body.shifted({dx,-1,dz});
                bool empty=true;
                obstacles(below,{},get,[&](Box b){if(b.overlap(below)) empty=false;});
                return empty;
            };
            auto reduce=[](double v){return std::abs(v)<.05?0.:v-std::copysign(.05,v);};
            while(x && unsupported(x,0)) x=reduce(x);
            while(z && unsupported(0,z)) z=reduce(z);
            while(x && z && unsupported(x,z)) {x=reduce(x);z=reduce(z);}
        }
        std::vector<Box> solids;
        obstacles(body,delta,get,[&](Box b){solids.push_back(b);});
        grounded=false;
        blocked=false;
        for(int k:{1,0,2}) {
            double requested=delta[k];
            for(auto &b:solids) delta[k]=b.clip(body,k,delta[k]);
            body.lo[k]+=delta[k];
            body.hi[k]+=delta[k];
            if(requested!=delta[k]) {
                if(k==1 && requested<0) grounded=true;
                if(k!=1) blocked=true;
                velocity[k]=0;
            }
        }
    }
    // pr.bF(), pr.g(FF), pk.a(FFF), wn.bF field. Input is left/forward.
    template<class Lookup> void tick(Lookup get,float left,float forward,float yaw,
                                      bool jump,bool sprint,bool sneak,Medium medium=Medium::Air,float slipperiness=.6f,
                                      bool climbing=false,float groundSpeed=-1.f) {
        for(double &v:velocity) if(std::abs(v)<.005) v=0;
        if(jumpDelay>0) --jumpDelay;
        if(!jump) jumpDelay=0;
        float angle=yaw*std::numbers::pi_v<float>/180.f;
        bool swimming=medium!=Medium::Air;
        if(jump && swimming) velocity[1]+=.04f;
        else if(jump && grounded && !jumpDelay) {
            velocity[1]=.42f;
            if(sprint) {
                velocity[0]-=trig(yaw*.017453292f)*.2f;
                velocity[2]+=trig(yaw*.017453292f,true)*.2f;
            }
            jumpDelay=10;
        }
        if(sneak) {left*=.3f;forward*=.3f;}
        left*=.98f;
        forward*=.98f;
        float drag=grounded?slipperiness*.91f:.91f;
        float accel=swimming?.02f:grounded?(groundSpeed>=0?groundSpeed:sprint?.13f:.1f)*(.16277136f/(drag*drag*drag))
                            :(sprint?.026f:.02f);
        float norm=left*left+forward*forward;
        if(norm>=1.e-4f) {
            float factor=accel/std::max(1.f,std::sqrt(norm));
            left*=factor;
            forward*=factor;
            float s=trig(angle),c=trig(angle,true);
            velocity[0]+=left*c-forward*s;
            velocity[2]+=forward*c+left*s;
        }
        if(swimming) {
            double startY=feet()[1];
            move(get,false);
            float damping=medium==Medium::Water?.8f:.5f;
            velocity[0]*=damping;
            velocity[1]=velocity[1]*damping-.02;
            velocity[2]*=damping;
            if(blocked) {
                auto candidate=body.shifted({velocity[0],velocity[1]+.6f-feet()[1]+startY,velocity[2]});
                bool clear=true;
                obstacles(candidate,{},get,[&](Box b){if(b.overlap(candidate)) clear=false;});
                if(clear) velocity[1]=.3f;
            }
            return;
        }
        if(climbing) {
            for(int axis:{0,2}) velocity[axis]=std::clamp(velocity[axis],-double(.15f),double(.15f));
            velocity[1]=std::max(velocity[1],-.15);
        }
        move(get,sneak);
        if(climbing && blocked) velocity[1]=.2; // pr.g: still against the wall after movement
        velocity[1]=(velocity[1]-.08)*.98f;
        velocity[0]*=drag;
        velocity[2]*=drag;
    }
};
