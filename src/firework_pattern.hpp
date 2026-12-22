#pragma once
#include "particle_event.hpp"
#include <cmath>
#include <numbers>
#include <span>

namespace Particle {
// bdq.c: the shell skips interior pixels, while the two silhouettes draw
// mirrored line segments in three planes. The burst inherits rocket motion.
inline void fireworkPattern(int type,Position motion,auto &random,auto emitSpark) {
    if(type==4) {
        const double x=random.gaussian()*.05,z=random.gaussian()*.05;
        for(int i=0;i<70;++i) {
            const double dx=motion[0]*.5+random.gaussian()*.15+x,dz=motion[2]*.5+random.gaussian()*.15+z;
            emitSpark(Position{dx,motion[1]*.5+random.unit()*.5,dz});
        }
    } else if(type==2 || type==3) {
        using Point=std::array<double,2>;
        constexpr Point star[]{{0,1},{.3455,.309},{.9511,.309},{.3795918367346939,-.12653061224489795},
                              {.6122448979591837,-.8040816326530612},{0,-.35918367346938773}};
        constexpr Point creeper[]{{0,.2},{.2,.2},{.2,.6},{.6,.6},{.6,.2},{.2,.2},{.2,0},{.4,0},
                                 {.4,-.6},{.2,-.6},{.2,-.4},{0,-.4}};
        const std::span<const Point> points=type==2?std::span<const Point>(star):std::span<const Point>(creeper);
        emitSpark(Position{points[0][0]*.5,points[0][1]*.5,0});
        constexpr float pi=std::numbers::pi_v<float>;
        const float start=random.unitFloat()*pi;
        for(int plane=0;plane<3;++plane) {
            const double angle=start+(plane*pi)*(type==2?.34:.034);
            for(size_t i=1;i<points.size();++i) for(int step=1;step<=4;++step) {
                const double x=std::lerp(points[i-1][0],points[i][0],step*.25)*.5;
                const double y=std::lerp(points[i-1][1],points[i][1],step*.25)*.5;
                for(int side:{-1,1}) emitSpark(Position{x*std::cos(angle)*side,y,x*std::sin(angle)*side});
            }
        }
    } else {
        const int size=type==1?4:2;
        const double speed=type==1?.5:.25;
        auto jitter=[&] {const double a=random.unit(),b=random.unit();return (a-b)*.5;};
        for(int y=-size;y<=size;++y) for(int x=-size;x<=size;++x) for(int z=-size;z<=size;++z) {
            const double dx=x+jitter(),dy=y+jitter(),dz=z+jitter();
            const double norm=std::sqrt(float(dx*dx+dy*dy+dz*dz))/speed+random.gaussian()*.05;
            if(std::abs(norm)>1e-9) emitSpark(Position{dx/norm,dy/norm,dz/norm});
            if(std::abs(y)!=size && std::abs(x)!=size) z+=size*2-1;
        }
    }
}
}
