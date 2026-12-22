#include "inventory_preview.hpp"
#include "resources.hpp"
#include <iostream>
#include <source_location>
#include <stdexcept>

void check(bool ok,std::source_location line=std::source_location::current()) {
    if(!ok) throw std::runtime_error("armor rendering mismatch at line "+std::to_string(line.line()));
}

int main(int argc,char **argv) {
    Resources assets(argc>1?QString::fromLocal8Bit(argv[1]):Resources::defaultJar());
    auto armor=ArmorModel::load(assets);
    std::array<QImage,Skin::totalTiles> textures;
    Skin skin;
    skin.pixels=assets.texture("entity/steve");
    skin.upload(textures);

    PlayerPose pose;
    pose.armor={Armor::Diamond,Armor::Iron,Armor::Diamond,Armor::Iron};
    pose.slim=true;
    pose.walkPhase=1.3f;
    pose.walkAmount=.6f;
    pose.headYaw=25;
    pose.pitch=10;
    pose.crouched=true;
    std::vector<Vertex> mesh;
    PlayerModel::sample({},pose).append(mesh,pose,{},{});
    std::array<int,ArmorModel::layerCount> layers{};
    for(auto v:mesh) if(v.layer>=ArmorModel::firstTile) {
        check(v.layer<ArmorModel::tileEnd);
        ++layers[int(v.layer)-ArmorModel::firstTile];
    }
    auto verticesPerLayer=[&](int material,int sheet) {
        return layers[ArmorModel::tile(material,sheet)-ArmorModel::firstTile];
    };
    check(verticesPerLayer(Armor::Diamond,1)==2*36); // helmet and hat
    check(verticesPerLayer(Armor::Iron,1)==5*36); // chest, arms and boots
    check(verticesPerLayer(Armor::Diamond,2)==3*36); // waist and legs
    check(verticesPerLayer(Armor::Iron,2)==0);

    // Check the boot's front-face UVs against the original texture rectangle.
    auto iron=assets.texture("models/armor/iron_layer_1");
    check(armor[ArmorModel::tile(Armor::Iron,1)-ArmorModel::firstTile]==iron);
    std::vector<Vertex> boot;
    ArmorModel::append(boot,{},Armor::Iron,ArmorModel::Boot,{});
    QRect uv=Skin::uv({0,16},4,12,4,4);
    const auto &v=boot[4*6];
    check(v.u==float(uv.x()+uv.width())/64 && v.v==float(uv.y())/32);

    auto preview=[&](PlayerPose state) {
        QImage image(50,67,QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        paintPlayerPreview(painter,image.rect(),{25,17},state,{},{},textures,armor);
        painter.end();
        return image;
    };
    PlayerPose plain;
    auto bare=preview(plain);
    plain.armor=pose.armor;
    auto equipped=preview(plain);
    int diamondPixels=0,changedPixels=0;
    for(int y=0;y<bare.height();++y) for(int x=0;x<bare.width();++x) {
        auto px=equipped.pixel(x,y);
        if(bare.pixel(x,y)!=px) {
            ++changedPixels;
            if(qGreen(px)>qRed(px)*1.5f && qBlue(px)>qRed(px)*1.5f) ++diamondPixels;
        }
    }
    check(changedPixels>120 && diamondPixels>40);
    std::cout<<"Armor preview changed "<<changedPixels<<" pixels, including "<<diamondPixels<<" diamond pixels\n";
}
