#include "inventory.hpp"
#include "survival.hpp"
#include "breathing.hpp"
#include "worldgen_noise.hpp"
#include <iostream>
#include <stdexcept>

static void check(bool ok) {
    if(!ok) throw std::runtime_error("Survival state differs from 1.8.9");
}

int main(int argc,char **argv) {
    if(argc==2 && std::string_view(argv[1])=="--breathing-oracle") {
        // BreathingOracle drives the real pr.K and pk.a(Material) in the
        // original client with fixed eyes and the same Respiration seed.
        for(int scenario=0;scenario<5;++scenario) {
            Breathing::Air air;
            const int respiration=scenario==2?3:0;
            worldgen::detail::JavaRandom rng(891);
            for(int i=0;i<360;++i) {
                const bool submerged=i<354 && scenario!=3;
                air.tick(submerged,scenario==4,respiration,[&](int n){return rng.integer(n);});
                int tag=0,tick=0,refAir=0;
                if(!(std::cin>>tag>>tick>>refAir) || tag!=scenario || tick!=i || air.ticks!=refAir) {
                    std::cerr<<"Air differs from the original at scenario "<<scenario<<", tick "<<i
                             <<": Quartz "<<air.ticks<<", vanilla "<<refAir<<'\n';
                    return 1;
                }
            }
        }
        std::cout<<"Matched 1800 vanilla ticks for source, flowing water, Respiration, shallow flow and Water Breathing.\n";
        return 0;
    }
    Survival s;
    s.exhaust(4);
    s.tick();
    check(s.saturation==5 && s.food==20);
    for(int i=0;i<6;++i) {
        s.exhaust(.125f);
        s.tick();
        if(i!=5) s.exhaust(4);
    }
    check(s.saturation==0 && s.food==19);
    s.damage(3);
    for(int i=0;i<79;++i) s.tick();
    check(s.health==17);
    s.tick();
    check(s.health==18 && s.exhaustion>3.f);
    s.food=0;
    s.health=2;
    for(int i=0;i<160;++i) s.tick();
    check(s.health==1);
    s.food=14;
    s.eat(5,.6f);
    check(s.food==19 && s.saturation==6);

    Survival poisoned;
    poisoned.health=3;
    poisoned.food=10;
    poisoned.applyPoison(140);
    poisoned.applyPoison(100); // a shorter effect of the same level doesn't replace it
    check(poisoned.poison==140);
    int ticks=0;
    for(int i=0;i<140;++i) {
        poisoned.tickPoison([&] {
            check(i==15 || i==40);
            ++ticks;poisoned.damage(1);
        });
        poisoned.tick();
    }
    check(poisoned.poison==0 && poisoned.health==1 && ticks==2);

    Breathing::Air air;
    int bursts=0;
    auto noRoll=[](int){throw std::runtime_error("Unexpected Respiration roll");return 0;};
    for(int i=1;i<=365;++i) {
        if(air.tick(true,false,0,noRoll)) {
            check(i==320 || i==340 || i==360);
            ++bursts;
        }
        if(i==28) check(air.bubbles()==10 && air.intactBubbles()==9);
        if(i==30) check(air.bubbles()==9 && air.intactBubbles()==9);
        if(i>=300) check(air.bubbles()==0);
    }
    check(bursts==3 && air.ticks==-5);
    air.tick(std::nullopt,false,0,noRoll);
    check(air.ticks==-5);
    air.tick(true,true,0,noRoll);
    check(air.ticks==-5);
    check(air.synchronize(0) && !air.synchronize(0));
    air.tick(false,true,0,noRoll);
    check(air.ticks==300);
    air.tick(true,false,3,[](int bound){check(bound==4);return 1;});
    check(air.ticks==300);
    air.tick(true,false,3,[](int bound){check(bound==4);return 0;});
    check(air.ticks==299);

    Armor::Equipment armor{{{Item::DiamondHelmet,1},{Item::DiamondChest,1},{Item::DiamondLegs,1},{Item::DiamondBoots,1}}};
    struct UnusedRandom {double generateDouble(){return 0;}int bounded(int){return 0;}} unused;
    const auto worn=armor;
    auto drown=Armor::absorb(armor,2.f,Armor::Damage::Drowning,unused);
    check(drown.damage==2.f && armor==worn);
    armor[0].enchantments[0]={0,4};
    drown=Armor::absorb(armor,2.f,Armor::Damage::Drowning,unused);
    check(drown.damage<2.f && armor[0].damage==0);

    Inventory inventory;
    inventory.items[9]={32,7};
    inventory.click(9,true,false);
    check(inventory.cursor.count==4 && inventory.items[9].count==3);
    inventory.click(4,false,false);
    check(!inventory.cursor && inventory.items[4].count==4);
    inventory.click(9,false,true);
    check(inventory.items[4].count==7 && !inventory.items[9]);
}
