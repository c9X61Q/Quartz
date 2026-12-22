#include "inventory.hpp"
#include "survival.hpp"
#include <cmath>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string_view>

using namespace Item;
void check(bool ok,std::source_location line=std::source_location::current()) {
    if(!ok) throw std::runtime_error("inventory mismatch at line "+std::to_string(line.line()));
}
void transactions() {
    Inventory inv;
    inv.items[0]={Log,3};
    inv.click(0,true);
    check(inv.cursor==ItemStack{Log,2} && inv.items[0]==ItemStack{Log,1});
    inv.click(Inventory::Grid,true);
    check(inv.result()==ItemStack{Planks,4} && inv.grid[0]==ItemStack{Log,1});
    inv.click(Inventory::Result,false);
    check(inv.grid[0]==ItemStack{Log,1} && inv.cursor==ItemStack{Log,1});
    inv.click(0,false);
    inv.click(Inventory::Result,true);
    check(!inv.grid[0] && inv.cursor==ItemStack{Planks,4});
    inv.spread({36,37,38,39,36,Inventory::Result},true);
    check(!inv.cursor && inv.result()==ItemStack{Table,1});
    inv.number(Inventory::Result,1);
    check(inv.items[1]==ItemStack{Table,1} && !inv.result());
    inv.open(true);
    inv.grid={ItemStack{Planks,2},ItemStack{Planks,2},ItemStack{Planks,2},{},{Stick,2},{},{},{Stick,2},{}};
    inv.click(Inventory::Result,false,true);
    check(inv.items[8]==ItemStack{WoodPick,1} && inv.items[7]==ItemStack{WoodPick,1} && !inv.result());
    inv.items.fill({Stone,64});
    inv.grid[7]={Log,5};
    inv.click(Inventory::Result,false,true);
    check(inv.grid[7]==ItemStack{Log,5});
    inv.items[8]={Planks,62};
    inv.click(Inventory::Result,false,true);
    check(inv.items[8]==ItemStack{Planks,64} && inv.grid[7]==ItemStack{Log,4});
    inv.items[8]={Planks,60};
    inv.click(Inventory::Result,false,true);
    check(inv.items[8]==ItemStack{Planks,64} && inv.grid[7]==ItemStack{Log,3});
    inv.items[8]={WoodPick,1,10};
    inv.cursor={WoodPick,1,12};
    inv.click(8,false);
    check(inv.cursor==ItemStack{WoodPick,1,10} && inv.items[8]==ItemStack{WoodPick,1,12});
    auto returned=inv.close();
    check(returned[0]==ItemStack{WoodPick,1,10} && returned[8]==ItemStack{Log,3});
    check(!inv.result() && !inv.cursor);
    inv.open(false);
    inv.items[0]={IronHelmet,1};
    inv.click(0,false,true);
    check(!inv.items[0] && inv.armor[0]==ItemStack{IronHelmet,1});
    inv.cursor={IronBoots,1};
    inv.click(Inventory::Armor,false);
    check(inv.armor[0]==ItemStack{IronHelmet,1});
    inv.click(Inventory::Armor+3,false);
    check(inv.armor[3]==ItemStack{IronBoots,1} && !inv.cursor);
    inv.items[0]={Stick,63};
    inv.items[2]={Stick,5};
    inv.cursor={Stick,1};
    inv.collect(Inventory::Grid);
    check(inv.cursor==ItemStack{Stick,64} && inv.items[2]==ItemStack{Stick,5});
}

void arrowCraftTransactions() {
    Inventory inv;
    inv.open(true);
    inv.grid[2]={Flint,6};inv.grid[5]={Stick,6};inv.grid[8]={Feather,6};
    const ItemStack batch{Arrow,4};
    auto inputs=[&](int count) {
        check(inv.grid[2]==ItemStack{Flint,count} && inv.grid[5]==ItemStack{Stick,count} &&
              inv.grid[8]==ItemStack{Feather,count} && inv.result()==batch);
    };
    inv.cursor={Arrow,62};
    inv.click(Inventory::Result,true);
    inputs(6);
    check(inv.cursor==ItemStack{Arrow,62});
    inv.cursor={};
    inv.click(Inventory::Result,true);
    inputs(5);
    check(inv.cursor==batch); // ye always splits off the entire result.
    inv.cursor={};
    inv.items.fill({Stone,64});
    check(!inv.shiftCraft());
    inv.number(Inventory::Result,0);
    inputs(5);
    check(inv.items[0]==ItemStack{Stone,64});
    inv.items[8]={Arrow,62};
    check(inv.shiftCraft()==batch);
    inputs(4); // The preview is identical after the partial transfer.
    check(inv.items[8]==ItemStack{Arrow,64});
    inv.items[0]={Stick,3};inv.items[3]={Stick,40};inv.items[10]={};
    inv.number(Inventory::Result,0);
    inputs(3);
    check(inv.items[0]==batch && inv.items[3]==ItemStack{Stick,43} && !inv.items[10]);
    check(inv.toss(Inventory::Result,false)==batch);
    inputs(2);
    check(inv.toss(Inventory::Result,true)==batch);
    inputs(1);
}

void armorTransactions() {
    Inventory inv;
    const ItemStack helmet{IronHelmet,1,20,{{{34,2}}}};
    inv.items[0]=helmet;
    inv.items[1]={DiamondHelmet,1};
    check(!inv.equipHeld(-1) && !inv.equipHeld(9) && !inv.equipHeld(2));
    check(inv.equipHeld(0) && !inv.items[0] && inv.armor[Armor::Helmet]==helmet);
    check(!inv.equipHeld(1) && inv.items[1]==ItemStack{DiamondHelmet,1});
    inv.click(1,false,true);
    check(inv.items[9]==ItemStack{DiamondHelmet,1} && inv.armor[Armor::Helmet]==helmet);
    inv.click(Inventory::Armor,false,true);
    check(inv.items[10]==helmet && !inv.armor[Armor::Helmet]);
    inv.number(Inventory::Armor+Armor::Boots,0);
    check(!inv.armor[Armor::Boots]);
    inv.items[0]=helmet;
    inv.number(Inventory::Armor+Armor::Boots,0);
    check(inv.items[0]==helmet && !inv.armor[Armor::Boots]);
    inv.number(Inventory::Armor+Armor::Helmet,0);
    check(!inv.items[0] && inv.armor[Armor::Helmet]==helmet);
}

void armorDamage() {
    struct Random {
        double roll=0;
        bool high=false;
        double generateDouble() const {return roll;}
        int bounded(int limit) const {return high?limit-1:0;}
    } random;
    auto near=[](float actual,float expected) {check(std::abs(actual-expected)<.0001f);};
    Inventory inv;
    inv.armor={ItemStack{IronHelmet,1,164},{IronChest,1},{IronLegs,1},{IronBoots,1}};
    Survival s;
    check(Armor::rating(inv.armor)==15);
    check(s.damage(1,Armor::Damage::Normal,inv.armor,random)==0);
    near(s.health,19.6f);
    check(inv.armor[0].damage==165 && inv.armor[3].damage==1);
    check(s.damage(8,Armor::Damage::Lava,inv.armor,random)==1);
    near(s.health,16.4f);
    check(!inv.armor[0] && Armor::rating(inv.armor)==13 && inv.armor[1].damage==3);
    const auto afterLava=inv.armor;
    s.damage(3,Armor::Damage::Fall,inv.armor,random);
    near(s.health,13.4f);
    s.damage(4); // Void damage bypasses equipment entirely.
    near(s.health,9.4f);
    check(inv.armor==afterLava);

    inv.armor={ItemStack{DiamondHelmet,1},{DiamondChest,1},{DiamondLegs,1},{DiamondBoots,1}};
    check(Armor::rating(inv.armor)==20);
    near(Armor::absorb(inv.armor,4,Armor::Damage::Lava,random).damage,.8f);
    inv.armor[3].enchantments[0]={2,4}; // Feather Falling IV, 18 points before the roll.
    near(Armor::absorb(inv.armor,5,Armor::Damage::Fall,random).damage,3.2f);
    random.high=true;
    near(Armor::absorb(inv.armor,5,Armor::Damage::Fall,random).damage,1.4f);
    check(inv.armor[3].damage==1);
    inv.armor[0].enchantments[0]={34,3};
    random.roll=.7;
    Armor::absorb(inv.armor,4,Armor::Damage::Normal,random);
    check(inv.armor[0].damage==1 && inv.armor[3].damage==2);
    random.roll=.59;
    Armor::absorb(inv.armor,4,Armor::Damage::Normal,random);
    check(inv.armor[0].damage==2);
}

void furnaceTransactions() {
    FurnaceState f;
    Inventory inv;
    inv.openFurnace(f);
    inv.items[0]={IronOre,2};
    inv.items[1]={LavaBucket,1};
    inv.click(0,false,true);
    inv.click(1,false,true);
    check(f.contents[0]==ItemStack{IronOre,2} && f.contents[1]==ItemStack{LavaBucket,1});
    f.tick();
    check(f.burn==20000 && f.cook==1 && f.contents[1]==ItemStack{Bucket,1});
    for(int i=1;i<199;++i) f.tick();
    check(f.cook==199 && !f.contents[2]);
    f.tick();
    check(f.cook==0 && f.contents[2]==ItemStack{Iron,1} && f.contents[0]==ItemStack{IronOre,1});
    f.tick();
    inv.cursor={Stone,1};
    inv.click(Inventory::FurnaceOutput,false);
    check(inv.cursor==ItemStack{Stone,1} && f.contents[2]==ItemStack{Iron,1});
    inv.cursor={};
    inv.click(Inventory::FurnaceOutput,false,true);
    check(inv.items[8]==ItemStack{Iron,1} && !f.contents[2]);
    inv.number(Inventory::FurnaceFuel,1);
    check(inv.items[1]==ItemStack{Bucket,1} && !f.contents[1]);
    check(inv.close()[0]==ItemStack{} && f.contents[0]==ItemStack{IronOre,1} && f.cook==1);

    FurnaceState blocked;
    blocked.contents={ItemStack{Sand,2},{Coal,1},{Glass,64}};
    blocked.tick();
    check(!blocked.burn && !blocked.cook && blocked.contents[1]==ItemStack{Coal,1});
    blocked.contents[2].take();
    for(int i=0;i<200;++i) blocked.tick();
    check(blocked.contents[0]==ItemStack{Sand,1} && blocked.contents[2]==ItemStack{Glass,64});
    blocked.tick();
    check(blocked.burn==1400 && !blocked.cook);

    FurnaceState partial;
    partial.contents={ItemStack{ClayBall,2},{Stick,1},{}};
    for(int i=0;i<100;++i) partial.tick();
    check(partial.cook==100 && partial.burn==1 && !partial.contents[2]);
    partial.tick();
    check(partial.cook==98 && !partial.burn);
    inv.openFurnace(partial);
    inv.click(Inventory::FurnaceInput,false);
    check(partial.cook==0 && inv.cursor==ItemStack{ClayBall,2});
}

static int oracleId(int id) {
    if(id==FlowerPot) return 390;
    if(id==Cauldron) return 380;
    return Item::get(id).vanilla;
}

static int oracleMeta(ItemStack s) {
    switch(s.item) {
    case CoarseDirt:case Granite:case SprucePlanks:case SpruceLog:case SpruceLeaves:
    case RedSand:case ChiseledSandstone:case SandstoneSlab:case TallGrass:case Charcoal:return 1;
    case BirchPlanks:case BirchLog:case BirchLeaves:case SmoothSandstone:case Podzol:
    case Fern:case CactusGreen:return 2;
    case Diorite:return 3;
    case Lapis:case YellowClay:return 4;
    case Andesite:return 5;
    case OrangeClay:return 1;
    case SilverClay:return 8;
    case BlueClay:return 11;
    case BrownClay:return 12;
    case RedClay:return 14;
    default:return s.item>=Poppy && s.item<=OxeyeDaisy?s.item-Poppy:
                   s.item>=Sunflower && s.item<=Peony?s.item-Sunflower:s.damage;
    }
}

void oracleRequests() {
    using Grid=std::array<ItemStack,9>;
    auto write=[](int size,const Grid &g) {
        auto state=std::span(g).first(size*size);
        auto result=crafting::match(state,size);
        std::cout<<size;
        auto emit=[](ItemStack s){std::cout<<' '<<oracleId(s.item)<<' '<<s.count<<' '<<oracleMeta(s);};
        for(auto s:state) emit(s);
        emit(result);
        std::cout<<'\n';
    };
    for(const auto &r:crafting::recipes()) {
        if(!r.width) {
            for(int size:{2,3}) for(int i=1;i<size*size;++i) {
                Grid g{};
                g[0]={r.pattern[1],2}; g[i]={r.pattern[0],3}; write(size,g);
            }
            continue;
        }
        for(int size:{2,3}) for(int z=0;z<=size-r.height;++z) for(int x=0;x<=size-r.width;++x)
            for(bool mirror:{false,true}) {
                Grid g{};
                for(int j=0;j<r.height;++j) for(int i=0;i<r.width;++i) {
                    int id=r.pattern[j*r.width+(mirror?r.width-1-i:i)];
                    if(id==crafting::AnyPlanks) id=std::array{Planks,SprucePlanks,BirchPlanks}[(i+j+x+z)%3];
                    if(id==crafting::AnySand) id=(i+j)%2?RedSand:Sand;
                    if(id==crafting::AnySandstone)
                        id=std::array{Sandstone,ChiseledSandstone,SmoothSandstone}[(i+j+x+z)%3];
                    if(id) g[(z+j)*size+x+i]={id,3};
                }
                write(size,g);
                // A stray item outside the pattern invalidates it.
                for(int i=0;i<size*size;++i) if(!g[i]) {g[i]={Apple,1};write(size,g);break;}
            }
    }
    for(int size:{2,3}) for(int i=1;i<size*size;++i) {
        Grid g{};
        g[0]={WoodPick,1,58};g[i]={WoodPick,1,45};
        write(size,g);
    }
    for(const auto &d:Item::catalog) {
        int output=smelting::result(d.id);
        std::cout<<"F "<<oracleId(d.id)<<' '<<oracleMeta({d.id,1})<<' '<<smelting::fuel(d.id)
                 <<' '<<oracleId(output)<<' '<<oracleMeta({output,1})<<'\n';
    }
}
void checkVanillaRecipes() {
    int size=0,id=0,damage=0,cases=0,failures=0;
    while(std::cin>>size) {
        check(size==2 || size==3);
        std::array<ItemStack,9> grid{};
        const auto cells=std::span(grid).first(size*size);
        for(auto &cell:cells) {
            check(bool(std::cin>>id>>damage));
            if(!id) continue;
            auto item=std::find_if(std::begin(Item::catalog),std::end(Item::catalog),[&](const auto &d) {
                return oracleId(d.id)==id && oracleMeta({d.id,1})==damage;
            });
            check(item!=std::end(Item::catalog));
            cell={item->id,1};
        }
        int count=0;
        check(bool(std::cin>>id>>count>>damage));
        auto output=crafting::match(cells,size);
        if(oracleId(output.item)!=id || output.count!=count || oracleMeta(output)!=damage) {
            ++failures;
            std::cerr<<"expected "<<id<<':'<<damage<<" x"<<count<<", got "
                     <<oracleId(output.item)<<':'<<oracleMeta(output)<<" x"<<output.count<<" from "<<size<<"x"<<size<<":";
            for(auto s:cells) std::cerr<<' '<<oracleId(s.item)<<':'<<oracleMeta(s);
            std::cerr<<'\n';
        }
        ++cases;
    }
    check(cases>0 && std::cin.eof());
    std::cout<<cases-failures<<" / "<<cases<<" vanilla registry grids verified in Quartz\n";
    if(failures) throw std::runtime_error(std::to_string(failures)+" vanilla recipe mismatches");
}
int main(int argc,char **argv) {
    if(argc>1 && std::string_view(argv[1])=="--check-vanilla") {
        checkVanillaRecipes();
        return 0;
    }
    transactions();
    arrowCraftTransactions();
    armorTransactions();
    armorDamage();
    furnaceTransactions();
    if(argc>1) oracleRequests();
}
