#include "biomes.hpp"
#include <algorithm>
#include <bit>

namespace worldgen {
std::vector<int> BiomeLayers::coarseBiomes(int x,int z,int width,int depth) const {
    return sample(coarse,x,z,width,depth);
}
const Biome& biome(int id) {
    // The 1.8.9 ady registry includes a family and climate for transition rules.
    static constexpr auto registry=[] {
        std::array<Biome,256> b{};
        b[0]={"Ocean",Ocean,0,false,-1.0f,0.1f,0.5f,0.5f};
        b[1]={"Plains",Plains,2,false,0.125f,0.05f,0.8f,0.4f};
        b[2]={"Desert",Desert,3,false,0.125f,0.05f,2.0f,0.0f};
        b[3]={"Extreme Hills",Hills,2,false,1.0f,0.5f,0.2f,0.3f};
        b[4]={"Forest",Forest,2,false,0.1f,0.2f,0.7f,0.8f};
        b[5]={"Taiga",Taiga,2,false,0.2f,0.2f,0.25f,0.8f};
        b[6]={"Swampland",Swamp,2,false,-0.2f,0.1f,0.8f,0.9f};
        b[7]={"River",River,2,false,-0.5f,0.0f,0.5f,0.5f};
        b[8]={"Hell",Nether,3,false,0.1f,0.2f,2.0f,0.0f};
        b[9]={"The End",End,2,false,0.1f,0.2f,0.5f,0.5f};
        b[10]={"FrozenOcean",Ocean,0,true,-1.0f,0.1f,0.0f,0.5f};
        b[11]={"FrozenRiver",River,1,true,-0.5f,0.0f,0.0f,0.5f};
        b[12]={"Ice Plains",IcePlains,1,true,0.125f,0.05f,0.0f,0.5f};
        b[13]={"Ice Mountains",IcePlains,1,true,0.45f,0.3f,0.0f,0.5f};
        b[14]={"MushroomIsland",Mushroom,2,false,0.2f,0.3f,0.9f,1.0f};
        b[15]={"MushroomIslandShore",Mushroom,2,false,0.0f,0.025f,0.9f,1.0f};
        b[16]={"Beach",Beach,2,false,0.0f,0.025f,0.8f,0.4f};
        b[17]={"DesertHills",Desert,3,false,0.45f,0.3f,2.0f,0.0f};
        b[18]={"ForestHills",Forest,2,false,0.45f,0.3f,0.7f,0.8f};
        b[19]={"TaigaHills",Taiga,2,false,0.45f,0.3f,0.25f,0.8f};
        b[20]={"Extreme Hills Edge",Hills,2,false,0.8f,0.3f,0.2f,0.3f};
        b[21]={"Jungle",Jungle,2,false,0.1f,0.2f,0.95f,0.9f};
        b[22]={"JungleHills",Jungle,2,false,0.45f,0.3f,0.95f,0.9f};
        b[23]={"JungleEdge",Jungle,2,false,0.1f,0.2f,0.95f,0.8f};
        b[24]={"Deep Ocean",Ocean,0,false,-1.8f,0.1f,0.5f,0.5f};
        b[25]={"Stone Beach",StoneBeach,2,false,0.1f,0.8f,0.2f,0.3f};
        b[26]={"Cold Beach",Beach,1,true,0.0f,0.025f,0.05f,0.3f};
        b[27]={"Birch Forest",Forest,2,false,0.1f,0.2f,0.6f,0.6f};
        b[28]={"Birch Forest Hills",Forest,2,false,0.45f,0.3f,0.6f,0.6f};
        b[29]={"Roofed Forest",Forest,2,false,0.1f,0.2f,0.7f,0.8f};
        b[30]={"Cold Taiga",Taiga,1,true,0.2f,0.2f,-0.5f,0.4f};
        b[31]={"Cold Taiga Hills",Taiga,1,true,0.45f,0.3f,-0.5f,0.4f};
        b[32]={"Mega Taiga",Taiga,2,false,0.2f,0.2f,0.3f,0.8f};
        b[33]={"Mega Taiga Hills",Taiga,2,false,0.45f,0.3f,0.3f,0.8f};
        b[34]={"Extreme Hills+",Hills,2,false,1.0f,0.5f,0.2f,0.3f};
        b[35]={"Savanna",Savanna,3,false,0.125f,0.05f,1.2f,0.0f};
        b[36]={"Savanna Plateau",Savanna,3,false,1.5f,0.025f,1.0f,0.0f};
        b[37]={"Mesa",Mesa,3,false,0.1f,0.2f,2.0f,0.0f};
        b[38]={"Mesa Plateau F",Mesa,3,false,1.5f,0.025f,2.0f,0.0f};
        b[39]={"Mesa Plateau",Mesa,3,false,1.5f,0.025f,2.0f,0.0f};
        b[129]={"Sunflower Plains",Plains,2,false,0.125f,0.05f,0.8f,0.4f};
        b[130]={"Desert M",Desert,3,false,0.225f,0.25f,2.0f,0.0f};
        b[131]={"Extreme Hills M",Hills,2,false,1.0f,0.5f,0.2f,0.3f};
        b[132]={"Flower Forest",Forest,2,false,0.1f,0.4f,0.7f,0.8f};
        b[133]={"Taiga M",Taiga,2,false,0.3f,0.4f,0.25f,0.8f};
        b[134]={"Swampland M",Swamp,2,false,-0.1f,0.3f,0.8f,0.9f};
        b[140]={"Ice Plains Spikes",IcePlains,1,true,0.425f,0.45000002f,0.0f,0.5f};
        b[149]={"Jungle M",Jungle,2,false,0.2f,0.4f,0.95f,0.9f};
        b[151]={"JungleEdge M",Jungle,2,false,0.2f,0.4f,0.95f,0.8f};
        b[155]={"Birch Forest M",Forest,2,false,0.2f,0.4f,0.6f,0.6f};
        b[156]={"Birch Forest Hills M",Forest,2,false,0.55f,0.5f,0.6f,0.6f};
        b[157]={"Roofed Forest M",Forest,2,false,0.2f,0.4f,0.7f,0.8f};
        b[158]={"Cold Taiga M",Taiga,1,true,0.3f,0.4f,-0.5f,0.4f};
        b[160]={"Mega Spruce Taiga",Taiga,2,false,0.2f,0.2f,0.25f,0.8f};
        b[161]={"Redwood Taiga Hills M",Taiga,2,false,0.2f,0.2f,0.25f,0.8f};
        b[162]={"Extreme Hills+ M",Hills,2,false,1.0f,0.5f,0.2f,0.3f};
        b[163]={"Savanna M",Savanna,3,false,0.3625f,1.225f,1.1f,0.0f};
        b[164]={"Savanna Plateau M",Savanna,3,false,1.05f,1.2125001f,1.0f,0.0f};
        b[165]={"Mesa (Bryce)",Mesa,3,false,0.1f,0.2f,2.0f,0.0f};
        b[166]={"Mesa Plateau F M",Mesa,3,false,0.45f,0.3f,2.0f,0.0f};
        b[167]={"Mesa Plateau M",Mesa,3,false,0.45f,0.3f,2.0f,0.0f};
        return b;
    }();
    if(id<0 || id>=int(registry.size()) || registry[id].name.empty()) return registry[Ocean];
    return registry[id];
}

namespace {
bool registered(int id) {return id==Ocean || biome(id).family!=Ocean || id==FrozenOcean || id==DeepOcean;}
bool ocean(int id) {return id==Ocean || id==FrozenOcean || id==DeepOcean;}
bool related(int a,int b) {
    if(a==b) return true;
    if(a==MesaForest || a==MesaPlateau) return b==MesaForest || b==MesaPlateau;
    return registered(a) && registered(b) && biome(a).family==biome(b).family;
}
bool compatible(int a,int b) {
    return related(a,b) || (registered(a) && registered(b) &&
        (biome(a).climate==biome(b).climate || biome(a).climate==2 || biome(b).climate==2));
}
// GenLayer's Java long arithmetic wraps at 64 bits.
constexpr std::uint64_t mix(std::uint64_t n,std::uint64_t add) {
    return n*(n*6364136223846793005ULL+1442695040888963407ULL)+add;
}
struct CellRandom {
    std::uint64_t salt,state;
    CellRandom(std::uint64_t seed,int x,int z):salt(seed),state(mix(mix(mix(mix(seed,x),z),x),z)) {}
    int next(int bound) {
        int n=int((std::bit_cast<std::int64_t>(state)>>24)%bound);
        state=mix(state,salt);
        return n<0?n+bound:n;
    }
    template<std::size_t N> int pick(const int (&items)[N]) {return items[next(N)];}
    int mode(int a,int b,int c,int d,bool fuzzy) {
        if(!fuzzy) {
            if(b==c && c==d) return b;
            if((a==b && (a==c || a==d)) || (a==c && a==d)) return a;
            if((a==b && c!=d) || (a==c && b!=d) || (a==d && b!=c)) return a;
            if((b==c && a!=d) || (b==d && a!=c)) return b;
            if(c==d && a!=b) return c;
        }
        return pick({a,b,c,d});
    }
};
}

int BiomeLayers::add(Op op,int salt,int parent,int second,bool seeded) {
    std::uint64_t base=mix(mix(mix(salt,salt),salt),salt);
    auto seed=seeded?mix(mix(mix(worldSeed,base),base),base):0;
    layers.push_back({op,seed,parent,second});
    return int(layers.size())-1;
}
int BiomeLayers::zoom(int count,int parent,bool seeded) {
    for(int i=0;i<count;++i) parent=add(Op::Zoom,1000+i,parent,-1,seeded);
    return parent;
}
BiomeLayers::BiomeLayers(std::int64_t seed,Preset preset):worldSeed(seed) {
    int land=add(Op::Island,1);
    land=add(Op::Fuzzy,2000,land);
    land=add(Op::AddIsland,1,land);
    land=add(Op::Zoom,2001,land);
    for(int salt:{2,50,70}) land=add(Op::AddIsland,salt,land);
    land=add(Op::RemoveOcean,2,land);
    land=add(Op::Snow,2,land);
    land=add(Op::AddIsland,3,land);
    land=add(Op::CoolWarm,2,land);
    land=add(Op::HeatIce,2,land);
    land=add(Op::Special,3,land);
    land=add(Op::Zoom,2002,land);
    land=add(Op::Zoom,2003,land);
    land=add(Op::AddIsland,4,land);
    land=add(Op::AddMushroom,5,land);
    land=add(Op::DeepenOcean,4,land);
    int climate=add(Op::RiverSeed,100,land);
    int selected=add(Op::Select,200,land);
    selected=add(Op::Edge,1000,zoom(2,selected));
    // asg initializes its primary parent only. The hills zooms stay at seed 0.
    selected=add(Op::Hills,1000,selected,zoom(2,climate,false));
    int rivers=add(Op::River,1,zoom(4,zoom(2,climate)));
    rivers=add(Op::Smooth,1000,rivers);
    selected=add(Op::Rare,1001,selected);
    int size=preset==Preset::LargeBiomes?6:4;
    for(int i=0;i<size;++i) {
        selected=add(Op::Zoom,1000+i,selected);
        if(i==0) selected=add(Op::AddIsland,3,selected);
        if(i==1) selected=add(Op::Shore,1000,selected);
    }
    selected=add(Op::Smooth,1000,selected);
    coarse=add(Op::Mix,100,selected,rivers);
    columns=add(Op::Voronoi,10,coarse);
}

std::vector<int> BiomeLayers::sample(int index,int x,int z,int w,int h) const {
    const auto [op,seed,parent,second]=layers[index];
    std::vector<int> out(w*h);
    auto save=[&](int u,int v,int value){out[u+v*w]=value;};
    if(op==Op::Island) {
        for(int v=0;v<h;++v) for(int u=0;u<w;++u)
            save(u,v,(x+u==0 && z+v==0) || CellRandom(seed,x+u,z+v).next(10)==0);
        return out;
    }
    if(op==Op::Fuzzy || op==Op::Zoom || op==Op::Voronoi) {
        bool vor=op==Op::Voronoi;
        int shift=vor?2:1, step=1<<shift, mask=step-1;
        if(vor) {x-=2; z-=2;}
        int px=x>>shift,pz=z>>shift, pw=(w>>shift)+2, ph=(h>>shift)+2;
        auto in=sample(parent,px,pz,pw,ph);
        for(int v=0;v<ph-1;++v) for(int u=0;u<pw-1;++u) {
            int nw=in[u+v*pw], ne=in[u+1+v*pw], sw=in[u+(v+1)*pw], se=in[u+1+(v+1)*pw];
            int wx=(px+u)*step,wz=(pz+v)*step;
            int ox=u*step-(x&mask), oz=v*step-(z&mask);
            if(!vor) {
                CellRandom r(seed,wx,wz);
                int south=r.pick({nw,sw}), east=r.pick({nw,ne});
                int tile[2][2]={{nw,east},{south,r.mode(nw,ne,sw,se,op==Op::Fuzzy)}};
                for(int j=0;j<2;++j) for(int i=0;i<2;++i)
                    if(ox+i>=0 && ox+i<w && oz+j>=0 && oz+j<h) save(ox+i,oz+j,tile[j][i]);
            } else {
                double vx[4],vz[4];
                for(int i=0;i<4;++i) {
                    CellRandom r(seed,wx+(i&1)*4,wz+(i>>1)*4);
                    vx[i]=(r.next(1024)/1024.0-0.5)*3.6+(i&1)*4;
                    vz[i]=(r.next(1024)/1024.0-0.5)*3.6+(i>>1)*4;
                }
                for(int j=0;j<4;++j) for(int i=0;i<4;++i) {
                    if(ox+i<0 || ox+i>=w || oz+j<0 || oz+j>=h) continue;
                    double d[4];
                    for(int k=0;k<4;++k) d[k]=(j-vz[k])*(j-vz[k])+(i-vx[k])*(i-vx[k]);
                    int id=(d[0]<d[1] && d[0]<d[2] && d[0]<d[3])?nw:
                        (d[1]<d[0] && d[1]<d[2] && d[1]<d[3])?ne:
                        (d[2]<d[0] && d[2]<d[1] && d[2]<d[3])?sw:se;
                    save(ox+i,oz+j,id);
                }
            }
        }
        return out;
    }

    bool pad=op!=Op::Special && op!=Op::RiverSeed && op!=Op::Select && op!=Op::Mix;
    int stride=w+2*int(pad);
    auto in=sample(parent,x-pad,z-pad,stride,h+2*int(pad));
    auto other=second<0?std::vector<int>{}:sample(second,x-pad,z-pad,stride,h+2*int(pad));
    for(int v=0;v<h;++v) for(int u=0;u<w;++u) {
        int center=u+pad+(v+pad)*stride, id=in[center];
        int n=0,e=0,s=0,a=0;
        if(pad) {n=in[center-stride]; e=in[center+1]; s=in[center+stride]; a=in[center-1];}
        auto any=[&](auto pred){return pred(n)||pred(e)||pred(a)||pred(s);};
        auto has=[&](int value){return any([&](int i){return i==value;});};
        CellRandom r(seed,x+u,z+v);
        switch(op) {
        case Op::AddIsland:
        case Op::AddMushroom: {
            int diagonal[]={in[center-stride-1],in[center-stride+1],in[center+stride-1],in[center+stride+1]};
            int water=int(std::count(std::begin(diagonal),std::end(diagonal),0));
            if(op==Op::AddMushroom) {
                if(id==0 && water==4 && r.next(100)==0) id=Mushroom;
            } else if(id>0 && water && r.next(5)==0) {
                if(id!=4) id=0;
            } else if(id==0 && water<4) {
                int selected=1,count=1;
                for(int cell:diagonal) if(cell && r.next(count++)==0) selected=cell;
                if(r.next(3)==0 || selected==4) id=selected;
            }
            break;
        }
        case Op::RemoveOcean:
            if(id==0 && n==0 && e==0 && s==0 && a==0 && r.next(2)==0) id=1;
            break;
        case Op::Snow:
            if(id!=0) {int roll=r.next(6); id=roll==0?4:roll==1?3:1;}
            break;
        case Op::CoolWarm: if(id==1 && (has(3)||has(4))) id=2; break;
        case Op::HeatIce: if(id==4 && (has(1)||has(2))) id=3; break;
        case Op::Special: if(id!=0 && r.next(13)==0) id|=(1+r.next(15))<<8; break;
        case Op::DeepenOcean: if(id==0 && n==0 && e==0 && s==0 && a==0) id=DeepOcean; break;
        case Op::Select: {
            bool special=(id&3840)!=0;
            id&=~3840;
            if(ocean(id) || id==Mushroom) break;
            switch(id) {
            case 1: id=special?(r.next(3)==0?MesaPlateau:MesaForest):r.pick({Desert,Desert,Desert,Savanna,Savanna,Plains}); break;
            case 2: id=special?int(Jungle):r.pick({Forest,Roofed,Hills,Plains,Birch,Swamp}); break;
            case 3: id=special?int(MegaTaiga):r.pick({Forest,Hills,Taiga,Plains}); break;
            case 4: id=r.pick({IcePlains,IcePlains,IcePlains,ColdTaiga}); break;
            default: id=Mushroom; break;
            }
            break;
        }
        case Op::Edge:
            if(related(id,Hills)) {if(any([](int i){return !compatible(i,Hills);})) id=HillsEdge;}
            else if(id==MesaForest || id==MesaPlateau || id==MegaTaiga) {
                int from=id;
                if(any([&](int i){return !related(i,from);})) id=from==MegaTaiga?Taiga:Mesa;
            } else if(id==Desert && has(IcePlains)) id=HillsPlus;
            else if(id==Swamp) {
                if(has(Desert)||has(ColdTaiga)||has(IcePlains)) id=Plains;
                else if(has(Jungle)) id=JungleEdge;
            }
            break;
        case Op::RiverSeed: id=id>0?r.next(299999)+2:0; break;
        case Op::Hills: {
            int rv=other[center];
            bool mutation=(rv-2)%29==0;
            if(id!=Ocean && rv>=2 && (rv-2)%29==1 && id<128) {
                if(registered(id+128)) id+=128;
                break;
            }
            if(r.next(3)!=0 && !mutation) break;
            int hill=id;
            switch(id) {
            case Desert: hill=DesertHills; break; case Forest: hill=ForestHills; break;
            case Birch: hill=BirchHills; break; case Roofed: hill=Plains; break;
            case Taiga: hill=TaigaHills; break; case MegaTaiga: hill=MegaTaigaHills; break;
            case ColdTaiga: hill=ColdTaigaHills; break; case Plains: hill=r.next(3)==0?ForestHills:Forest; break;
            case IcePlains: hill=IceMountains; break; case Jungle: hill=JungleHills; break;
            case Ocean: hill=DeepOcean; break; case Hills: hill=HillsPlus; break;
            case Savanna: hill=SavannaPlateau; break;
            default:
                if(related(id,MesaForest)) hill=Mesa;
                else if(id==DeepOcean && r.next(3)==0) hill=r.next(2)==0?Plains:Forest;
            }
            if(hill!=id && mutation) hill=registered(hill+128)?hill+128:id;
            if(hill!=id && int(related(n,id))+related(e,id)+related(a,id)+related(s,id)>=3) id=hill;
            break;
        }
        case Op::Rare: if(r.next(57)==0 && id==Plains) id+=128; break;
        case Op::Shore:
            if(id==Mushroom) {if(has(Ocean)) id=MushroomShore;}
            else if(biome(id).family==Jungle) {
                if(any([](int i){return !(biome(i).family==Jungle || i==Forest || i==Taiga || ocean(i));}))
                    id=JungleEdge;
                else if(any(ocean)) id=Beach;
            } else if(id==Hills || id==HillsPlus || id==HillsEdge) {
                if(any(ocean)) id=StoneBeach;
            } else if(biome(id).snowy) {
                if(!ocean(id) && any(ocean)) id=ColdBeach;
            } else if(id==Mesa || id==MesaForest) {
                if(!any(ocean) && any([](int i){return biome(i).family!=Mesa;})) id=Desert;
            } else if(id!=Ocean && id!=DeepOcean && id!=River && id!=Swamp && any(ocean)) id=Beach;
            break;
        case Op::River: {
            auto flag=[](int i){return i>=2?2+(i&1):i;};
            int value=flag(id);
            id=any([&](int i){return flag(i)!=value;})?int(River):-1;
            break;
        }
        case Op::Smooth:
            if(a==e && n==s) id=r.pick({a,n});
            else if(a==e) id=a;
            else if(n==s) id=n;
            break;
        case Op::Mix:
            if(id!=Ocean && id!=DeepOcean && other[center]==River)
                id=id==IcePlains?FrozenRiver:id==Mushroom || id==MushroomShore?MushroomShore:River;
            break;
        default: break;
        }
        save(u,v,id);
    }
    return out;
}
std::vector<int> BiomeLayers::densityBiomes(int x,int z) const {return sample(coarse,x*4-2,z*4-2,10,10);}
std::vector<int> BiomeLayers::columnBiomes(int x,int z) const {return sample(columns,x*16,z*16,16,16);}
}
