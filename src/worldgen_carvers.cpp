#include "worldgen.hpp"
#include <numbers>

namespace worldgen {
namespace {
using detail::JavaRandom;
using detail::wave;
constexpr int range=8;
constexpr float pi=std::numbers::pi_v<float>;
constexpr int blockId(State value) {return value&4095;}
bool water(State value) {return blockId(value)==8 || blockId(value)==9;}
bool excavate(State block,State above,bool ravine) {
    switch(blockId(block)) {
    case 1:case 2:case 3:return true;
    case 24:case 78:case 110:case 159:case 172:case 179:return !ravine;
    case 12:case 13:return !ravine && !water(above);
    default:return false;
    }
}
struct CarveChunk {
    int originX,originZ;
    Primer &chunk;
    const std::vector<int> &columns;
    const SurfaceTops &tops;

    bool carveStep(double x,double y,double z,double radius,double height,const float *ravine) const {
        const double cx=originX+8,cz=originZ+8;
        if(x<cx-16-radius*2 || x>cx+16+radius*2 || z<cz-16-radius*2 || z>cz+16+radius*2)
            return false;
        auto floor=[](double v){return int(std::floor(v));};
        int x0=std::max(0,floor(x-radius)-originX-1),x1=std::min(16,floor(x+radius)-originX+1);
        int y0=std::max(1,floor(y-height)-1),y1=std::min(248,floor(y+height)+1);
        int z0=std::max(0,floor(z-radius)-originZ-1),z1=std::min(16,floor(z+radius)-originZ+1);
        if(y1+1<y0-1) return true; // No positions in the vanilla water scan.
        for(int i=x0;i<x1;++i) for(int k=z0;k<z1;++k) {
            int top=y1+1,bottom=y0-1;
            if(water(chunk.at(i,top,k)) || water(chunk.at(i,bottom,k))) return false;
            if(i==x0 || i==x1-1 || k==z0 || k==z1-1)
                for(int j=top-1;j>bottom;--j) if(water(chunk.at(i,j,k))) return false;
        }
        for(int i=x0;i<x1;++i) for(int k=z0;k<z1;++k) {
            double dx=(i+originX+.5-x)/radius,dz=(k+originZ+.5-z)/radius;
            double r2=dx*dx+dz*dz;
            if(r2>=1) continue;
            bool exposed=false;
            for(int j=y1;j>y0;--j) {
                double dy=(j-1+.5-y)/height;
                if(ravine ? r2*ravine[j-1]+dy*dy/6>=1 : dy<=-.7 || dx*dx+dy*dy+dz*dz>=1) continue;
                auto &block=chunk.at(i,j,k);
                auto &above=chunk.at(i,j+1,k);
                exposed=exposed || blockId(block)==2 || (!ravine && blockId(block)==110);
                if(!excavate(block,above,ravine)) continue;
                if(j-1<10) block=state(ravine?10:11);
                else {
                    block=state(0);
                    if(!ravine && blockId(above)==12) above=state(above==state(12,1)?179:24);
                    auto &under=chunk.at(i,j-1,k);
                    if(exposed && blockId(under)==3) {
                        State cover=tops[columns[i+k*16]];
                        under=ravine?cover:state(blockId(cover));
                    }
                }
            }
        }
        return true;
    }

    // anx and anr share the same path bounds. Their random draws, curve
    // damping, and the voxel mask differ, so neither derives from the other.
    void tunnel(std::uint64_t seed,double x,double y,double z,float size,float yaw,float pitch,
                int step,int length,double vertical,bool ravine) const {
        JavaRandom path(seed);
        if(length<=0) length=(range-1)*16-path.integer((range-1)*4);
        const bool room=step==-1;
        if(room) step=length/2;
        int split=-1;
        bool gentle=false;
        std::array<float,256> heights;
        if(ravine) {
            float factor=1;
            for(int j=0;j<256;++j) {
                if(j==0 || path.integer(3)==0) {
                    float a=path.unitFloat(),b=path.unitFloat();
                    factor=1.f+a*b;
                }
                heights[j]=factor*factor;
            }
        } else {
            split=path.integer(length/2)+length/4;
            gentle=path.integer(6)==0;
        }
        float yawDrift=0,pitchDrift=0;
        for(;step<length;++step) {
            double radius=1.5+wave(step*pi/length)*size,height=radius*vertical;
            if(ravine) {
                radius*=path.unitFloat()*.25+.75;
                height*=path.unitFloat()*.25+.75;
            }
            float advance=wave(pitch,true);
            x+=wave(yaw,true)*advance;
            y+=wave(pitch);
            z+=wave(yaw)*advance;
            pitch*=gentle?.92f:.7f;
            pitch+=pitchDrift*(ravine?.05f:.1f);
            yaw+=yawDrift*(ravine?.05f:.1f);
            pitchDrift*=ravine?.8f:.9f;
            yawDrift*=ravine?.5f:.75f;
            auto variation=[&](float scale) {
                float a=path.unitFloat(),b=path.unitFloat(),c=path.unitFloat();
                return (a-b)*c*scale;
            };
            pitchDrift+=variation(2);
            yawDrift+=variation(4);
            if(!room && step==split && size>1) {
                for(int dir:{-1,1}) {
                    auto branch=path.longBits();
                    float width=path.unitFloat()*.5f+.5f;
                    tunnel(branch,x,y,z,width,yaw+dir*(pi/2),pitch/3,step,length,1,false);
                }
                return;
            }
            if(!room && path.integer(4)==0) continue;
            double dx=x-(originX+8),dz=z-(originZ+8),stepsLeft=length-step,reach=size+2.f+16.f;
            if(dx*dx+dz*dz-stepsLeft*stepsLeft>reach*reach) return;
            if(carveStep(x,y,z,radius,height,ravine?heights.data():nullptr) && room) return;
        }
    }

    void sources(JavaRandom &random,int x,int z,Carver kind) const {
        const bool ravine=kind==Carver::Ravines;
        int count;
        if(ravine) count=random.integer(50)==0?1:0;
        else {
            count=random.integer(random.integer(random.integer(15)+1)+1);
            if(random.integer(7)!=0) count=0;
        }
        for(int i=0;i<count;++i) {
            double px=x*16+random.integer(16);
            double py=ravine?random.integer(random.integer(40)+8)+20:random.integer(random.integer(120)+8);
            double pz=z*16+random.integer(16);
            int forks=1;
            if(!ravine && random.integer(4)==0) {
                auto seed=random.longBits();
                float width=1.f+random.unitFloat()*6.f;
                tunnel(seed,px,py,pz,width,0,0,-1,-1,.5,false);
                forks+=random.integer(4);
            }
            for(int fork=0;fork<forks;++fork) {
                float yaw=random.unitFloat()*pi*2.f,pitch=(random.unitFloat()-.5f)*2.f/8.f;
                float a=random.unitFloat(),b=random.unitFloat();
                float size=a*2.f+b;
                if(ravine) size*=2.f;
                else if(random.integer(10)==0) {
                    float factor=random.unitFloat(),extra=random.unitFloat();
                    size*=factor*extra*3.f+1.f;
                }
                tunnel(random.longBits(),px,py,pz,size,yaw,pitch,0,0,ravine?3.:1.,ravine);
            }
        }
    }
};
}

void Overworld::carve(Carver kind,int chunkX,int chunkZ,Primer &chunk,const std::vector<int> &columns,
                      const SurfaceTops &tops) const {
    CarveChunk target{chunkX*16,chunkZ*16,chunk,columns,tops};
    JavaRandom world(seedBits);
    auto sx=world.longBits(),sz=world.longBits();
    for(int x=chunkX-range;x<=chunkX+range;++x) for(int z=chunkZ-range;z<=chunkZ+range;++z) {
        JavaRandom source((x*sx)^(z*sz)^seedBits);
        target.sources(source,x,z,kind);
    }
}
}
