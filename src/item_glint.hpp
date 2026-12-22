#pragma once
#include <QDateTime>
#include <QImage>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace ItemGlint {
inline int millis() {return int(QDateTime::currentMSecsSinceEpoch()%(3000*4873));}

// bjh uses two passes of SRC_COLOR, ONE. Quartz stores per-item UVs
// rather than sprite offsets within the original stitched atlas.
inline QRgb shade(const QImage &glint,QRgb base,float u,float v,int time) {
    if(!qAlpha(base) || glint.isNull()) return base;
    float r=qRed(base),g=qGreen(base),b=qBlue(base);
    const auto repeat=[](float x) {return x-std::floor(x);};
    const auto pass=[&](float degrees,float offset) {
        const float radians=degrees*(std::numbers::pi_v<float>/180.f);
        const float c=std::cos(radians),s=std::sin(radians);
        const float x=(c*u-s*v)*.25f+offset,y=(s*u+c*v)*.25f;
        const auto p=glint.pixel(std::min(int(repeat(x)*glint.width()),glint.width()-1),
                                 std::min(int(repeat(y)*glint.height()),glint.height()-1));
        r*=1+qRed(p)*(128.f/(255*255));g*=1+qGreen(p)*(64.f/(255*255));b*=1+qBlue(p)*(204.f/(255*255));
    };
    pass(-50,(time%3000)/3000.f);
    pass(10,-(time%4873)/4873.f);
    return qRgba(std::min(qRound(r),255),std::min(qRound(g),255),std::min(qRound(b),255),qAlpha(base));
}

inline QImage icon(const QImage &base,const QImage &glint,int time) {
    auto image=base.scaled(base.size().boundedTo(QSize(64,64))).convertToFormat(QImage::Format_ARGB32);
    for(int y=0;y<image.height();++y) {
        auto *row=reinterpret_cast<QRgb*>(image.scanLine(y));
        for(int x=0;x<image.width();++x)
            row[x]=shade(glint,row[x],(x+.5f)/image.width(),(y+.5f)/image.height(),time);
    }
    return image;
}
}
