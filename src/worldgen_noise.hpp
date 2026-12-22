#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <numbers>
#include <span>

namespace worldgen::detail {
// ns.a(float) / ns.b(float) use the same 16-bit lookup table.
inline float wave(float angle,bool cosine=false) {
    static const auto table=[] {
        std::array<float,65536> values;
        for(unsigned i=0;i<values.size();++i)
            values[i]=float(std::sin(i*std::numbers::pi*2/65536));
        return values;
    }();
    return table[int(angle*10430.378f+(cosine?16384.f:0.f))&65535];
}

// The terrain generators draw from the same seeded stream as java.util.Random.
class JavaRandom {
    static constexpr std::uint64_t multiplier=25214903917ULL,mask=(1ULL<<48)-1;
    std::uint64_t state;
    double spareGaussian=0;
    bool hasGaussian=false;
    std::uint32_t bits(int n) {
        state=(state*multiplier+11)&mask;
        return std::uint32_t(state>>(48-n));
    }
public:
    explicit JavaRandom(std::uint64_t seed):state((seed^multiplier)&mask) {}
    std::uint64_t rawState() const {return state;}
    void restoreRawState(std::uint64_t value) {state=value&mask;hasGaussian=false;}
    void discardInt() {bits(32);}
    bool boolean() {return bits(1)!=0;}
    float unitFloat() {return bits(24)*0x1p-24f;}
    std::uint64_t longBits() {
        auto hi=bits(32);
        auto lo=std::bit_cast<std::int32_t>(bits(32));
        return (std::uint64_t(hi)<<32)+lo;
    }
    int integer(int bound) {
        if((bound&(bound-1))==0) return int((std::uint64_t(bound)*bits(31))>>31);
        std::uint32_t draw,value;
        do {draw=bits(31);value=draw%bound;} while(draw-value+unsigned(bound-1)>=1U<<31);
        return int(value);
    }
    double unit() {
        auto hi=bits(26);
        auto lo=bits(27);
        return ((std::uint64_t(hi)<<27)|lo)*0x1p-53;
    }
    double gaussian() {
        if(hasGaussian) {hasGaussian=false;return spareGaussian;}
        double x,y,r;
        do {x=2*unit()-1;y=2*unit()-1;r=x*x+y*y;} while(r>=1 || r==0);
        const double scale=std::sqrt(-2*std::log(r)/r);
        spareGaussian=y*scale;hasGaussian=true;
        return x*scale;
    }
};

struct Permutation {
    double ox=0,oy=0,oz=0;
    std::array<int,512> p{};
    void initialize(JavaRandom &random) {
        ox=random.unit()*256;oy=random.unit()*256;oz=random.unit()*256;
        std::iota(p.begin(),p.begin()+256,0);
        for(int i=0;i<256;++i) {
            std::swap(p[i],p[i+random.integer(256-i)]);
            p[i+256]=p[i];
        }
    }
};

// arb / arc. Interpolation order and the cached Y gradients affect the
// generated terrain, including the apparently redundant hashes in 2D.
struct Perlin : Permutation {
    static constexpr int gx[]={1,-1,1,-1,1,-1,1,-1,0,0,0,0,1,0,-1,0};
    static constexpr int gy[]={1,1,-1,-1,0,0,0,0,1,-1,1,-1,1,-1,1,-1};
    static constexpr int gz[]={0,0,0,0,1,1,-1,-1,1,1,-1,-1,0,1,0,-1};
    static double gradient(int hash,double x,double y,double z) {
        int i=hash&15;
        return gx[i]*x+gy[i]*y+gz[i]*z;
    }
    static double fade(double t) {return t*t*t*(t*(t*6-15)+10);}
    static double mix(double t,double a,double b) {return a+t*(b-a);}
    static int fractional(double &n) {
        int i=int(std::floor(n));
        n-=i;
        return i&255;
    }
    void add(std::span<double> out,double x0,double z0,int ny,double sx,double sy,double sz,double octave) const {
        const double strength=1/octave;
        for(int x=0,index=0;x<5;++x) {
            double fx=x0+x*sx+ox;
            int ix=fractional(fx);
            double tx=fade(fx);
            for(int z=0;z<5;++z) {
                double fz=z0+z*sz+oz;
                int iz=fractional(fz);
                double tz=fade(fz);
                if(ny==1) {
                    int a=p[p[ix]]+iz,b=p[p[ix+1]]+iz;
                    auto z0=mix(tx,gradient(p[a],fx,0,fz),gradient(p[b],fx-1,0,fz));
                    auto z1=mix(tx,gradient(p[a+1],fx,0,fz-1),gradient(p[b+1],fx-1,0,fz-1));
                    out[index++]+=mix(tz,z0,z1)*strength;
                    continue;
                }
                int previousY=-1;
                double x00=0,x01=0,x10=0,x11=0;
                for(int y=0;y<ny;++y) {
                    double fy=y*sy+oy;
                    int iy=fractional(fy);
                    if(iy!=previousY) {
                        previousY=iy;
                        int a=p[ix]+iy,b=p[ix+1]+iy;
                        int a0=p[a]+iz,a1=p[a+1]+iz,b0=p[b]+iz,b1=p[b+1]+iz;
                        x00=mix(tx,gradient(p[a0],fx,fy,fz),gradient(p[b0],fx-1,fy,fz));
                        x10=mix(tx,gradient(p[a1],fx,fy-1,fz),gradient(p[b1],fx-1,fy-1,fz));
                        x01=mix(tx,gradient(p[a0+1],fx,fy,fz-1),gradient(p[b0+1],fx-1,fy,fz-1));
                        x11=mix(tx,gradient(p[a1+1],fx,fy-1,fz-1),gradient(p[b1+1],fx-1,fy-1,fz-1));
                    }
                    double ty=fade(fy);
                    out[index++]+=mix(tz,mix(ty,x00,x10),mix(ty,x01,x11))*strength;
                }
            }
        }
    }
};

template<std::size_t N,class Noise=Perlin> struct Octaves {
    std::array<Noise,N> layers;
    void initialize(JavaRandom &random) {for(auto &layer:layers) layer.initialize(random);}
};

inline double wrapCoordinate(double n) {
    auto whole=std::int64_t(std::floor(n));
    return (n-double(whole))+double(whole%16777216);
}

template<int Height,std::size_t N>
std::array<double,25*Height> perlin(const Octaves<N> &noise,int x,int z,double sx,double sy,double sz) {
    std::array<double,25*Height> out{};
    double octave=1;
    for(const auto &layer:noise.layers) {
        layer.add(out,wrapCoordinate(x*octave*sx),wrapCoordinate(z*octave*sz),
                  Height,sx*octave,sy*octave,sz*octave,octave);
        octave*=.5;
    }
    return out;
}

// arg / ard use the same permutation setup as arb, but skew a 2D grid
// into triangles. Scalar samples do not include the randomized offsets.
struct Simplex : Permutation {
    double sample(double x,double z) const {
        static constexpr double sqrt3=1.7320508075688772935;
        constexpr double skew=.5*(sqrt3-1),unskew=(3-sqrt3)/6;
        auto floor=[](double v){return v>0?int(v):int(v)-1;};
        double s=(x+z)*skew;
        int ix=floor(x+s),iz=floor(z+s);
        double base=(ix+iz)*unskew;
        double u=x-(ix-base),v=z-(iz-base);
        int bx=u>v,bz=1-bx;
        ix&=255;iz&=255;
        auto corner=[&](int a,int b,double dx,double dz) {
            static constexpr int gx[]={1,-1,1,-1,1,-1,1,-1,0,0,0,0};
            static constexpr int gz[]={1,1,-1,-1,0,0,0,0,1,-1,1,-1};
            double reach=.5-dx*dx-dz*dz;
            if(reach<0) return 0.;
            int grad=p[ix+a+p[iz+b]]%12;
            reach*=reach;
            return reach*reach*(gx[grad]*dx+gz[grad]*dz);
        };
        return 70*(corner(0,0,u,v)+corner(bx,bz,u-bx+unskew,v-bz+unskew)+
                   corner(1,1,u-1+2*unskew,v-1+2*unskew));
    }
};

template<std::size_t N>
double simplex(const Octaves<N,Simplex> &noise,double x,double z) {
    double sum=0,octave=1;
    for(const auto &layer:noise.layers) {
        sum+=layer.sample(x*octave,z*octave)/octave;
        octave*=.5;
    }
    return sum;
}

template<std::size_t N>
std::array<double,256> simplexSurface(const Octaves<N,Simplex> &noise,int x,int z) {
    std::array<double,256> values{};
    double octave=1;
    for(const auto &layer:noise.layers) {
        double spacing=.0625*octave,amplitude=.55/octave;
        for(int j=0;j<16;++j) for(int i=0;i<16;++i)
            values[i+j*16]+=layer.sample((x+i)*spacing+layer.ox,(z+j)*spacing+layer.oy)*amplitude;
        octave*=.5;
    }
    return values;
}
}
