#include "motion.hpp"
#include <bit>
#include <fstream>
#include <iostream>
#include <stdexcept>
template<class T> T read(std::istream &in) {
    std::array<unsigned char,sizeof(T)> bytes{};
    if(!in.read(reinterpret_cast<char*>(bytes.data()),bytes.size())) throw std::runtime_error("short reference data");
    if constexpr(std::endian::native==std::endian::little) std::reverse(bytes.begin(),bytes.end());
    return std::bit_cast<T>(bytes);
}
void check(bool ok) {if(!ok) throw std::runtime_error("motion comparison failed");}
int main(int argc,char **argv) {
    if(argc==2) {
        std::ifstream in(argv[1],std::ios::binary);
        auto vec=[&] {return Vec{read<double>(in),read<double>(in),read<double>(in)};};
        for(int n=0;n<12000;n++) {
            Box cube=Box::cube(vec());
            Vec feet=vec();
            double d=read<double>(in);
            Box player=Box::player(feet,read<double>(in));
            for(int k=0;k<3;k++) check(cube.clip(player,k,d)==read<double>(in));
            check(cube.overlap(player)==bool(read<unsigned char>(in)));
        }
        for(int n=0;n<65536;n++) {
            float angle=read<float>(in);
            for(bool cosine:{false,true})
                check(std::bit_cast<uint32_t>(trig(angle,cosine))==std::bit_cast<uint32_t>(read<float>(in)));
        }
        check(in.peek()==EOF);
        std::cout<<"12000 boxes and 65536 angle pairs matched the JAR\n";
    }
    auto get=[](Cell c){return c[1]==3 || (c[0]==50 && c[1]==4);};
    Motion m;
    m.velocity={3,-5,.25};
    m.move(get,false);
    check(m.body.hi[0]==50 && m.grounded && m.feet()[2]==48.75);
    m=Motion{};
    for(int i=0;i<16;++i) {
        m.tick(get,0,0,0,i==0,false,false);
        if(i==5) check(m.feet()[1]>5.24 && m.feet()[1]<5.26);
    }
    check(m.feet()[1]==4 && m.grounded);
    auto ledge=[](Cell c){return c[1]==3 && c[0]<49;};
    for(int i=0;i<40;++i) m.tick(ledge,1,0,0,false,false,true);
    check(m.grounded && m.body.lo[0]<49 && m.body.lo[0]>48.94);
}
