#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace Particle {
using Position=std::array<double,3>;

// cy and gr: values on the 1.8.9 (protocol 47) wire.
enum Type : int {
    Explosion=0,LargeExplosion=1,HugeExplosion=2,FireworkSpark=3,Bubble=4,Splash=5,Wake=6,Suspended=7,DepthSuspend=8,Critical=9,MagicCritical=10,Smoke=11,LargeSmoke=12,
    Spell=13,InstantSpell=14,MobSpell=15,AmbientSpell=16,WitchSpell=17,DripWater=18,DripLava=19,
    AngryVillager=20,HappyVillager=21,TownAura=22,Note=23,Portal=24,EnchantmentTable=25,
    Flame=26,LavaPop=27,Footstep=28,Cloud=29,RedDust=30,Snowball=31,SnowShovel=32,Slime=33,Heart=34,Barrier=35,
    ItemCrack=36,BlockCrack=37,BlockDust=38,Droplet=39,MobAppearance=41
};
struct FireworkStar {
    int type=0;
    bool trail=false,flicker=false;
    std::vector<std::uint32_t> colors,fadeColors;
};
constexpr int arguments(int id) {return id==ItemCrack?2:id==BlockCrack || id==BlockDust?1:0;}
constexpr bool ignoreRange(int id) {return id==0 || id==1 || id==2 || id==41;}
struct Packet {
    int id;
    bool far;
    Position position,offset;
    float speed;
    int count;
    std::array<int,2> args{};
};
struct Status {
    std::uint32_t color=0;
    bool ambient=false,invisible=false;
};
}
