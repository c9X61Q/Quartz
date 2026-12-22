#include "camera.hpp"
#include <stdexcept>
void check(bool ok) {if(!ok) throw std::runtime_error("Camera check failed");}
int main() {
    Camera c;
    c.turn(20,1000);
    check(c.yaw==3 && c.pitch==90);
    c.turn(-20,-2000);
    check(c.yaw==0 && c.pitch==-90);
    Motion m;
    auto start=m.feet();
    m.velocity={0,-.1,.5};
    m.move([](Cell p){return p[1]==3;},false);
    c.advance(start,m,true,false);
    auto half=c.sample(m.feet(),.5f);
    check(half.feet[2]==48.75 && half.fov>70 && half.fov<75);
    check(half.ty<0 && half.roll!=0);
    auto off=c.sample(m.feet(),.5f,false);
    check(off.tx==0 && off.ty==0 && off.roll==0 && off.nod==0);
    Sprint s;
    auto step=[&](bool w,bool blocked=false){return s.update(w,false,false,true,blocked);};
    check(!step(true) && !step(false) && step(true) && step(true) && !step(true,true));
    s={};
    check(!step(true));
    for(int i=0;i<7;i++) check(!step(false));
    check(!step(true));
}
