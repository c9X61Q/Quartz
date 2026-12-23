#pragma once
#include "particle_event.hpp"
#include "firework_pattern.hpp"
#include "guardian_appearance.hpp"
#include "view.hpp"
#include "worldgen_noise.hpp"
#include <QVector3D>
#include <functional>
#include <ranges>
#include <span>

namespace Particle {
enum class Quality {All,Decreased,Minimal};
constexpr float ambientOpacity=.15f;
// Reserve a face attribute range for sprites requiring blending. The regular
// renderer and the Mellow mesh translator both decode this range.
constexpr float alphaFace=512.f, footprintFace=520.f, arcFace=-14.f, cutoutFace=-7.f, flameFace=-9.f;
constexpr float fullbrightAlphaFace=528.f;

struct Body {Vec feet;double width,height;};
struct Surface {int tile=0;float gravity=1;std::uint32_t tint=0xffffff;};
struct Batches {std::vector<Vertex> solid,translucent;};
struct PlayerMotion {Vec feet;double yVelocity;};
struct ParticleOracle;

inline bool liquidParticle(int id) {
    return (id>=Bubble && id<=Suspended) || id==DripWater || id==DripLava || id==LavaPop || id==Droplet;
}
inline bool ambientSprite(int id) {
    return id==DepthSuspend || (id>=AngryVillager && id<=EnchantmentTable) ||
           id==Footstep || id==Cloud || id==SnowShovel || id==Heart || id==Barrier;
}
// Material.isSolid for the blocks currently represented in World. A pressure
// plate has solid material despite having no collision box.
inline bool solidMaterial(int id) {return Item::solid(id) || Item::stonePlate(id);}

inline std::pair<unsigned,bool> potionAppearance(int meta) {
    // abe matches the low four recipe bits. Strength, splash and extension
    // change duration or amplifier but do not change a single effect's color.
    constexpr unsigned colors[]{
        3694022,13458603,8171462,14981690,5149489,16262179,2039713,3694022,
        4738376,9643043,5926017,2293580,4393481,3035801,8356754,3694022
    };
    return {colors[meta&15],(meta&15)==5 || (meta&15)==12};
}

class System {
    friend struct ParticleOracle;
    struct Sprite {
        Vec previous,position,velocity{};
        float radius,opacity=1,gravity=0,u=0,v=0;
        float r=1,g=1,b=1;
        int type,age=0,life,frame=0,tile=Item::ParticleSheet;
        bool collision=true;
        float halfWidth=.1f;
        double firstMoveOffset=0;
        Vec anchor{}; // Portal and enchanting glyphs follow a curve from this point.
        std::optional<Vec> fade{};
        bool trail=false,flicker=false;
    };
    struct Emission {int type;Vec position,velocity;};
    struct Emitter {std::uint64_t entity;bool magic;int remaining=2;};
    struct Firework {Vec at,speed;std::vector<FireworkStar> stars;int age=0;bool twinkle;};
    struct DelayedSound {const char *name;Vec at;float pitch;int ticks;};
    // Internal particle types share Sprite::type with the protocol IDs (0+).
    enum {FireworkFlash=-1,HitChip=-2};
    static constexpr int capacity=4096;
    std::vector<Sprite> sprites;
    std::vector<Emitter> emitters;
    std::vector<Firework> fireworks;
    std::vector<DelayedSound> fireworkSounds;
    worldgen::detail::JavaRandom random;
    Quality quality=Quality::All;
    Vec viewer{};
    int packetBudget=capacity;
    double unit() {return random.unit();}
    double signedUnit() {return unit()*2-1;}
    int duration(double numerator,double scale=.8,double base=.2) {return int(numerator/(unit()*scale+base));}
    static void scale(Vec &v,double m) {for(auto &a:v) a*=m;}
    static bool finite(Vec p,double bound) {
        return std::ranges::all_of(p,[&](double n){return std::isfinite(n) && std::abs(n)<=bound;});
    }
    static double squared(Vec a,Vec b={}) {
        double d=0;
        for(int i=0;i<3;++i) d+=(a[i]-b[i])*(a[i]-b[i]);
        return d;
    }
    static Vec rgb(unsigned tint) {
        return {double((tint>>16)&255)/255,double((tint>>8)&255)/255,double(tint&255)/255};
    }
    static void tint(Sprite &p,Vec color,double shade=1) {
        p.r=float(std::clamp(color[0]*shade,0.,1.));
        p.g=float(std::clamp(color[1]*shade,0.,1.));
        p.b=float(std::clamp(color[2]*shade,0.,1.));
    }
    Vec baseVelocity(Vec v) {
        for(auto &a:v) a+=signedUnit()*.4f;
        const auto length=std::sqrt(squared(v));
        if(length>0) scale(v,(unit()+unit()+1)*.15f*.4f/length);
        v[1]+=.1f;
        return v;
    }
    Sprite base(int type,Vec position) {
        const float u=float(unit()*.75),v=float(unit()*.75),size=float((unit()*.5+.5)*.2);
        Sprite p{.previous=position,.position=position,.radius=size,.type=type,.life=duration(4,.9,.1)};
        p.u=u;p.v=v;
        return p;
    }
    Sprite spark(Vec pos,Vec speed) {
        auto p=base(FireworkSpark,pos);
        p.velocity=speed;p.opacity=.99f;p.radius*=.75f;p.life=48+random.integer(12);
        return p;
    }
    void fireworkTick(const auto &sound) {
        std::erase_if(fireworkSounds,[&](DelayedSound &s) {
            if(--s.ticks>0) return false;
            sound(s.name,s.at,20.f,s.pitch);return true;
        });
        auto play=[&](const char *name,Vec at,float pitch) {
            const double d=squared(at,viewer);
            const int delay=d>100?int(std::sqrt(d)*.5):0;
            if(!delay) sound(name,at,20.f,pitch);
            else if(delay<=160 && fireworkSounds.size()<128) fireworkSounds.push_back({name,at,pitch,delay});
        };
        std::erase_if(fireworks,[&](Firework &f) {
            const bool far=squared(f.at,viewer)>=256;
            if(f.age==0) {
                const bool big=f.stars.size()>=3 || std::ranges::any_of(f.stars,[](const auto &s){return s.type==1;});
                play(big?(far?"fireworks.largeBlast_far":"fireworks.largeBlast"):(far?"fireworks.blast_far":"fireworks.blast"),
                     f.at,.95f+random.unitFloat()*.1f);
            }
            if(f.age%2==0 && f.age/2<int(f.stars.size())) {
                const auto &star=f.stars[f.age/2];
                constexpr unsigned blackDye=0x1e1b1b;
                fireworkPattern(star.type,f.speed,random,[&](Vec velocity) {
                    if(sprites.size()>=capacity || !finite(velocity,4)) return;
                    auto p=spark(f.at,velocity);
                    tint(p,rgb(star.colors.empty()?blackDye:star.colors[random.integer(int(star.colors.size()))]));
                    if(!star.fadeColors.empty()) p.fade=rgb(star.fadeColors[random.integer(int(star.fadeColors.size()))]);
                    p.trail=star.trail;p.flicker=star.flicker;
                    sprites.push_back(p);
                });
                if(sprites.size()<capacity) {
                    auto p=base(FireworkFlash,f.at);
                    p.life=4;
                    tint(p,rgb(star.colors.empty()?blackDye:star.colors.front()));
                    sprites.push_back(p);
                }
            }
            if(++f.age<=int(f.stars.size())*2-1+(f.twinkle?15:0)) return false;
            if(f.twinkle) play(far?"fireworks.twinkle_far":"fireworks.twinkle",f.at,.9f+random.unitFloat()*.15f);
            return true;
        });
    }
    bool admit(int type,Vec position,bool force) {
        if(sprites.size()>=capacity || !finite(position,30'000'064)) return false;
        if(force || ignoreRange(type)) return true;
        return quality!=Quality::Minimal && squared(position,viewer)<=256 &&
               (quality!=Quality::Decreased || random.integer(3)!=0);
    }
    static Block loaded(const World &world,Cell c) {
        return world.cached({c[0]>>4,c[2]>>4})?world.get(c):Block(Item::Air);
    }
    static bool move(Sprite &p,const World &world) {
        // pk.d: sweep the particle bounds against collision shapes (Y/X/Z).
        // Close to a chunk edge only query already loaded columns.
        bool grounded=false;
        if(p.collision) {
            auto [x,y,z]=p.position;
            const double radius=p.halfWidth;
            Box box{{x-radius,y,z-radius},{x+radius,y+2*radius,z+radius}};
            auto d=p.velocity;
            std::vector<Box> obstacles;
            auto get=[&](Cell c){
                const auto block=loaded(world,c);
                return Item::hasSolidCollision(block)?block:Block(Item::Air);
            };
            Motion::obstacles(box,d,get,[&](Box b){obstacles.push_back(b);});
            for(int k:{1,0,2}) {
                for(const Box &block:obstacles) d[k]=block.clip(box,k,d[k]);
                box.lo[k]+=d[k];box.hi[k]+=d[k];
                p.position[k]+=d[k];
                if(d[k]!=p.velocity[k]) {
                    if(k==1 && p.velocity[k]<0) grounded=true;
                    p.velocity[k]=0;
                }
            }
        } else for(int k=0;k<3;++k) p.position[k]+=p.velocity[k];

        return grounded;
    }
    static void step(Sprite &p,const World &world) {
        p.previous=p.position;
        ++p.age;
        const bool smoke=p.type==Smoke || p.type==LargeSmoke;
        const bool spell=p.type>=Spell && p.type<=WitchSpell;
        const bool red=p.type==RedDust;
        const bool crit=p.type==Critical || p.type==MagicCritical;
        if(smoke || spell || p.type==Explosion) {
            p.velocity[1]+=.004;
            const auto frame=7-p.age*8/p.life;
            p.frame=std::max(0,frame)+(p.type==InstantSpell || p.type==WitchSpell?144:spell?128:0);
        } else if(red) p.frame=std::max(0,7-p.age*8/p.life);
        else p.velocity[1]-=.04*p.gravity;
        const bool grounded=move(p,world);
        if((smoke || spell || red) && p.position[1]==p.previous[1]) {p.velocity[0]*=1.1;p.velocity[2]*=1.1;}
        scale(p.velocity,crit?.7:p.type==Explosion?.9:smoke || spell || red || p.type==Flame?.96:.98);
        if(crit) {p.velocity[1]-=.02;p.g*=.96f;p.b*=.9f;}
        if(grounded) {p.velocity[0]*=.7;p.velocity[2]*=.7;}
    }
    void configureAmbient(Sprite &p,Vec args) {
        switch(p.type) {
        case DepthSuspend:case TownAura:case HappyVillager: // bem
            p.velocity=baseVelocity(args);scale(p.velocity,.02f);
            tint(p,{1,1,1},random.unitFloat()*.1f+.2f);
            p.radius*=random.unitFloat()*.6f+.5f;
            p.life=duration(20);p.collision=false;
            // pk.a(width,height) leaves the lower corner of beb's old box
            // in place. pk.m reads the new center at the first movement.
            p.firstMoveOffset=(double(.02f)-.2f)*.5;
            if(p.type==HappyVillager) {p.frame=82;tint(p,{1,1,1});}
            break;
        case Heart:case AngryVillager:case Note:
            p.velocity=baseVelocity({});scale(p.velocity,.01f);
            p.velocity[1]+=p.type==Note?.2:.1;
            p.radius*=.75f*2.f;p.life=p.type==Note?6:16;
            p.frame=p.type==Note?64:p.type==Heart?80:81;
            if(p.type==AngryVillager) p.position[1]=p.previous[1]=p.position[1]+.5;
            if(p.type==Note) {
                auto color=[&](float phase){return trig((float(args[0])+phase)*std::numbers::pi_v<float>*2.f)*.65f+.35f;};
                tint(p,{color(0),color(1.f/3),color(2.f/3)});
            }
            break;
        case Portal:case EnchantmentTable: {
            p.velocity=args;p.anchor=p.position;p.collision=false;
            const bool glyph=p.type==EnchantmentTable;
            const auto tone=random.unitFloat()*.6f+.4f;
            p.radius=(glyph?random.unitFloat()*.5f+.2f:random.unitFloat()*.2f+.5f)*.1f;
            tint(p,{.9f,glyph?.9f:.3f,1.f},tone);
            p.life=(glyph?30:40)+random.integer(10);
            p.frame=glyph?225+random.integer(26):random.integer(8);
            if(glyph) for(int i=0;i<3;++i) p.previous[i]=p.position[i]=p.anchor[i]+args[i];
            break;
        }
        case Cloud:case SnowShovel: {
            const bool cloud=p.type==Cloud;
            p.velocity=baseVelocity({});scale(p.velocity,.1f);
            for(int i=0;i<3;++i) p.velocity[i]+=args[i];
            tint(p,{1,1,1},1-unit()*.3f);
            p.radius*=.75f*(cloud?2.5f:1.f);
            p.life=duration(8,.8,cloud?.3:.2);
            if(cloud) p.life=int(p.life*2.5f);
            break;
        }
        case Footstep:
            p.tile=Item::FootprintParticle;p.radius=.125f;p.life=200;p.opacity=.2f;
            break;
        case Barrier:
            p.tile=Item::BarrierParticle;p.radius=.5f;p.life=80;
            break;
        }
    }
    static void stepAmbient(Sprite &p,const World &world,std::span<const PlayerMotion> players) {
        p.previous=p.position;
        const float age=float(p.age++)/p.life;
        if(p.type==Portal || p.type==EnchantmentTable) {
            const bool glyph=p.type==EnchantmentTable;
            const float travel=glyph?1.f-age:1.f-(-age+age*age*2.f);
            for(int i=0;i<3;++i) p.position[i]=p.anchor[i]+p.velocity[i]*travel;
            p.position[1]+=glyph?-age*age*age*age*1.2f:1.f-age;
            return;
        }
        if(p.type==Barrier || p.type==Footstep) return;
        if(p.type==DepthSuspend || p.type==TownAura || p.type==HappyVillager) {
            p.position[0]+=p.firstMoveOffset;p.position[2]+=std::exchange(p.firstMoveOffset,0.);
            move(p,world);scale(p.velocity,.99);
            return;
        }
        if(p.type==Cloud || p.type==SnowShovel) p.frame=7-p.age*8/p.life;
        if(p.type==SnowShovel) p.velocity[1]-=.03;
        const bool grounded=move(p,world);
        if((p.type==Note || p.type==Heart || p.type==AngryVillager) && p.position[1]==p.previous[1]) {
            p.velocity[0]*=1.1;p.velocity[2]*=1.1;
        }
        scale(p.velocity,p.type==Note?.66f:p.type==SnowShovel?.99f:p.type==Cloud?.96f:.86f);
        if(p.type==Cloud) {
            const PlayerMotion *nearest=nullptr;
            double distance=4.;
            for(const auto &player:players) if(const auto d=squared(player.feet,p.position);d<distance) {
                distance=d;nearest=&player;
            }
            if(nearest && p.position[1]>nearest->feet[1]) {
                p.position[1]+=(nearest->feet[1]-p.position[1])*.2;
                p.velocity[1]+=(nearest->yVelocity-p.velocity[1])*.2;
            }
        }
        if(grounded) {p.velocity[0]*=.7;p.velocity[2]*=.7;}
    }
    void configureLiquid(Sprite &p,Vec args) {
        // bdl, bel, ber, bek, beq, bdn and bdy.
        p.halfWidth=.005f;
        switch(p.type) {
        case Bubble:
            p.halfWidth=.01f;
            p.frame=32;p.radius*=random.unitFloat()*.6f+.2f;
            for(int i=0;i<3;++i) p.velocity[i]=args[i]*.2f+signedUnit()*.02f;
            p.life=duration(8);
            break;
        case Suspended:
            p.previous[1]-=.125;p.position[1]-=.125;
            p.frame=0;p.radius*=random.unitFloat()*.6f+.2f;
            tint(p,{.4f,.4f,.7f});
            p.life=duration(16);
            break;
        case Droplet:case Splash:
            p.velocity=baseVelocity({});
            p.velocity[0]*=.3f;p.velocity[2]*=.3f;
            p.velocity[1]=unit()*.2f+.1f;
            p.frame=19+random.integer(4)+(p.type==Splash);
            p.life=duration(8);p.gravity=p.type==Splash?.04f:.06f;
            if(p.type==Splash && !args[1] && (args[0] || args[2]))
                p.velocity={args[0],.1,args[2]};
            break;
        case Wake:
            p.frame=19;p.velocity=args;p.life=duration(8);
            break;
        case DripWater:case DripLava:
            p.frame=113;p.life=duration(64);
            tint(p,p.type==DripWater?Vec{0,0,1}:Vec{1,0,0});
            break;
        case LavaPop:
            p.halfWidth=.1f;
            p.velocity=baseVelocity({});scale(p.velocity,.8f);
            p.velocity[1]=random.unitFloat()*.4f+.05f;
            p.frame=49;p.radius*=random.unitFloat()*2.f+.2f;p.life=duration(16);
            break;
        }
    }
    bool stepLiquid(Sprite &p,const World &world,std::vector<Emission> &children) {
        p.previous=p.position;
        const int age=p.age++;
        const bool drip=p.type==DripWater || p.type==DripLava;
        if(p.type==Bubble) p.velocity[1]+=.002;
        if(drip) {
            if(p.type==DripWater) tint(p,{.2f,.3f,1});
            else tint(p,{1,16.f/(age+16),4.f/(age+8)});
            p.velocity[1]-=.06f;
            if(age<40) scale(p.velocity,.02);
            p.frame=age<40?113:112;
        }
        if(p.type==LavaPop) {
            if(random.unitFloat()>float(p.age)/p.life) children.push_back({Smoke,p.position,p.velocity});
            p.velocity[1]-=.03;
        }
        if(p.type==Splash || p.type==Droplet) p.velocity[1]-=p.gravity;
        const bool grounded=move(p,world);
        scale(p.velocity,p.type==Bubble?.85f:p.type==LavaPop?.999f:.98f);
        if(p.type==Wake) {
            const int phase=60-p.life+age;
            p.halfWidth=phase*.0005f;
            p.frame=19+phase%4;
        }
        if(grounded) {
            if(p.type==DripWater) {children.push_back({Splash,p.position,{}});return true;}
            if(p.type==DripLava) p.frame=114;
            if((p.type==Splash || p.type==Droplet) && unit()<.5) return true;
            if(p.type!=Bubble && p.type!=Wake && p.type!=Suspended) {
                p.velocity[0]*=.7f;p.velocity[2]*=.7f;
            }
        }
        const auto cell=blockAt(p.position);
        if(p.type==Bubble || p.type==Suspended) return !Item::water(loaded(world,cell));
        if(drip || p.type==Splash || p.type==Droplet) {
            const auto b=loaded(world,cell);
            if(Item::liquid(b)) return p.position[1]<cell[1]+double(Item::liquidSurface(b));
            if(solidMaterial(b)) return p.position[1]<cell[1]+(drip?1.:Item::bounds(b).hi[1]);
        }
        return false;
    }
    void chip(int type,Vec position,Vec velocity,Surface surface,bool applyVelocity=true) {
        if(!surface.tile || sprites.size()>=capacity) return;
        auto p=base(type,position);
        p.tile=surface.tile;
        p.velocity=type==BlockDust?velocity:baseVelocity(velocity);
        p.radius*=type==HitChip?.3f:.5f;
        p.gravity=surface.gravity;
        tint(p,rgb(surface.tint),type==ItemCrack?1:.6);
        if(type==HitChip) {p.halfWidth=.06f;p.velocity[1]-=.1f;scale(p.velocity,.2f);p.velocity[1]+=.1f;}
        if(type==ItemCrack && applyVelocity) {
            scale(p.velocity,.1f);
            for(int a=0;a<3;++a) p.velocity[a]+=velocity[a];
        }
        if(finite(p.velocity,4)) sprites.push_back(p);
    }
public:
    explicit System(std::int64_t seed):random(seed) {}
    void context(Vec feet,Quality q) {viewer=feet;quality=q;}
    void clear() {sprites.clear();emitters.clear();fireworks.clear();fireworkSounds.clear();packetBudget=capacity;}
    void rocketSpark(Vec position,double y,const World &world) {
        spawn(FireworkSpark,position,{random.gaussian()*.05,-y*.5,random.gaussian()*.05},world);
    }
    void launchFireworkBurst(Vec position,Vec speed,const std::vector<FireworkStar> &stars) {
        if(stars.empty() || fireworks.size()>=64 || !finite(position,30'000'064) || !finite(speed,4)) return;
        const auto n=std::min<size_t>(stars.size(),64);
        Firework f{position,speed,{stars.begin(),stars.begin()+n},0,false};
        f.twinkle=std::ranges::any_of(f.stars,[](const auto &s){return s.flicker;});
        fireworks.push_back(std::move(f));
    }

    // beh, bdx, bej, bdm, bdp and bdr. Velocity parameters are color
    // components for the two entity spell factories.
    void spawn(int id,Vec pos,Vec args,const World &world,bool force=false,
               Surface surface={},double velocityScale=1,std::optional<Vec> color={}) {
        if(!finite(args,64) || !admit(id,pos,force)) return;
        if(id==BlockDust || id==BlockCrack || id==ItemCrack || id==Snowball || id==Slime) {
            if(id==Snowball || id==Slime) {
                surface={id==Snowball?Item::Snowball:Item::SlimeParticle,1,0xffffff};
                args={}; // bdk's no-velocity constructor
            }
            chip(id==BlockDust || id==BlockCrack?id:ItemCrack,pos,args,surface,id!=Snowball && id!=Slime);
            return;
        }
        auto p=base(id,pos);
        if(id==FireworkSpark) p=spark(pos,args);
        else if(id==MobAppearance) {p.life=30;p.collision=false;p.anchor[0]=random.unitFloat();}
        else if(id==Smoke || id==LargeSmoke) {
            p.velocity=baseVelocity(args);scale(p.velocity,.1);
            tint(p,{1,1,1},unit()*.3);p.life=duration(8);
            p.radius*=.75f*(id==LargeSmoke?2.5f:1.f);
            if(id==LargeSmoke) p.life=int(p.life*2.5f);
        } else if(id==RedDust) {
            // beg takes RGB parameters rather than a velocity. A zero red
            // component is the factory's default full red.
            p.velocity=baseVelocity({});scale(p.velocity,.1f);
            const float shade=random.unitFloat()*.4f+.6f;
            if(args[0]==0) args[0]=1;
            for(auto &c:args) c*=(random.unitFloat()*.2f+.8f)*shade;
            tint(p,args);
            p.radius*=.75f;p.life=duration(8);
        } else if(id>=Spell && id<=WitchSpell) {
            const double x=.5-unit(),z=.5-unit();
            p.velocity=baseVelocity({x,args[1],z});
            p.velocity[1]*=.2f;
            if(!args[0] && !args[2]) {p.velocity[0]*=.1f;p.velocity[2]*=.1f;}
            p.radius*=.75f;p.life=duration(8);
            if(id==MobSpell || id==AmbientSpell) tint(p,args);
            if(id==WitchSpell) tint(p,{1,0,1},unit()*.5+.35);
            if(id==AmbientSpell) p.opacity=ambientOpacity;
            if(color) tint(p,*color);
            p.velocity[1]-=.1f;scale(p.velocity,velocityScale);p.velocity[1]+=.1f;
        } else if(id==Critical || id==MagicCritical) {
            p.velocity=baseVelocity({});scale(p.velocity,.1);
            for(int a=0;a<3;++a) p.velocity[a]+=args[a]*.4;
            tint(p,{1,1,1},unit()*.3+.6);
            p.radius*=.75f;p.life=duration(6,.8,.6);p.frame=id==Critical?65:66;
            if(!finite(p.velocity,4)) return;
            step(p,world); // bdm advances once in its constructor.
            if(id==MagicCritical) {p.r*=.3f;p.g*=.8f;}
        } else if(id==Explosion) {
            for(auto &a:args) a+=signedUnit()*.05;
            p.velocity=args;
            tint(p,{1,1,1},unit()*.3+.7);
            p.radius=float(.1*(1+unit()*unit()*6));p.life=duration(16)+2;
        } else if(id==LargeExplosion) {
            // bdu uses its own 4x4 texture and doesn't move or collide.
            p.radius=2.f*(1.f-float(args[0])*.5f);
            p.life=6+random.integer(4);
            tint(p,{1,1,1},random.unitFloat()*.6f+.4f);
        } else if(id==HugeExplosion) {
            // bdv is an invisible spawner, counted against the same cap.
            p.life=8;
        } else if(id==Flame) {
            p.velocity=baseVelocity(args);scale(p.velocity,.01);
            for(int a=0;a<3;++a) {
                p.velocity[a]+=args[a];p.position[a]+=(unit()-unit())*.05f;
            }
            p.life=duration(8)+4;p.frame=48;p.collision=false;
        } else if(liquidParticle(id)) configureLiquid(p,args);
        else if(ambientSprite(id)) configureAmbient(p,args);
        else return; // Other 1.8.9 factories have distinct behavior.
        if(finite(p.velocity,4)) sprites.push_back(p);
    }
    static bool supported(int id) {
        return (id>=Explosion && id<=FireworkSpark) || (id>=Critical && id<=WitchSpell) || id==Flame ||
               id==RedDust || id==Snowball || id==Slime || (id>=ItemCrack && id<=BlockDust) || liquidParticle(id) || ambientSprite(id) ||
               id==MobAppearance;
    }
    void receive(const Packet &packet,const World &world,const auto &surface) {
        if(!supported(packet.id) || packet.count<0 || !finite(packet.position,30'000'064) ||
           !finite(packet.offset,30'000'064) || !std::isfinite(packet.speed)) return;
        const int count=std::min(std::max(packet.count,1),packetBudget);
        packetBudget-=count;
        const bool bypass=packet.far || ignoreRange(packet.id);
        for(int n=0;n<count && sprites.size()<capacity;++n) {
            auto p=packet.position;
            Vec v{};
            if(packet.count==0) for(int i=0;i<3;++i) v[i]=packet.offset[i]*packet.speed;
            else {
                for(int i=0;i<3;++i) p[i]+=random.gaussian()*packet.offset[i];
                for(auto &a:v) a=random.gaussian()*packet.speed;
            }
            if(!finite(p,30'000'064) || !finite(v,64)) continue;
            Surface material;
            if(packet.id==ItemCrack || packet.id==BlockCrack || packet.id==BlockDust) {
                material=surface(packet.id,blockAt(p),packet.args);
                if(!material.tile) continue;
            }
            spawn(packet.id,p,v,world,bypass,material);
        }
    }
    void blockBreak(Cell c,Surface surface) {
        // bec's block hit/break helpers go straight to the effect renderer.
        // Break always uses a 4x4x4 grid, including non-cube blocks.
        if(!surface.tile) return;
        for(int x=0;x<4;++x) for(int y=0;y<4;++y) for(int z=0;z<4;++z) {
            const Vec offset{(x+.5)*.25,(y+.5)*.25,(z+.5)*.25};
            chip(BlockCrack,{c[0]+offset[0],c[1]+offset[1],c[2]+offset[2]},
                 {offset[0]-.5,offset[1]-.5,offset[2]-.5},surface);
        }
    }
    void blockHit(const World &world,Cell c,Cell previous,int axis,Block block,Surface surface) {
        const auto bounds=block==Item::OakFence?fenceBounds(c,[&](Cell p){return loaded(world,p);}):Item::bounds(block);
        Vec p;
        for(int i=0;i<3;++i) p[i]=c[i]+bounds.lo[i]+.1+unit()*(bounds.hi[i]-bounds.lo[i]-.2);
        p[axis]=c[axis]+(previous[axis]>c[axis]?bounds.hi[axis]+.1:bounds.lo[axis]-.1);
        chip(HitChip,p,{},surface);
    }
    void cage(Vec p,const World &world) {
        spawn(Smoke,p,{},world);
        spawn(Flame,p,{},world);
    }
    void mobFeedback(int type,Body body,bool villager,const World &world) {
        // wi, tm, qa and tp. The type-specific vertical adjustments in bdt
        // are applied separately by the factory, after choosing a position.
        const float w=float(body.width),h=float(body.height);
        for(int i=0;i<(villager?5:7);++i) {
            const Vec v{random.gaussian()*.02,random.gaussian()*.02,random.gaussian()*.02};
            const float x=random.unitFloat()*w*2.f-w,y=random.unitFloat()*h,z=random.unitFloat()*w*2.f-w;
            spawn(type,{body.feet[0]+x,body.feet[1]+(villager?1.:.5)+y,body.feet[2]+z},v,world);
        }
    }
    void cageBurst(Cell c,const World &world) {
        for(int i=0;i<20;++i)
            cage({c[0]+.5+signedUnit(),c[1]+.5+signedUnit(),c[2]+.5+signedUnit()},world);
    }
    void spawnPuff(Body body,const World &world) {
        // ps.y: direct explosion factory, spread over the entity bounds.
        for(int n=0;n<20;++n) {
            Vec v{random.gaussian()*.02,random.gaussian()*.02,random.gaussian()*.02};
            auto p=body.feet;
            p[0]+=signedUnit()*body.width;p[1]+=unit()*body.height;p[2]+=signedUnit()*body.width;
            for(int i=0;i<3;++i) p[i]-=10*v[i];
            spawn(Explosion,p,v,world);
        }
    }
    void explosion(Vec center,float strength,const auto &cells,const World &world) {
        // adi.a(true): the client emits a center effect, then smoke at each
        // sampled cell position and small explosion halfway to that position.
        spawn(strength>=2.f?HugeExplosion:LargeExplosion,center,{1,0,0},world);
        if(strength<=0) return;
        for(auto c:cells) {
            if(sprites.size()>=capacity) break;
            Vec at,mid,delta;
            for(int i=0;i<3;++i) {
                at[i]=c[i]+double(random.unitFloat());
                mid[i]=(center[i]+at[i])*.5;
                delta[i]=at[i]-center[i];
            }
            const float length=float(std::sqrt(squared(delta)));
            const float a=random.unitFloat(),b=random.unitFloat();
            if(length==0) continue;
            scale(delta,(.5/(length/double(strength)+.1))*(a*b+.3f)/length);
            spawn(Explosion,mid,delta,world);
            spawn(Smoke,at,delta,world);
        }
    }
    void drowning(Vec feet,Vec velocity,const World &world) {
        // pr.K: two independent float draws per axis, centered on feet.
        for(int i=0;i<8;++i) {
            auto pos=feet;
            for(auto &coordinate:pos) {
                const float a=random.unitFloat(),b=random.unitFloat();
                coordinate+=a-b;
            }
            spawn(Bubble,pos,velocity,world);
        }
    }
    void critical(Body body,bool magic,const World &world) {
        if(squared(body.feet,viewer)>18*18) return;
        for(int n=0;n<16;++n) {
            Vec v{signedUnit(),signedUnit(),signedUnit()};
            if(squared(v)>1) continue;
            auto p=body.feet;
            p[0]+=v[0]*body.width/4;p[1]+=(.5+v[1]*.25)*body.height;p[2]+=v[2]*body.width/4;
            v[1]+=.2;
            spawn(magic?MagicCritical:Critical,p,v,world);
        }
    }
    void critical(std::uint64_t entity,Body body,bool magic,const World &world) {
        critical(body,magic,world);
        if(emitters.size()<128 && squared(body.feet,viewer)<=18*18) emitters.push_back({entity,magic});
    }
    void status(Body body,Status status,const World &world) {
        if(!status.color || squared(body.feet,viewer)>20*20) return;
        const bool visible=random.integer(status.invisible?15:2)==0;
        if((status.ambient && random.integer(5)!=0) || !visible) return;
        auto p=body.feet;
        p[0]+=(unit()-.5)*body.width;p[1]+=unit()*body.height;p[2]+=(unit()-.5)*body.width;
        spawn(status.ambient?AmbientSpell:MobSpell,p,rgb(status.color),world);
    }
    void directionalSmoke(Cell c,int data,const World &world) {
        if(data<0 || data>8) return;
        const int x=data%3-1,z=data/3-1;
        for(int n=0;n<10;++n) {
            const auto speed=unit()*.2+.01;
            const Vec p{c[0]+.5+x*.61+(unit()-.5)*z*.5,c[1]+.5+(unit()-.5)*.5,
                        c[2]+.5+z*.61+(unit()-.5)*x*.5};
            spawn(Smoke,p,{x*speed+random.gaussian()*.01,-.03+random.gaussian()*.01,
                           z*speed+random.gaussian()*.01},world);
        }
    }
    void potionSmash(Cell c,int data,Surface glass,const World &world) {
        Vec p{double(c[0]),double(c[1]),double(c[2])};
        if(squared(p,viewer)>18*18) return;
        for(int i=0;i<8;++i)
            spawn(ItemCrack,p,{random.gaussian()*.15,unit()*.2,random.gaussian()*.15},world,false,glass);
        const auto [color,instant]=potionAppearance(data);
        for(int n=0;n<100;++n) {
            const double speed=unit()*4,theta=unit()*2*std::numbers::pi;
            const double dx=std::cos(theta)*speed,dz=std::sin(theta)*speed;
            auto shade=rgb(color);scale(shade,.75+unit()*.25);
            spawn(instant?InstantSpell:Spell,{p[0]+dx*.1,p[1]+.3,p[2]+dz*.1},
                  {dx,.01+unit()*.5,dz},world,false,{},speed,shade);
        }
    }
    void tick(const World &world,const auto &lookup,std::span<const PlayerMotion> players={}) {
        tick(world,lookup,players,[](const char *,Vec,float,float){});
    }
    void tick(const World &world,const auto &lookup,std::span<const PlayerMotion> players,const auto &sound) {
        packetBudget=capacity;
        std::vector<Emission> children;
        std::vector<Sprite> trails;
        std::erase_if(sprites,[&](Sprite &p) {
            if(p.age>=p.life) return true;
            if(p.type==LargeExplosion) return ++p.age==p.life;
            if(p.type==Footstep) return ++p.age==p.life;
            if(p.type==MobAppearance || p.type==FireworkFlash) {++p.age;return false;}
            if(p.type==FireworkSpark) {
                p.previous=p.position;
                if(++p.age>p.life/2) {
                    p.opacity=1.f-float(p.age-p.life/2)/p.life;
                    if(p.fade) {
                        p.r+=float(((*p.fade)[0]-p.r)*.2f);
                        p.g+=float(((*p.fade)[1]-p.g)*.2f);
                        p.b+=float(((*p.fade)[2]-p.b)*.2f);
                    }
                }
                p.frame=167-p.age*8/p.life;
                p.velocity[1]-=.004;
                const bool grounded=move(p,world);
                scale(p.velocity,.91);
                if(grounded) {p.velocity[0]*=.7;p.velocity[2]*=.7;}
                if(p.trail && p.age<p.life/2 && (p.age+p.life)%2==0) {
                    auto child=spark(p.position,{});
                    child.age=child.life/2;
                    child.r=p.r;child.g=p.g;child.b=p.b;
                    child.fade=p.fade;child.flicker=p.flicker;
                    trails.push_back(child);
                }
                return false;
            }
            if(p.type==HugeExplosion) {
                for(int n=0;n<6;++n) {
                    Vec at=p.position;
                    for(auto &coordinate:at) {
                        const double a=unit(),b=unit();
                        coordinate+=(a-b)*4.;
                    }
                    children.push_back({LargeExplosion,at,{float(p.age)/p.life,0,0}});
                }
                return ++p.age==p.life;
            }
            if(liquidParticle(p.type)) return stepLiquid(p,world,children);
            if(ambientSprite(p.type)) stepAmbient(p,world,players);
            else step(p,world);
            return false;
        });
        // A landing drip or a lava pop can spawn another effect. Append only
        // after updating the live vector so a reallocation cannot invalidate it.
        for(auto &child:children) spawn(child.type,child.position,child.velocity,world);
        const auto n=std::min(trails.size(),capacity-sprites.size());
        sprites.insert(sprites.end(),trails.begin(),trails.begin()+n);
        fireworkTick(sound);
        std::erase_if(emitters,[&](Emitter &e) {
            auto body=lookup(e.entity);
            if(!body) return true;
            critical(*body,e.magic,world);
            return --e.remaining<=0;
        });
    }
    Batches geometry(QVector3D look,float partial,Cell origin,float yaw=0,
                     const std::function<float(Cell,int)> &localLight={}) const {
        const double angle=yaw*std::numbers::pi/180;
        const QVector3D right(float(-std::cos(angle)),0,float(-std::sin(angle)));
        const auto up=QVector3D::crossProduct(right,look);
        Batches out;
        out.solid.reserve(sprites.size()*6);
        for(const auto &p:sprites) {
            if(p.type==HugeExplosion || p.type==MobAppearance) continue;
            const auto age=std::min((p.age+partial)/p.life,1.f);
            float size=p.radius;
            const bool spark=p.type==FireworkSpark,flash=p.type==FireworkFlash;
            if(spark && p.flicker && p.age>=p.life/3 && (p.age+p.life)/3%2!=0) continue;
            const float phaseFlash=(p.age+partial-1)*.25f;
            if(flash) size=7.1f*trig(phaseFlash*std::numbers::pi_v<float>);
            if(p.type==Flame) size*=1-.5f*age*age;
            if(p.type==LavaPop) size*=1-age*age;
            if(p.type==Smoke || p.type==LargeSmoke || p.type==Critical || p.type==MagicCritical || p.type==RedDust ||
               p.type==Heart || p.type==AngryVillager || p.type==Note || p.type==Cloud || p.type==SnowShovel)
                size*=std::min(1.f,age*32);
            if(p.type==Portal) size*=1.f-(1.f-age)*(1.f-age);
            if(size<=0) continue;
            float u=p.u,v=p.v,delta=.25f;
            const bool blast=p.type==LargeExplosion;
            if(flash) {u=.25f;v=.125f;}
            else if(blast) {
                const int frame=int((p.age+partial)*15.f/p.life);
                u=(frame%4)/4.f;v=(frame/4)/4.f;delta=.24975f;
            } else if(p.tile==Item::ParticleSheet) {
                // bee/bei select -1 on their last visible tick. Java's
                // particle sheet wraps that column to the right edge.
                u=((p.frame%16+16)%16)/16.f;v=(p.frame/16)/16.f;delta=.0624375f;
            } else if(p.type==Footstep || p.type==Barrier) {
                u=v=0;delta=1;
            }
            QVector3D point;
            for(int a=0;a<3;++a) point[a]=std::lerp(p.previous[a],p.position[a],partial)-origin[a];
            const auto tint=float(int(p.r*255)<<16 | int(p.g*255)<<8 | int(p.b*255));
            const bool blend=p.opacity<1 || flash;
            auto &vertices=blend?out.translucent:out.solid;
            const bool luminous=blast || p.type==Flame || p.type==LavaPop || p.type==DripLava;
            const float opacity=flash?.6f-phaseFlash*.5f:p.type==Footstep?.2f*std::min(1.f,2.f-2.f*age*age):p.opacity;
            const bool arc=p.type==Portal || p.type==EnchantmentTable;
            const float phase=float(p.age)/p.life;
            const float boost=arc?phase*phase*phase*phase:0.f;
            const float face=spark || flash?fullbrightAlphaFace+opacity:p.type==Footstep?footprintFace+opacity:arc?arcFace+boost:
                             blend?alphaFace+opacity:luminous?flameFace:cutoutFace;
            const float light=localLight && (arc || p.type==Footstep)?localLight(blockAt(p.position),int(boost*15)):1.f;
            for(int i:{0,1,2,2,1,3}) {
                if(p.type==Footstep) {
                    // bds: the decal stays on the XZ plane even while the camera turns.
                    vertices.push_back({point.x()+size*(2*(i&1)-1),point.y(),point.z()+size*(2*(i>>1)-1),
                                        float(i&1),float(i>>1),float(p.tile),light,face,tint});
                    continue;
                }
                const auto pos=point+size*(right*(2*(i&1)-1)+up*(1-2*(i>>1)));
                // beb/beo assign max U to the left of the camera-facing quad.
                vertices.push_back({pos.x(),pos.y(),pos.z(),u+(1-(i&1))*delta,v+(i>>1)*delta,
                                    float(blast?Item::ExplosionParticle:p.tile),light,face,tint});
            }
        }
        return out;
    }
    void appendAppearances(std::vector<Vertex> &out,Vec feet,Vec eye,Cell origin,float yaw,float pitch,float partial) const {
        auto local=[&](Vec p){return QVector3D(float(p[0]-origin[0]),float(p[1]-origin[1]),float(p[2]-origin[2]));};
        for(const auto &p:sprites) if(p.type==MobAppearance && p.age>0) {
            const float age=std::min(1.f,(p.age+partial)/30.f);
            const float alpha=.05f+.5f*trig(age*std::numbers::pi_v<float>);
            GuardianAppearance::append(out,local(feet),local(eye),feet,yaw,pitch,age,partial,float(p.anchor[0]),
                                       fullbrightAlphaFace+alpha);
        }
    }
};
}
