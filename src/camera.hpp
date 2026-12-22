#pragma once
#include "motion.hpp"

struct Sprint {
    int tap=0,remaining=0;
    bool wasForward=false,wasSneaking=false;
    // bew.m(), normal on-foot movement with sufficient hunger.
    bool update(bool forward,bool ctrl,bool sneak,bool ground,bool blocked) {
        if(tap) --tap;
        if(remaining) --remaining;
        bool pushing=forward && !sneak;
        if(ground && !wasSneaking && !wasForward && pushing && !remaining) {
            if(!tap && !ctrl) tap=7;
            else remaining=600;
        }
        if(!remaining && pushing && ctrl) remaining=600;
        if(!pushing || blocked) remaining=0;
        wasForward=pushing;
        wasSneaking=sneak;
        return remaining!=0;
    }
};

struct Camera {
    float yaw=0,pitch=20;
    Vec previous{48.5,4,48.5};
    struct Frame {
        float distance=0,bob=0,tilt=0,zoom=1;
    } old,current;
    struct View {
        Vec feet;
        float fov,tx,ty,roll,nod;
    };
    // bfk.a(float,long), pk.c(float,float). Qt's vertical delta points down.
    void turn(int dx,int dy,float sensitivity=.5f) {
        float f=sensitivity*.6f+.2f;
        float gain=f*f*f*8.f;
        yaw=float(yaw+dx*gain*.15);
        pitch=std::clamp(float(pitch+dy*gain*.15),-90.f,90.f);
    }
    void advance(Vec start,const Motion &motion,bool sprint,bool sneakOnGround) {
        previous=start;
        old=current;
        auto end=motion.feet();
        double x=end[0]-start[0],z=end[2]-start[2];
        if(!sneakOnGround) current.distance+=float(std::sqrt(x*x+z*z))*.6;
        auto [vx,vy,vz]=motion.velocity;
        float speed=motion.grounded?std::min(.1f,float(std::sqrt(vx*vx+vz*vz))):0;
        float tilt=motion.grounded?0:float(std::atan(-vy*.2f)*15.);
        current.bob+=(speed-current.bob)*.4f;
        current.tilt+=(tilt-current.tilt)*.8f;
        current.zoom+=((sprint?1.15f:1.f)-current.zoom)*.5f;
    }
    // bfk.e(float) and bfk.f(float). Bob phase uses current distance,
    // while the position and amplitude interpolate from the previous tick.
    View sample(Vec now,float t,bool bobbing=true,float baseFov=70) const {
        for(int i=0;i<3;i++) now[i]=previous[i]+(now[i]-previous[i])*t;
        auto mix=[t](float a,float b){return a+(b-a)*t;};
        View v{now,baseFov*mix(old.zoom,current.zoom),0,0,0,0};
        if(bobbing) {
            float phase=-(current.distance+(current.distance-old.distance)*t)*std::numbers::pi_v<float>;
            float swing=mix(old.bob,current.bob);
            v.tx=trig(phase)*swing*.5f;
            v.ty=-std::abs(trig(phase,true)*swing);
            v.roll=trig(phase)*swing*3;
            v.nod=std::abs(trig(phase-.2f,true)*swing)*5+mix(old.tilt,current.tilt);
        }
        return v;
    }
};
