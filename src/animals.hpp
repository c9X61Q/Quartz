#pragma once
#include "view.hpp"
#include "entity_light.hpp"
#include "daylight.hpp"
#include "arrow.hpp"
#include "breathing.hpp"
#include <QJsonArray>
#include <QJsonObject>
#include <functional>
#include <queue>

struct AnimalPose {
    worldgen::AnimalKind kind;
    Vec feet;
    float yaw=0,headYaw=0,headPitch=0,limbPhase=0,limbAmount=0;
    float graze=0,flap=0,hop=0;
    float age=0,swing=0;
    bool baby=false,villager=false,burning=false;
    bool witherSkeleton=false;
};

namespace Animals {
using enum worldgen::AnimalKind;
struct Traits {float width,height,speed,watch;const char *voice;};
inline Traits traits(worldgen::AnimalKind kind) {
    switch(kind) {
    case Pig:return {.9f,.9f,.25f,6,"mob.pig.say"};
    case Sheep:return {.9f,1.3f,.23f,6,"mob.sheep.say"};
    case Cow:case Mooshroom:return {.9f,1.3f,.2f,6,"mob.cow.say"};
    case Chicken:return {.4f,.7f,.25f,6,"mob.chicken.say"};
    case Wolf:return {.6f,.8f,.3f,8,"mob.wolf.bark"};
    case Horse:return {1.4f,1.6f,.225f*.7f,6,"mob.horse.idle"};
    case Rabbit:return {.6f,.7f,.3f*.6f,10,"mob.rabbit.idle"};
    case Witch:return {.6f,1.8f,.25f,8,nullptr};
    case Zombie:return {.6f,1.95f,.23f,8,"mob.zombie.say"};
    case Skeleton:return {.6f,1.8f,.25f,8,"mob.skeleton.say"};
    case Spider:return {1.4f,.9f,.3f,8,"mob.spider.say"};
    case CaveSpider:return {.7f,.5f,.3f,8,"mob.spider.say"};
    }
    return {};
}
// Base living attributes (tt, tv, to, tn, ua, wd in the 1.8.9 JAR).
inline float maxHealth(worldgen::AnimalKind kind) {
    switch(kind) {
    case Pig:case Cow:case Mooshroom:case Rabbit:return 10;
    case Sheep:case Wolf:return 8;
    case Chicken:return 4;
    case Horse:return 20;
    case Witch:return 26;
    case Zombie:case Skeleton:return 20;
    case Spider:return 16;
    case CaveSpider:return 12;
    }
    return 0;
}
inline Chunk chunkAt(Vec p) {auto c=blockAt(p);return {c[0]>>4,c[2]>>4};}
inline Chunk chunkAt(Cell c) {return {c[0]>>4,c[2]>>4};}
inline double distanceSquared(Vec a,Vec b) {
    double x=a[0]-b[0],y=a[1]-b[1],z=a[2]-b[2];
    return x*x+y*y+z*z;
}
inline float degrees(double radians) {return float(radians*180/std::numbers::pi);}
inline float turn(float now,float goal,float limit) {return now+std::clamp(std::remainder(goal-now,360.f),-limit,limit);}
inline bool spider(worldgen::AnimalKind kind) {return kind==Spider || kind==CaveSpider;}
inline bool hostile(worldgen::AnimalKind kind) {return kind==Zombie || kind==Witch || kind==Skeleton || spider(kind);}
inline const char *hurtSound(worldgen::AnimalKind kind,bool alive) {
    switch(kind) {
    case Pig:return alive?"mob.pig.say":"mob.pig.death";
    case Chicken:return "mob.chicken.hurt";
    case Cow:case Mooshroom:return "mob.cow.hurt";
    case Rabbit:return alive?"mob.rabbit.hurt":"mob.rabbit.death";
    case Wolf:return alive?"mob.wolf.hurt":"mob.wolf.death";
    case Horse:return alive?"mob.horse.hit":"mob.horse.death";
    case Zombie:return alive?"mob.zombie.hurt":"mob.zombie.death";
    case Skeleton:return alive?"mob.skeleton.hurt":"mob.skeleton.death";
    case Spider:case CaveSpider:return alive?"mob.spider.say":"mob.spider.death";
    default:return traits(kind).voice;
    }
}
inline float zombieDamage(int difficulty) {
    return difficulty==1?2.5f:difficulty==2?3.f:difficulty==3?4.5f:0.f;
}
struct Combat {
    EntityLight *light=nullptr;
    int time=0,difficulty=2;
    bool targetable=false;
    int *pathBudget=nullptr;
    std::vector<Arrow::Flight> *arrows=nullptr;
    float targetHeight=1.8f,targetEye=1.62f;
    std::function<void(Vec,Vec)> drowning={};
    std::function<void(Vec,float)> eggLaid={};
};
struct Melee {Vec from;float damage;int fire=0,poison=0;};

class Mob {
    Motion movement;
    Vec previous;
    std::vector<Cell> path;
    std::uint64_t seed;
    int age=0,watchTicks=0,grazeTicks=0,hopTicks=0,goalTicks=0,idleSound=0;
    float yaw,oldYaw,head=0,oldHead=0,pitch=0,oldPitch=0;
    float lookAngle=0,phase=0,amount=0,oldAmount=0,wing=0,oldWing=0,wingPhase=0,flapSpeed=1;
    bool watchingPlayer=false;
    float health=0,lastDamage=0;
    Breathing::Air air;
    int hurtTime=0,invulnerable=0,deathTime=0,recentPlayerHit=0;
    bool baby=false,villager=false,tracking=false,culled=false,leaping=false;
    int unseen=0,repath=0,attackDelay=0,swingTime=0,fire=0,despawnAge=0;
    int bowTimer=-1,visibleTicks=0;
    int growingAge=0,eggLayTime=0;
    Cell lastGoal{};

    Box body(Vec pos) const {
        const auto t=traits(kind);
        const float size=baby?.5f:1.f;
        Box box=Box::player(pos,t.width*.5f*size);
        box.hi[1]=pos[1]+t.height*size;
        return box;
    }
    static bool available(const World &land,Cell c) {return land.cached({c[0]>>4,c[2]>>4});}
    static int solid(const World &land,Cell c) {
        if(!available(land,c)) return Item::Bedrock;
        auto b=land.get(c);
        return Item::hasSolidCollision(b)?b:0;
    }
    bool walkableVolume(const World &land,Cell c) const {
        if(!World::inside(c) || !available(land,c) || Item::liquid(land.get(c))) return false;
        auto b=body({c[0]+.5,double(c[1]),c[2]+.5});
        bool clear=true;
        Motion::obstacles(b,{},[&](Cell p){return solid(land,p);},[&](Box wall){if(wall.overlap(b)) clear=false;});
        return clear;
    }
    std::optional<Cell> pathStep(const World &land,Cell c,int dir) const {
        auto next=horizontalNeighbor(c,dir);
        if(!walkableVolume(land,next)) {
            ++c[1];++next[1];
            if(!walkableVolume(land,c) || !walkableVolume(land,next)) return {};
        } else {
            int drop=0;
            while(!solid(land,{next[0],next[1]-1,next[2]})) {
                if(++drop>3 || !walkableVolume(land,{next[0],next[1]-1,next[2]})) return {};
                --next[1];
            }
        }
        if(!solid(land,{next[0],next[1]-1,next[2]})) return {};
        return next;
    }
    bool route(const World &land,Cell start,Cell target,int &budget) {
        struct Node {Cell cell;int cost;};
        auto estimate=[&](Cell c) {
            return std::abs(c[0]-target[0])+std::abs(c[1]-target[1])+std::abs(c[2]-target[2]);
        };
        auto priority=[&](const Node &a,const Node &b) {
            return a.cost+estimate(a.cell)>b.cost+estimate(b.cell);
        };
        std::priority_queue<Node,std::vector<Node>,decltype(priority)> open(priority);
        std::map<Cell,std::pair<int,Cell>> visited{{start,{0,start}}};
        open.push({start,0});
        Cell nearest=start;
        for(int expanded=0;!open.empty() && expanded<512 && budget>0;) {
            auto [c,cost]=open.top();open.pop();
            if(visited.find(c)->second.first!=cost) continue;
            ++expanded;--budget;
            if(estimate(c)<estimate(nearest)) nearest=c;
            if(c==target) break;
            for(int dir=0;dir<4;++dir) if(auto next=pathStep(land,c,dir)) {
                if(std::abs((*next)[0]-start[0])>35 || std::abs((*next)[2]-start[2])>35 ||
                   std::abs((*next)[1]-start[1])>12) continue;
                int nextCost=cost+1+std::abs((*next)[1]-c[1]);
                auto [it,fresh]=visited.try_emplace(*next,nextCost,c);
                if(!fresh && it->second.first<=nextCost) continue;
                it->second={nextCost,c};
                open.push({*next,nextCost});
            }
        }
        path.clear();
        for(auto c=nearest;c!=start;c=visited.find(c)->second.second) path.push_back(c);
        return !path.empty() || start==target;
    }
    // rz / tc choose ten random offsets (10 horizontal, 7 vertical).
    // Search the local walkable graph once, then choose a reachable goal.
    void wander(const World &land,worldgen::detail::JavaRandom &rng,Cell start) {
        std::vector<Cell> nodes{start};
        std::map<Cell,std::size_t> seen{{start,0}};
        std::vector<std::size_t> parents{0};
        auto lookup=[&](Cell c){return solid(land,c);};
        auto clear=[&](Cell c) {
            if(!World::inside(c) || !available(land,c) || Item::liquid(land.get(c))) return false;
            auto b=body({c[0]+.5,double(c[1]),c[2]+.5});
            bool free=true;
            Motion::obstacles(b,{},lookup,[&](Box wall){if(wall.overlap(b)) free=false;});
            return free;
        };
        for(std::size_t i=0;i<nodes.size() && nodes.size()<441;++i) {
            Cell here=nodes[i];
            for(int dir=0;dir<4;++dir) {
                Cell n=horizontalNeighbor(here,dir);
                if(std::abs(n[0]-start[0])>10 || std::abs(n[2]-start[2])>10 || !available(land,n)) continue;
                if(!clear(n)) {
                    auto above=here;++above[1];++n[1];
                    if(!clear(above) || !clear(n)) continue;
                } else {
                    for(int fall=0;fall<3 && clear({n[0],n[1]-1,n[2]});++fall) --n[1];
                }
                if(std::abs(n[1]-start[1])>7 || !lookup({n[0],n[1]-1,n[2]})) continue;
                if(seen.try_emplace(n,nodes.size()).second) {nodes.push_back(n);parents.push_back(i);}
            }
        }
        if(nodes.size()<2) return;
        double best=1e9;std::size_t target=0;
        for(int trial=0;trial<10;++trial) {
            int x=start[0]+rng.integer(21)-10,y=start[1]+rng.integer(15)-7,z=start[2]+rng.integer(21)-10;
            for(std::size_t i=1;i<nodes.size();++i) {
                auto n=nodes[i];
                double score=std::abs(n[0]-x)+std::abs(n[2]-z)+.5*std::abs(n[1]-y);
                if(land.get({n[0],n[1]-1,n[2]})==Item::Grass) score-=3;
                if(score<best) {best=score;target=i;}
            }
        }
        path.clear();
        for(;target;target=parents[target]) path.push_back(nodes[target]);
        goalTicks=200;
    }

public:
    worldgen::AnimalKind kind;
    Mob(worldgen::AnimalKind type,Vec p,float angle,std::uint64_t randomSeed,bool child=false,bool infected=false)
        :previous(p),seed(randomSeed),yaw(angle),oldYaw(angle),baby(child),villager(infected),kind(type) {
        health=maxHealth(kind);movement.body=body(p);
        if(kind==Chicken) {
            growingAge=baby?-24000:0;
            eggLayTime=worldgen::detail::JavaRandom(seed).integer(6000)+6000;
        }
    }
    Vec feet() const {return movement.feet();}
    Vec velocity() const {return movement.velocity;}
    void addImpulse(Vec delta) {for(int i=0;i<3;++i) movement.velocity[i]+=delta[i];}
    float eyeHeight() const {
        const float height=traits(kind).height*(baby?.5f:1.f);
        switch(kind) {
        case Skeleton:return 1.74f; // local mobs currently only use the normal skeleton type
        case Zombie:return baby?float(1.74f-.81):1.74f;
        case Witch:return 1.62f;
        case Spider:return .65f;
        case CaveSpider:return .45f;
        case Cow:case Mooshroom:case Chicken:case Horse:return height;
        case Sheep:return height*.95f;
        case Wolf:return height*.8f;
        default:return height*.85f;
        }
    }
    Box bounds() const {return movement.body;}
    std::uint64_t serial() const {return seed;}
    Box interpolatedBounds(float partial) const {return body(pose(partial).feet);}
    bool alive() const {return health>0;}
    bool juvenile() const {return baby;}
    bool expired() const {return culled || deathTime>=20;}
    int deathExperience(auto random) const {
        if(deathTime!=20 || !recentlyHitByPlayer()) return 0;
        if(hostile(kind)) return kind==worldgen::AnimalKind::Zombie && baby?12:5;
        return baby?0:1+random(3);
    }
    bool hurt() const {return hurtTime>0 || !alive();}
    bool burning() const {return fire>0;}
    void ignite(int ticks) {fire=std::max(fire,ticks);}
    void arrowPunch(const Arrow::Flight &shot) {shot.applyPunch(movement.velocity);}
    bool recentlyHitByPlayer() const {return recentPlayerHit>0;}
    void pushApart(Motion &other) {
        // pr queries a slightly expanded body; pk.i pushes both actors
        // horizontally without treating their boxes as solid terrain.
        auto area=other.body;
        for(int axis:{0,2}) {area.lo[axis]-=.2;area.hi[axis]+=.2;}
        if(!alive() || !area.overlap(bounds())) return;
        const auto a=feet(),b=other.feet();
        const double dx=b[0]-a[0],dz=b[2]-a[2];
        const double length=std::max(std::abs(dx),std::abs(dz));
        if(length<.01) return;
        const double root=std::sqrt(length),factor=.05*std::min(1.,1/root)/root;
        other.velocity[0]+=dx*factor;other.velocity[2]+=dz*factor;
        movement.velocity[0]-=dx*factor;movement.velocity[2]-=dz*factor;
    }
    float dying(float partial) const {return alive()?0.f:std::clamp((deathTime+partial)/20.f,0.f,1.f);}
    bool attack(float damage,Vec from,bool sprint,bool environmental=false,bool aggroPlayer=true,bool sourceKnockback=true) {
        if(!alive()) return false;
        const float reduction=kind==Zombie && !environmental?23.f/25.f:1.f;
        if(invulnerable>10) {
            if(damage<=lastDamage) return false;
            health=std::max(0.f,health-(damage-lastDamage)*reduction);
        } else {
            health=std::max(0.f,health-damage*reduction);
            hurtTime=10;invulnerable=20;
            auto p=feet();
            double dx=p[0]-from[0],dz=p[2]-from[2],len=std::hypot(dx,dz);
            if(!environmental && sourceKnockback && len>1.e-4) {
                const double force=sprint?.9:.4;
                movement.velocity[0]=movement.velocity[0]*.5+dx/len*force;
                movement.velocity[1]=std::min(.4,movement.velocity[1]*.5+.4);
                movement.velocity[2]=movement.velocity[2]*.5+dz/len*force;
            }
            path.clear();grazeTicks=0;goalTicks=0;
        }
        lastDamage=damage;
        if(!environmental && aggroPlayer) recentPlayerHit=100;
        if((kind==Zombie || kind==Skeleton || spider(kind)) && !environmental && aggroPlayer) {
            tracking=true;unseen=0;repath=0;
        }
        return true;
    }
    void tick(World &land,Vec player,bool playerVisible,const auto &sound) {
        tick(land,player,playerVisible,sound,Combat{},[](Melee){});
    }
    void tick(World &land,Vec player,bool playerVisible,const auto &sound,const Combat &combat,const auto &hitPlayer) {
        previous=feet();oldYaw=yaw;oldHead=head;oldPitch=pitch;oldAmount=amount;oldWing=wing;
        auto c=blockAt(previous);
        if(!available(land,c)) return;
        if(recentPlayerHit) --recentPlayerHit;
        if(hurtTime) --hurtTime;
        if(invulnerable) --invulnerable;
        if(!alive()) {
            ++deathTime;
            movement.tick([&](Cell p){return solid(land,p);},0,0,yaw,false,false,false,Motion::Medium::Air);
            return;
        }
        worldgen::detail::JavaRandom rng(seed+std::uint64_t(++age)*0x9e3779b97f4a7c15ULL);
        const auto t=traits(kind);
        const bool crawler=spider(kind);
        const double eyeHeight=this->eyeHeight();
        if(air.tick(Breathing::eyesInWater(land,{previous[0],previous[1]+eyeHeight,previous[2]}),
                    false,0,[&](int n){return rng.integer(n);})) {
            if(combat.drowning) combat.drowning(previous,movement.velocity);
            const bool impact=invulnerable<=10;
            if(attack(2,previous,false,true) && impact) {
                if(const auto *event=hurtSound(kind,alive())) sound(event,1.f);
            }
            if(!alive()) return;
        }
        const double px=player[0]-previous[0],pz=player[2]-previous[2],py=player[1]+combat.targetEye-previous[1]-eyeHeight;
        const bool nearby=playerVisible && px*px+py*py+pz*pz<t.watch*t.watch;
        auto below=Cell{c[0],c[1]-1,c[2]};
        auto grass=[&] {return land.get(c)==Item::TallGrass || land.get(below)==Item::Grass;};
        const auto liquid=land.get(c);
        const auto medium=Item::water(liquid)?Motion::Medium::Water:Item::lava(liquid)?Motion::Medium::Lava:Motion::Medium::Air;
        bool swimming=medium!=Motion::Medium::Air;
        if(medium==Motion::Medium::Water) fire=0;
        else if(fire) {
            if(fire%20==0 && attack(1,previous,false,true))
                if(const auto *event=hurtSound(kind,alive())) sound(event,1);
            --fire;
            if(!alive()) return;
        }
        double playerRange=distanceSquared(player,previous);
        bool sight=false;
        if((kind==Zombie || kind==Skeleton || crawler) && combat.light) {
            const bool archer=kind==Skeleton;
            // we / vv / ps: sunlight (adults), wet extinguishing, hostile despawn.
            if(medium!=Motion::Medium::Water) {
                const int dim=Daylight::reduction(combat.time);
                Cell outdoors{c[0],int(std::round(previous[1])),c[2]};
                if(!crawler && !baby && dim<4 && combat.light->seesSky(outdoors)) {
                    auto eye=blockAt({previous[0],previous[1]+eyeHeight,previous[2]});
                    const float bright=Daylight::brightness(combat.light->level(eye,dim));
                    if(bright>.5f && rng.unitFloat()*30.f<(bright-.4f)*2.f) fire=std::max(fire,160);
                }
            }
            if(playerRange<=32*32) despawnAge=0;
            else if(playerRange>128*128 || (++despawnAge>600 && rng.integer(800)==0)) {culled=true;return;}
            if(swingTime) --swingTime;
            if(attackDelay) --attackDelay;
            if(repath) --repath;
            const int follow=archer || crawler?16:35;
            if(combat.targetable && playerRange<=follow*follow) {
                const Vec eye{previous[0],previous[1]+eyeHeight,previous[2]};
                const Vec targetEye{player[0],player[1]+combat.targetEye,player[2]};
                sight=!pickBlock(land,eye,targetEye,BlockPick::LineOfSight);
                const bool bright=crawler && combat.light->atLeast(blockAt(eye),12,Daylight::reduction(combat.time));
                if(crawler && tracking && age%3==0 && bright && rng.integer(100)==0) {
                    tracking=false;path.clear();
                }
                if(sight && !tracking && !bright && age%3==0 && rng.integer(10)==0) {
                    tracking=true;repath=0;goalTicks=0;path.clear();
                }
                if(tracking) {
                    if(sight) unseen=0;
                    else if(++unseen>60) {tracking=false;path.clear();}
                }
                if(tracking) {
                    bool stop=false;
                    if(archer) {
                        visibleTicks=sight?std::min(20,visibleTicks+1):0;
                        stop=playerRange<=225 && visibleTicks>=20;
                        if(stop) path.clear();
                        const float ratio=float(std::sqrt(playerRange))/15.f;
                        const int delay=int(std::floor(ratio*40.f+20.f));
                        // sa.e: an occluded shot at zero waits until the next
                        // tick to restart its interval.
                        if(--bowTimer==0) {
                            if(playerRange<=225 && sight) {
                                bowTimer=delay;
                                if(combat.arrows) {
                                    auto shot=Arrow::Flight::skeleton(eye,player,combat.targetHeight,std::clamp(ratio,.1f,1.f),
                                                                    combat.difficulty,seed,rng.longBits(),rng);
                                    if(shot) {combat.arrows->push_back(std::move(*shot));sound("random.bow",1);}
                                }
                            }
                        } else if(bowTimer<0) bowTimer=delay;
                    }
                    const auto goal=blockAt(player);
                    if(!stop && !leaping && !repath && combat.pathBudget && *combat.pathBudget>0 &&
                       (path.empty() || goal!=lastGoal || movement.blocked || rng.unitFloat()<.05f)) {
                        const bool found=route(land,c,goal,*combat.pathBudget);
                        repath=4+rng.integer(7)+(playerRange>1024?10:playerRange>256?5:0)+(found?0:15);
                        lastGoal=goal;
                    }
                    const float reach=(baby?.6f:1.2f);
                    if(crawler && !leaping && movement.grounded && age%3==0 && playerRange>=4 && playerRange<=16 &&
                       rng.integer(5)==0) {
                        // rh: add 0.4 along the target bearing plus 0.2 of
                        // the old horizontal motion, then set vertical speed.
                        const auto length=float(std::sqrt(px*px+pz*pz));
                        if(length>1.e-5) {
                            movement.velocity[0]+=px/length*.5*.8f+movement.velocity[0]*.2f;
                            movement.velocity[2]+=pz/length*.5*.8f+movement.velocity[2]*.2f;
                            movement.velocity[1]=.4f;leaping=true;
                        }
                    }
                    // A fallback climb route can exist even if a solid
                    // wall seals off the goal. Don't attack through it.
                    if(crawler && !leaping && sight && playerRange<=4.f+.6f && !attackDelay) {
                        attackDelay=20;
                        const int poison=kind==CaveSpider?(combat.difficulty==2?140:combat.difficulty==3?300:0):0;
                        hitPlayer(Melee{previous,combat.difficulty==3?3.f:2.f,0,poison});
                    }
                    if(!crawler && !archer && sight && playerRange<=reach*reach+.6f && !attackDelay) {
                        attackDelay=20;swingTime=6;
                        const int ignite=fire && rng.unitFloat()<combat.difficulty*.3f?40*combat.difficulty:0;
                        hitPlayer(Melee{previous,zombieDamage(combat.difficulty),ignite});
                    }
                }
            } else if(tracking) {tracking=false;path.clear();}
            if(archer && !tracking) {bowTimer=-1;visibleTicks=0;}
        }
        // qy and tv: a grazing sheep stops its path, eats at tick 4, and
        // replaces only tall grass or the grass block beneath its feet.
        if(kind==Sheep) {
            if(grazeTicks) {
                if(--grazeTicks==4) {
                    if(land.get(c)==Item::TallGrass) land.editBlock(c,Item::Air);
                    else if(land.get(below)==Item::Grass) land.editBlock(below,Item::Dirt);
                }
            } else if(age%3==0 && !swimming && movement.grounded && rng.integer(1000)==0 && grass()) {
                grazeTicks=40;path.clear();watchTicks=0;
            }
        }
        if(!tracking && !grazeTicks && path.empty() && age%3==0 && movement.grounded && rng.integer(120)==0)
            wander(land,rng,c);
        if(goalTicks>0 && --goalTicks==0) path.clear();
        if(hopTicks>0) --hopTicks;
        bool walking=false,stepUp=false;
        while(!path.empty()) {
            auto [x,y,z]=path.back();
            const double dx=x+.5-previous[0],dz=z+.5-previous[2];
            if(dx*dx+dz*dz<.14*.14 && std::abs(y-previous[1])<.65) {path.pop_back();continue;}
            walking=true;stepUp=y-previous[1]>.45;
            yaw=turn(yaw,degrees(std::atan2(dz,dx))-90,30);
            break;
        }
        // sx: if the ground navigator has no route, the spider goes toward
        // the tracked goal and uses the preceding horizontal collision as a ladder.
        if(crawler && tracking && !walking && px*px+pz*pz>t.width*t.width) {
            walking=true;yaw=turn(yaw,degrees(std::atan2(pz,px))-90,30);
        }
        // ri / ry: watch a nearby player for 40–79 ticks, or look idly
        // in a random direction for 20–39. These affect the head only.
        if(watchTicks>0) --watchTicks;
        if(watchingPlayer && !nearby) watchTicks=0;
        if(!grazeTicks && !watchTicks && age%3==0 && rng.unitFloat()<.02f) {
            watchingPlayer=nearby;
            watchTicks=nearby?40+rng.integer(40):20+rng.integer(20);
            lookAngle=float(rng.unit()*360);
        }
        float desiredHead=tracking?degrees(std::atan2(pz,px))-90:
                          watchTicks?(watchingPlayer?degrees(std::atan2(pz,px))-90:lookAngle):yaw;
        head=turn(head,std::clamp(std::remainder(desiredHead-yaw,360.f),-75.f,75.f),10);
        pitch=turn(pitch,tracking || (watchTicks && watchingPlayer)?-degrees(std::atan2(py,std::hypot(px,pz))):0,10);
        bool jump=swimming?rng.unitFloat()<.8f:walking && stepUp;
        if(kind==Rabbit && !swimming && walking && movement.grounded && !hopTicks) {
            hopTicks=stepUp?8:12;
            movement.velocity[1]=stepUp?.5:.3;
            sound("mob.rabbit.hop",.45f);
        }
        const float speed=walking && !grazeTicks && !leaping && (kind!=Rabbit || hopTicks || swimming)?t.speed*(baby?1.5f:1.f):0.f;
        movement.tick([&](Cell p){return solid(land,p);},0,crawler?(speed>0?1.f:0.f):speed*4,yaw,
                      jump && !leaping,false,false,medium,.6f,crawler && movement.blocked,crawler?t.speed:-1.f);
        if(leaping && (movement.grounded || swimming)) leaping=false;
        if(movement.blocked && movement.grounded && !stepUp && !crawler) {path.clear();if(tracking) repath=0;}
        auto p=feet();
        const float moved=float(std::hypot(p[0]-previous[0],p[2]-previous[2]));
        amount+=(std::min(1.f,moved*4)-amount)*.4f;phase+=amount;
        if(kind==Chicken) {
            // ph grows the chick before tn checks whether it can lay an egg.
            if(growingAge<0 && ++growingAge==0) {baby=false;movement.body=body(p);}
            wing=std::clamp(wing+(movement.grounded?-.3f:1.2f),0.f,1.f);
            if(!movement.grounded) flapSpeed=1;
            flapSpeed*=.9f;wingPhase+=flapSpeed*2;
            if(!movement.grounded && movement.velocity[1]<0) movement.velocity[1]*=.6;
            if(!baby && --eggLayTime<=0) {
                const float a=rng.unitFloat(),b=rng.unitFloat();
                if(combat.eggLaid) combat.eggLaid(p,1.f+(a-b)*.2f);
                eggLayTime=rng.integer(6000)+6000;
            }
        }
        if(rng.integer(1000)<idleSound++) {idleSound=-80;if(t.voice) sound(t.voice,.5f);}
    }
    AnimalPose pose(float partial) const {
        const auto mix=[partial](double a,double b){return std::lerp(a,b,partial);};
        auto pos=feet();
        for(int i=0;i<3;++i) pos[i]=mix(previous[i],pos[i]);
        const float graze=grazeTicks<=0?0.f:std::clamp(std::min(40-grazeTicks,grazeTicks)*.25f,0.f,1.f);
        const float step=grazeTicks>4 && grazeTicks<=36?
            36.f+degrees(.21991149f)*std::sin((grazeTicks-4-partial)*28.7f/32):36.f;
        return {kind,pos,float(mix(oldYaw,yaw)),float(mix(oldHead,head)),
                graze>0?step:float(mix(oldPitch,pitch)),phase-amount*(1-partial),float(mix(oldAmount,amount)),graze,
                (std::sin(wingPhase)+1)*float(mix(oldWing,wing)),hopTicks?std::sin(float((12-hopTicks)+partial)/12*std::numbers::pi_v<float>):0.f,
                age+partial,swingTime?std::clamp((6-swingTime+partial)/6.f,0.f,1.f):0.f,baby,villager,fire>0};
    }
    QJsonArray save() const {
        auto p=feet();auto v=movement.velocity;
        QJsonArray out{int(kind),p[0],p[1],p[2],yaw,QString::number(seed),age,v[0],v[1],v[2],grazeTicks,health,deathTime};
        if(kind==Zombie || kind==Skeleton || spider(kind))
            out.append(QJsonObject{{"baby",baby},{"villager",villager},{"fire",fire},{"delay",attackDelay},
            {"invulnerable",invulnerable},{"hurt",hurtTime},{"lastDamage",lastDamage},{"despawnAge",despawnAge},
            {"tracking",tracking},{"unseen",unseen},{"bowTimer",bowTimer},{"visibleTicks",visibleTicks},
            {"recentPlayerHit",recentPlayerHit}});
        else if(fire || recentPlayerHit) out.append(QJsonObject{{"fire",fire},{"recentPlayerHit",recentPlayerHit}});
        if(spider(kind) || kind==Chicken || air.ticks!=Breathing::full) {
            auto flags=out.size()==14?out.takeAt(13).toObject():QJsonObject{};
            if(spider(kind)) {flags["climbing"]=movement.blocked;flags["leaping"]=leaping;}
            if(kind==Chicken) {flags["growingAge"]=growingAge;flags["eggLayTime"]=eggLayTime;}
            flags["air"]=air.ticks;
            out.append(flags);
        }
        return out;
    }
    static std::optional<Mob> restore(QJsonArray a) {
        if(a.size()!=11 && a.size()!=13 && a.size()!=14) return {};
        int id=a[0].toInt();
        if(id<0 || id>255 || traits(worldgen::AnimalKind(id)).height<=0) return {};
        Vec p{a[1].toDouble(),a[2].toDouble(),a[3].toDouble()};
        if(std::abs(p[0])>30000000 || std::abs(p[2])>30000000 || p[1]<-64 || p[1]>4096) return {};
        bool ok=false;auto seed=a[5].toString().toULongLong(&ok);
        if(!ok) return {};
        auto z=a.size()==14?a.at(13).toObject():QJsonObject{};
        Mob mob(worldgen::AnimalKind(id),p,std::remainder(a[4].toDouble(),360.),seed,
                (id==int(Zombie) && z["baby"].toBool()) || (id==int(Chicken) && z["growingAge"].toInt()<0),
                id==int(Zombie) && z["villager"].toBool());
        if(mob.kind==Chicken) {
            mob.growingAge=std::clamp(z["growingAge"].toInt(),-24000,0);
            mob.eggLayTime=std::clamp(z["eggLayTime"].toInt(mob.eggLayTime),1,11999);
        }
        mob.age=std::clamp(a[6].toInt(),0,1'000'000'000);
        for(int i=0;i<3;++i) mob.movement.velocity[i]=std::clamp(a[7+i].toDouble(),-4.,4.);
        mob.grazeTicks=std::clamp(a[10].toInt(),0,40);
        mob.air.restore(z["air"].toInt(Breathing::full));
        if(a.size()>=13) {
            mob.health=float(std::clamp(a[11].toDouble(maxHealth(mob.kind)),0.,double(maxHealth(mob.kind))));
            mob.deathTime=std::clamp(a[12].toInt(),0,20);
        }
        mob.fire=std::clamp(z["fire"].toInt(),0,160);
        mob.attackDelay=std::clamp(z["delay"].toInt(),0,20);
        mob.invulnerable=std::clamp(z["invulnerable"].toInt(),0,20);
        mob.hurtTime=std::clamp(z["hurt"].toInt(),0,10);
        mob.lastDamage=float(std::clamp(z["lastDamage"].toDouble(),0.,1024.));
        mob.despawnAge=std::clamp(z["despawnAge"].toInt(),0,12000);
        mob.tracking=z["tracking"].toBool();
        mob.unseen=std::clamp(z["unseen"].toInt(),0,60);
        mob.bowTimer=std::clamp(z["bowTimer"].toInt(-1),-1,120);
        mob.visibleTicks=std::clamp(z["visibleTicks"].toInt(),0,20);
        mob.recentPlayerHit=std::clamp(z["recentPlayerHit"].toInt(),0,100);
        if(spider(mob.kind)) {
            mob.movement.blocked=z["climbing"].toBool();
            mob.leaping=z["leaping"].toBool();
        }
        return mob;
    }
};

namespace PassiveSpawn {
constexpr int interval=400, radius=8, cap=10;
inline bool insideBorder(Cell c) {
    return c[0]>=-30'000'000 && c[0]<30'000'000 && c[2]>=-30'000'000 && c[2]<30'000'000;
}
inline bool atLeast24(Vec feet,Vec player,Cell worldSpawn) {
    const Vec spawn{double(worldSpawn[0]),double(worldSpawn[1]),double(worldSpawn[2])};
    return distanceSquared(feet,player)>=576 && distanceSquared(feet,spawn)>=576;
}
inline Cell columnStart(const World &world,Chunk chunk,worldgen::detail::JavaRandom &random) {
    const int x=chunk.first*16+random.integer(16),z=chunk.second*16+random.integer(16);
    int height=world.cachedHeightBound(chunk);
    while(height>0 && !VanillaLight::opacity(world.get({x,height-1,z}))) --height;
    // adt rounds one past amy.f up to the next section; plants and glass
    // with zero opacity do not raise amy.f.
    return {x,random.integer((height+16)&~15),z};
}
inline bool onGround(const World &world,Cell c,worldgen::AnimalKind kind) {
    if(c[1]<=0 || !World::inside(c) || !insideBorder(c) || !world.cached(chunkAt(c))) return false;
    const auto floor=world.get({c[0],c[1]-1,c[2]}),at=world.get(c);
    // Every implemented member of pt.b uses tm's grass check, except tr
    // (mooshroom), which uses mycelium.
    const bool support=hostile(kind)?VanillaLight::normalCube(floor) && floor!=Item::Bedrock:
                         floor==(kind==Mooshroom?Item::Mycelium:Item::Grass);
    return support &&
           !VanillaLight::normalCube(at) && !Item::liquid(at) &&
           !VanillaLight::normalCube(world.get({c[0],c[1]+1,c[2]}));
}
// vv.n_: first the raw sky channel, then the time-adjusted combined light.
inline bool hostileLight(EntityLight &light,Cell c,worldgen::detail::JavaRandom &rng,int time) {
    if(light.atLeast(c,rng.integer(32)+1,0,false)) return false;
    return !light.atLeast(c,rng.integer(8)+1,Daylight::reduction(time));
}
inline bool clear(const World &world,const Box &bounds) {
    const auto lo=blockAt(bounds.lo),hi=blockAt(bounds.hi);
    for(int x=lo[0];x<=hi[0];++x) for(int z=lo[2];z<=hi[2];++z) {
        if(!world.cached({x>>4,z>>4})) return false;
        for(int y=lo[1];y<=hi[1];++y)
            if(Item::liquid(world.get({x,y,z}))) return false; // adm.d: tests material, not rendered fluid height
    }
    bool collision=false;
    Motion::obstacles(bounds,{},[&](Cell c) {
                          auto b=world.cached(chunkAt(c))?world.get(c):Block(Item::Bedrock);
                          return Item::hasSolidCollision(b)?b:Block(Item::Air);
                      },
                      [&](const Box &block) {collision|=bounds.overlap(block);});
    return !collision;
}
}

// Chunk population records are consumed once. Live mobs are indexed by their
// current chunk, independently of where they spawned or when terrain is evicted.
class Herd {
    std::set<Chunk> scanned,spawned;
    std::map<Chunk,std::vector<Mob>> mobs;
    worldgen::detail::JavaRandom runtimeRandom{0};
    std::uint64_t nextRuntimeMob=0;
    int spawnPhase=0;
    bool wasPeaceful=false;

    bool unoccupied(const Box &candidate,Chunk key) const {
        for(int x=key.first-1;x<=key.first+1;++x) for(int z=key.second-1;z<=key.second+1;++z) {
            auto it=mobs.find({x,z});
            if(it==mobs.end()) continue;
            for(const auto &mob:it->second) if(candidate.overlap(mob.bounds())) return false;
        }
        return true;
    }
    void spawnPass(World &world,Vec player,Cell worldSpawn,std::uint64_t seed,Chunk center,int activeRadius,
                   EntityLight &light,bool monsters,int time) {
        using namespace PassiveSpawn;
        int count=0;
        // adm counts active creatures across the loaded region, not just
        // the chunks where this pass may spawn. The 17x17 cap includes the border.
        for(int x=center.first-activeRadius;x<=center.first+activeRadius;++x)
            for(int z=center.second-activeRadius;z<=center.second+activeRadius;++z) {
                const Chunk key{x,z};
                if(!world.cached(key)) continue;
                if(auto it=mobs.find(key);it!=mobs.end())
                    for(const auto &mob:it->second) count+=hostile(mob.kind)==monsters;
            }
        if(count>(monsters?70:cap)) return;
        auto &rng=runtimeRandom;
        const int candidates=std::min(activeRadius,radius-1);
        auto step=[&](int bound) {int a=rng.integer(bound);return a-rng.integer(bound);};
        auto ownerOf=[monsters](int biome) {return monsters?worldgen::monsterTableOwner(biome):worldgen::animalTableOwner(biome);};
        for(int dx=-candidates;dx<=candidates;++dx) for(int dz=-candidates;dz<=candidates;++dz) {
            const Chunk key{center.first+dx,center.second+dz};
            if(!insideBorder({key.first*16,0,key.second*16}) || !world.cached(key)) continue;
            const auto start=columnStart(world,key,rng);
            if(VanillaLight::normalCube(world.get(start))) continue;
            int placed=0,packLimit=4;
            for(int group=0;group<3 && placed<packLimit;++group) {
                auto c=start;
                const worldgen::AnimalSpawnEntry *selected=nullptr;
                int owner=-1;
                bool baby=false,villager=false,initialized=false;
                for(int attempt=0;attempt<4 && placed<packLimit;++attempt) {
                    c[0]+=step(6);c[1]+=step(1);c[2]+=step(6);
                    if(!insideBorder(c) || !world.cached(chunkAt(c))) continue;
                    const Vec feet{double(c[0])+.5,double(c[1]),double(c[2])+.5};
                    if(!atLeast24(feet,player,worldSpawn)) continue;
                    const int biome=world.biomeId(c[0],c[2]);
                    auto list=monsters?worldgen::monsterTable(biome):worldgen::animalTable(biome);
                    if(!selected) {
                        if(list.empty()) break;
                        int total=0;
                        for(auto entry:list) total+=entry.weight;
                        int weight=rng.integer(total);
                        for(const auto &entry:list) if((weight-=entry.weight)<0) {selected=&entry;break;}
                        owner=ownerOf(biome);
                    }
                    if(monsters && selected->kind!=Zombie && selected->kind!=Skeleton && selected->kind!=Spider) break;
                    // The same spawn entry must still be present across a
                    // biome boundary (le.a tests the list-entry identity).
                    if(ownerOf(biome)!=owner) continue;
                    if(!onGround(world,c,selected->kind)) continue;
                    const float yaw=rng.unitFloat()*360.f;
                    if(monsters?!hostileLight(light,c,rng,time):!light.atLeast(c,9)) continue;
                    const auto mobSeed=seed^(0xef765a5ae38bd59fULL*(nextRuntimeMob+1));
                    // we.a samples each pack's two flags only after the first
                    // adult-sized spawn collision check passes.
                    Mob adult(selected->kind,feet,yaw,mobSeed);
                    if(!clear(world,adult.bounds()) || !unoccupied(adult.bounds(),chunkAt(c))) continue;
                    if(selected->kind==Zombie && !initialized) {
                        baby=rng.unitFloat()<.05f;villager=rng.unitFloat()<.05f;initialized=true;
                    }
                    Mob mob(selected->kind,feet,yaw,mobSeed,baby,villager);
                    packLimit=mob.kind==Horse?6:mob.kind==Wolf?8:4;
                    mobs[chunkAt(c)].push_back(std::move(mob));
                    ++nextRuntimeMob;
                    ++placed;
                }
            }
        }
    }
public:
    void hatchChickens(Vec at,float yaw,int count,std::uint64_t seed) {
        // wz bypasses the natural spawn caps, gamerule and collision checks.
        auto &chunk=mobs[chunkAt(at)];
        for(int i=0;i<count;++i) {
            const auto serial=seed^(0xef765a5ae38bd59fULL*++nextRuntimeMob);
            chunk.emplace_back(Chicken,at,yaw,serial,true);
        }
    }
    int cagePopulation(const World &world,Cell cell,worldgen::AnimalKind kind) const {
        Box area{{cell[0]-4.,cell[1]-4.,cell[2]-4.},{cell[0]+5.,cell[1]+5.,cell[2]+5.}};
        int count=0;
        visit(*this,{cell[0]+.5,cell[1]+.5,cell[2]+.5},1,[&](const Mob &mob) {
            // adm's class query includes subclasses: vm extends wc.
            if((mob.kind==kind || (kind==Spider && mob.kind==CaveSpider)) &&
               world.cached(chunkAt(mob.feet())) && area.overlap(mob.bounds())) ++count;
        });
        return count;
    }
    bool spawnFromCage(World &world,worldgen::AnimalKind kind,Vec feet,float yaw,
                       const Box *player,int time,int difficulty,EntityLight &light,
                       worldgen::detail::JavaRandom &rng,std::uint64_t seed) {
        using namespace PassiveSpawn;
        const auto c=blockAt(feet);
        if(!World::inside(c) || !insideBorder(c) || !world.cached(chunkAt(c))) return false;
        if(hostile(kind)) {
            if(!difficulty || !hostileLight(light,c,rng,time)) return false;
        } else if(world.get({c[0],c[1]-1,c[2]})!=Item::Grass || !light.atLeast(c,9,Daylight::reduction(time))) {
            return false; // tm.bR: Pig uses grass and world light here.
        }
        const auto serial=seed^(0xef765a5ae38bd59fULL*(nextRuntimeMob+1));
        Mob adult(kind,feet,yaw,serial);
        const auto bounds=adult.bounds();
        if((player && player->overlap(bounds)) || !clear(world,bounds) || !unoccupied(bounds,chunkAt(c))) return false;
        if(kind==Zombie) {
            // Each cage spawn invokes we.a with a fresh group record.
            const bool baby=rng.unitFloat()<.05f;
            const bool villager=rng.unitFloat()<.05f;
            adult=Mob(kind,feet,yaw,serial,baby,villager);
        }
        mobs[chunkAt(c)].push_back(std::move(adult));
        ++nextRuntimeMob;
        return true;
    }
    void tick(World &world,Vec player,bool visible,std::uint64_t seed,Cell worldSpawn,
              int distance,bool spawning,bool peaceful,const auto &sound) {
        tick(world,player,visible,seed,worldSpawn,distance,spawning,peaceful?0:2,0,false,sound,
             [](Melee){},[](Mob&){});
    }
    void tick(World &world,Vec player,bool visible,std::uint64_t seed,Cell worldSpawn,
              int distance,bool spawning,int difficulty,int time,bool targetable,const auto &sound,
              const auto &hitPlayer,const auto &onDeath,std::vector<Arrow::Flight> *arrows=nullptr,
              float targetHeight=1.8f,float targetEye=1.62f,const std::function<void(Vec,Vec)> &drowning={},
              const std::function<void(const Mob &)> &finishDeath={},const std::function<void(Vec,float)> &eggLaid={}) {
        auto [cx,cz]=chunkAt(player);
        if(world.remote()) return;
        if(!difficulty && !wasPeaceful) {
            for(auto it=mobs.begin();it!=mobs.end();) {
                std::erase_if(it->second,[](const Mob &mob){return hostile(mob.kind);});
                if(it->second.empty()) it=mobs.erase(it);else ++it;
            }
        }
        wasPeaceful=!difficulty;
        const bool spawnTick=spawnPhase==0 && spawning && visible;
        spawnPhase=(spawnPhase+1)%PassiveSpawn::interval;
        const int activeRadius=std::min(PassiveSpawn::radius,distance+1);
        for(int x=cx-activeRadius;x<=cx+activeRadius;++x) for(int z=cz-activeRadius;z<=cz+activeRadius;++z) {
            Chunk key{x,z};
            if(!world.cached(key)) continue;
            if(world.natural() && scanned.insert(key).second) {
                auto records=world.animals(key);
                if(!records.empty()) spawned.insert(key);
                unsigned ordinal=0;
                for(auto spawn:records) {
                    auto hash=seed^(std::uint64_t(spawn.x)*341873128712ULL)^(std::uint64_t(spawn.z)*132897987541ULL)^++ordinal;
                    mobs[key].emplace_back(spawn.kind,Vec{spawn.x+.5,double(spawn.y),spawn.z+.5},spawn.yaw,hash);
                }
            }
        }
        EntityLight light(world);
        if(spawning && visible && difficulty) spawnPass(world,player,worldSpawn,seed,{cx,cz},activeRadius,light,true,time);
        if(spawnTick) spawnPass(world,player,worldSpawn,seed,{cx,cz},activeRadius,light,false,time);
        int pathBudget=2048;
        const Combat combat{&light,time,difficulty,targetable,&pathBudget,arrows,targetHeight,targetEye,drowning,eggLaid};
        std::vector<Mob> crossing;
        for(int x=cx-activeRadius;x<=cx+activeRadius;++x) for(int z=cz-activeRadius;z<=cz+activeRadius;++z) {
            Chunk key{x,z};
            if(!world.cached(key)) continue;
            auto it=mobs.find(key);
            if(it==mobs.end()) continue;
            for(auto current=it->second.begin();current!=it->second.end();) {
                auto &mob=*current;
                if(!difficulty && hostile(mob.kind)) {current=it->second.erase(current);continue;}
                const auto p=mob.feet();
                double dx=p[0]-player[0],dy=p[1]-player[1],dz=p[2]-player[2];
                double range=dx*dx+dy*dy+dz*dz;
                const bool alive=mob.alive();
                const bool wasExpired=mob.expired();
                if(range<=128*128 || hostile(mob.kind)) mob.tick(world,player,visible,[&](const char *event,float volume) {
                    if(range<16*16) sound(event,volume*(1-float(std::sqrt(range)/16)));
                },combat,hitPlayer);
                if(alive && !mob.alive()) onDeath(mob);
                if(!wasExpired && mob.expired() && finishDeath) finishDeath(mob);
                if(mob.expired() || mob.feet()[1]<-64) current=it->second.erase(current);
                else if(chunkAt(mob.feet())!=key) {
                    crossing.push_back(std::move(mob));
                    current=it->second.erase(current);
                } else ++current;
            }
            if(it->second.empty()) mobs.erase(it);
        }
        for(auto &mob:crossing) mobs[chunkAt(mob.feet())].push_back(std::move(mob));
    }
    template<class Self,class Visitor>
    static void visit(Self &self,Vec eye,int distance,const Visitor &draw) {
        auto [cx,cz]=chunkAt(eye);int radius=std::min(distance,4);
        for(int x=cx-radius;x<=cx+radius;++x) for(int z=cz-radius;z<=cz+radius;++z) {
            auto it=self.mobs.find({x,z});
            if(it==self.mobs.end()) continue;
            for(auto &mob:it->second) {
                auto p=mob.feet();
                double dx=p[0]-eye[0],dy=p[1]-eye[1],dz=p[2]-eye[2];
                if(dx*dx+dy*dy+dz*dz<=64*64) draw(mob);
            }
        }
    }
    void visible(Vec eye,int distance,const auto &draw) const {visit(*this,eye,distance,draw);}
    void inChunk(Chunk chunk,const auto &visit) const {
        if(auto it=mobs.find(chunk);it!=mobs.end()) for(const auto &mob:it->second) visit(mob);
    }
    void nearBlast(Vec center,const auto &hit) {visit(*this,center,1,hit);}
    void pushPlayer(Motion &player) {
        visit(*this,player.feet(),1,[&](Mob &mob){mob.pushApart(player);});
    }
    struct ArrowTarget {Mob *mob=nullptr;double distance=0;};
    std::optional<ArrowTarget> arrowTarget(Vec start,Vec end,std::optional<std::uint64_t> omit) {
        std::optional<ArrowTarget> result;
        auto [ax,az]=chunkAt(start);auto [bx,bz]=chunkAt(end);
        for(int x=std::min(ax,bx)-1;x<=std::max(ax,bx)+1;++x) for(int z=std::min(az,bz)-1;z<=std::max(az,bz)+1;++z) {
            const auto it=mobs.find({x,z});
            if(it==mobs.end()) continue;
            for(auto &mob:it->second) if(mob.alive() && (!omit || mob.serial()!=*omit))
                if(auto t=Arrow::entityIntercept(mob.bounds(),start,end);t && (!result || *t<result->distance))
                    result=ArrowTarget{&mob,*t};
        }
        return result;
    }
    Mob *target(Vec eye,Vec direction,double limit,float partial) {
        Mob *selected=nullptr;
        visit(*this,eye,1,[&](Mob &mob) {
            if(!mob.alive()) return;
            if(auto near=pickEntity(mob.interpolatedBounds(partial),eye,direction,limit)) {
                limit=*near;selected=&mob;
            }
        });
        return selected;
    }
    QJsonObject save() const {
        QJsonArray chunks,entities;
        for(auto [x,z]:spawned) chunks.append(QJsonArray{x,z});
        for(const auto &[_,group]:mobs) for(const auto &mob:group) entities.append(mob.save());
        return {{"chunks",chunks},{"entities",entities},{"spawnPhase",spawnPhase},
                {"spawnRandom",qint64(runtimeRandom.rawState())},{"spawnSerial",QString::number(nextRuntimeMob)}};
    }
    void restore(const QJsonObject &state,std::uint64_t seed=0) {
        scanned.clear();spawned.clear();mobs.clear();
        wasPeaceful=false;
        spawnPhase=std::clamp(state.value("spawnPhase").toInt(),0,PassiveSpawn::interval-1);
        runtimeRandom=worldgen::detail::JavaRandom(seed);
        const auto savedRandom=state.value("spawnRandom").toInteger(-1);
        if(savedRandom>=0 && savedRandom<(1LL<<48)) runtimeRandom.restoreRawState(savedRandom);
        nextRuntimeMob=state.value("spawnSerial").toString().toULongLong();
        for(const auto &entry:state.value("chunks").toArray()) {
            auto a=entry.toArray();
            if(a.size()!=2) continue;
            int x=a[0].toInt(),z=a[1].toInt();
            if(std::abs(double(x))>1875001 || std::abs(double(z))>1875001) continue;
            scanned.emplace(x,z);spawned.emplace(x,z);
        }
        for(const auto &entry:state.value("entities").toArray()) if(auto mob=Mob::restore(entry.toArray()))
            mobs[chunkAt(mob->feet())].push_back(std::move(*mob));
    }
};
}
