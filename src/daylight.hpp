#pragma once
#include "motion.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace Daylight {
constexpr int length=24000, cycle=8*length;
inline int wrap(std::int64_t time) {return int((time%cycle+cycle)%cycle);}
inline float angle(std::int64_t time,float partial=0) {
    float start=(wrap(time)%length+partial)/length-.25f;
    if(start<0) ++start;
    if(start>1) --start;
    const float eased=1.f-float((std::cos(double(start)*std::numbers::pi)+1)/2);
    return start+(eased-start)/3.f;
}
// anm.a(long,float) and adm.a/b(float), in clear Overworld weather.
inline float skyFactor(std::int64_t time,float partial=0,float offset=.5f) {
    return std::clamp(trig(angle(time,partial)*std::numbers::pi_v<float>*2,true)*2+offset,0.f,1.f);
}
inline int reduction(std::int64_t time,float weather=1) {return int((1-skyFactor(time)*weather)*11);}
inline float sunlight(std::int64_t time,float weather=1,float partial=0) {return .2f+.8f*skyFactor(time,partial,.2f)*weather;}
inline float brightness(int light) {
    const float dark=1.f-std::clamp(light,0,15)/15.f;
    return (1-dark)/(3*dark+1);
}
struct Clock {
    int time=0;
    bool moving=true;
    void tick() {if(moving) time=(time+1)%cycle;}
    void set(std::int64_t value) {time=wrap(value);}
    void fromServer(std::int64_t value) {
        moving=value>=0;
        time=wrap(moving?value:-(value%cycle));
    }
};
}
