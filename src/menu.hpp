#pragma once
#include "resources.hpp"
#include <QtWidgets>
#include <cmath>

class Panorama {
    std::array<QImage,6> faces;
public:
    explicit Panorama(const Resources &assets) {
        for(int i=0;i<6;++i)
            faces[i]=assets.texture("gui/title/background/panorama_"+QByteArray::number(i));
    }
    QImage render(double ticks,double aspect) const {
        const double pitch=qDegreesToRadians(20+25*std::sin(ticks/400));
        const double yaw=qDegreesToRadians(ticks*0.1);
        const double cp=cos(pitch),sp=sin(pitch),cy=cos(yaw),sy=sin(yaw);
        QImage frame(256,256,QImage::Format_RGB32);
        for(int j=0;j<256;++j) {
            auto out=reinterpret_cast<QRgb*>(frame.scanLine(j));
            double v=(j-127.5)*3.2476/256/std::max(1.,aspect);
            for(int i=0;i<256;++i) {
                double u=(i-127.5)*3.2476/256*std::min(1.,aspect);
                double z0=cp-sp*v, y=sp+cp*v;
                double x=cy*u+sy*z0, z=cy*z0-sy*u;
                double m=std::max({fabs(x),fabs(y),fabs(z)});
                int k;
                double a,b;
                if(m==fabs(z)) {k=z>0?0:2; a=z>0?x:-x; b=y;}
                else if(m==fabs(x)) {k=x>0?1:3; a=x>0?-z:z; b=y;}
                else {k=y<0?4:5; a=x; b=y<0?z:-z;}
                const auto &face=faces[k];
                out[i]=face.pixel(int((a/m+1)*.5*(face.width()-1)),int((b/m+1)*.5*(face.height()-1)));
            }
        }
        // Approximate the repeated low-resolution blur of the menu framebuffer.
        return frame.scaled(64,64,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    }
};

class Font {
    const Resources *resources;
    QImage glyphs;
    QByteArray sizes;
    std::array<int,128> widths{};
    QHash<QRgb,QImage> tinted;
    QHash<int,QImage> pages;
    bool glyph(QChar c) const {return (unicode || c.unicode()>126) && c!=' ';}
    int metric(QChar c) const {return c.unicode()<sizes.size()?uchar(sizes.at(c.unicode())):0;}
    int pageWidth(QChar c) const {
        int m=metric(c);
        return m ? ((m&15)+1-(m>>4))/2+1 : 0;
    }
public:
    bool unicode=false;
    explicit Font(const Resources &assets)
        :resources(&assets),glyphs(assets.texture("font/ascii")),sizes(assets.read("font/glyph_sizes.bin")) {
        for(int ch=0;ch<int(widths.size());++ch) {
            int n=0;
            for(int x=0;x<8;++x) for(int y=0;y<8;++y)
                if(qAlpha(glyphs.pixel(ch%16*8+x,ch/16*8+y))) n=x+1;
            widths[ch]=ch==32?4:n+1;
        }
    }
    int advance(QChar c) const {return glyph(c)?pageWidth(c):widths[c.unicode()];}
    int width(const QByteArray &s) const {
        int result=0;
        for(QChar c:QString::fromUtf8(s)) result+=advance(c);
        return result;
    }
    QByteArray crop(QByteArray s,int span) const {
        auto text=QString::fromUtf8(s);
        while(!text.isEmpty() && width(text.toUtf8())>span) text.chop(1);
        return text.toUtf8();
    }
    void draw(QPainter &p,int x,int y,const QByteArray &s,QRgb color=0xffffff,bool center=false,bool dropShadow=true,bool bold=false) {
        if(center) x-=width(s)/2;
        const auto text=QString::fromUtf8(s);
        p.setPen(QColor::fromRgb(color));
        for(int shadow=dropShadow?1:0;shadow>=0;--shadow) {
            QRgb rgb=shadow?(color&0xfcfcfc)>>2:color;
            if(!tinted.contains(rgb)) {
                QImage image=glyphs.copy();
                QPainter brush(&image);
                brush.setCompositionMode(QPainter::CompositionMode_SourceIn);
                brush.fillRect(image.rect(),QColor::fromRgb(rgb));
                brush.end();
                tinted.insert(rgb,image);
            }
            int at=x+shadow;
            for(QChar ch:text) {
                int c=ch.unicode();
                if(!glyph(ch)) {
                    p.drawImage(at,y+shadow,tinted[rgb],c%16*8,c/16*8,8,8);
                    if(bold && ch!=' ') p.drawImage(at+1,y+shadow,tinted[rgb],c%16*8,c/16*8,8,8);
                    at+=widths[c]+int(bold && ch!=' ');
                    continue;
                }
                int m=metric(ch),page=c>>8,glyphWidth=(m&15)+1-(m>>4);
                if(!m || glyphWidth<1) continue;
                if(!pages.contains(page)) {
                    QImage image;
                    try {image=resources->texture("font/unicode_page_"+QByteArray::number(page,16).rightJustified(2,'0')).scaled(256,256);}
                    catch(const std::exception &) {}
                    pages.insert(page,std::move(image));
                }
                if(!pages[page].isNull()) {
                    auto image=pages[page].copy(c%16*16+(m>>4),(c&255)/16*16,glyphWidth,16);
                    QPainter tint(&image);
                    tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
                    tint.fillRect(image.rect(),QColor::fromRgb(rgb));
                    tint.end();
                    p.drawImage(QRectF(at,y+shadow,glyphWidth*.5,8),image);
                    if(bold) p.drawImage(QRectF(at+1,y+shadow,glyphWidth*.5,8),image);
                }
                at+=pageWidth(ch)+int(bold);
            }
        }
    }
};

class Language {
    QHash<QByteArray,QByteArray> english,chinese;
    static auto parse(const QByteArray &contents) {
        QHash<QByteArray,QByteArray> terms;
        for(auto line:contents.split('\n')) {
            auto delimiter=line.indexOf('=');
            if(delimiter>0 && !line.startsWith('#'))
                terms.insert(line.first(delimiter),line.sliced(delimiter+1).trimmed());
        }
        return terms;
    }
public:
    bool zh=true;
    Language(const Resources &assets,const QString &jar)
        :english(parse(assets.read("lang/en_US.lang"))),chinese(parse(assets.indexed(jar,"lang/zh_CN.lang"))) {}
    QByteArray operator()(QByteArray key) const {
        return zh?chinese.value(key,english.value(key,key)):english.value(key,key);
    }
};
