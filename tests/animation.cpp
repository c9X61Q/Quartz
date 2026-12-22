#include "hand.hpp"
#include <stdexcept>

void check(bool ok) {
    if(!ok) throw std::runtime_error("animation state mismatch");
}
int main() {
    Hand h;
    h.swing();
    h.tick(1);
    h.swing();
    check(h.age==1);
    h.tick(1);
    h.tick(1);
    h.swing();
    check(h.age==0);
    for(int i=0;i<2;i++) h.tick(Hand::sword);
    check(h.item==1 && h.equip<.21f);
    h.tick(Hand::sword);
    check(h.item==Hand::sword && h.equip==0);
    for(int i=0;i<3;i++) h.tick(Hand::sword);
    check(h.equip==1);
    Dig dig;
    Cell first{3,4,-1},second{4,4,-1};
    for(int i=0;i<12;i++) check(!dig.advance(first,1,true));
    check(dig.stage()==5);
    check(!dig.advance(second,1,true) && dig.stage()==-1);
    dig.cancel();
    check(!dig.target && !dig.progress);
    for(int i=0;i<7;i++) check(!dig.advance(second,6,true,Hand::pick));
    check(dig.advance(second,6,true,Hand::pick));
    check(!dig.target && dig.delay==5);
    Dig shovel;
    check(!shovel.advance(first,1,true,Hand::shovel));
    check(!shovel.advance(first,1,true,Hand::shovel));
    check(shovel.advance(first,1,true,Hand::shovel));
    Dig stone;
    for(int i=0;i<500;i++) check(!stone.advance(first,10,true,Hand::pick));
}
