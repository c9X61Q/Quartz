#pragma once

#include "armor.hpp"

struct Survival {
    float health=20,previousHealth=20;
    int food=20;
    float saturation=5,exhaustion=0;
    int foodTimer=0,hurtTime=0,heartFlash=0,peacefulTicks=0;
    int damageWindow=0,burning=0,hunger=0;
    float lastRawDamage=0;
    int poison=0,poisonAmplifier=0;

    void applyPoison(int ticks,int amplifier=0) {
        if(amplifier>poisonAmplifier || !poison ||
           (amplifier==poisonAmplifier && ticks>poison)) {
            poison=ticks;poisonAmplifier=amplifier;
        }
    }
    // pe.a / pf.a: check time remaining before decrementing. Damage is
    // still subject to the victim's ordinary hurt cooldown.
    void tickPoison(const auto &damage) {
        if(!poison) return;
        const int interval=25>>std::min(poisonAmplifier,5);
        if(health>1 && (!interval || poison%interval==0)) damage();
        --poison;
    }

    // pr.a(ow,float): in the first half of the 20-tick window only
    // damage above the previous raw hit is applied, without another shove.
    struct Incoming {float damage;bool impact;};
    Incoming incoming(float raw) {
        if(raw<=0 || health<=0) return {0,false};
        if(damageWindow>10) {
            if(raw<=lastRawDamage) return {0,false};
            float difference=raw-lastRawDamage;
            lastRawDamage=raw;
            return {difference,false};
        }
        lastRawDamage=raw;damageWindow=20;
        return {raw,true};
    }

    void exhaust(float amount) {exhaustion=std::min(40.f,exhaustion+amount);}
    void eat(int amount,float bonus) {
        food=std::min(20,food+amount);
        saturation=std::min(float(food),saturation+amount*bonus*2.f);
    }
    void damage(float amount) {
        if(amount<=0 || !health) return;
        previousHealth=health;
        health=std::max(0.f,health-amount);
        heartFlash=20;
        hurtTime=10;
    }
    template<class Random>
    int damage(float amount,Armor::Damage source,Armor::Equipment &equipment,Random &random) {
        if(amount<=0 || !health) return 0;
        auto hit=Armor::absorb(equipment,amount,source,random);
        damage(hit.damage);
        return hit.broken;
    }
    // xg.a(wn): vanilla 1.8.9's natural regeneration and Normal starvation.
    void tick(int difficulty=2) {
        if(hurtTime>0) --hurtTime;
        if(heartFlash>0) --heartFlash;
        if(damageWindow>0) --damageWindow;
        if(!health) return;
        if(hunger>0) {--hunger;exhaust(.025f);}
        if(exhaustion>4.f) {
            exhaustion-=4.f;
            if(saturation>0) saturation=std::max(0.f,saturation-1.f);
            else if(difficulty) food=std::max(0,food-1);
        }
        if(!difficulty) {
            ++peacefulTicks;
            if(peacefulTicks%10==0) food=std::min(20,food+1);
            if(peacefulTicks%20==0) health=std::min(20.f,health+1);
        }
        if(food>=18 && health<20) {
            if(++foodTimer>=80) {
                previousHealth=health;
                health=std::min(20.f,health+1);
                heartFlash=10;
                exhaust(3.f);
                foodTimer=0;
            }
        } else if(food==0) {
            if(++foodTimer>=80) {
                if(difficulty==3 || (difficulty==2 && health>1) || (difficulty==1 && health>10)) damage(1);
                foodTimer=0;
            }
        } else foodTimer=0;
    }
};
