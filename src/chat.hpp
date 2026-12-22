#pragma once
#include "menu.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace Chat {
struct Style {
    QRgb color=0xffffff;
    bool bold=false,italic=false,underline=false,strike=false;
    QString action,value,insertion;
    QJsonValue hover;
    bool operator==(const Style&) const=default;
};
struct Span {QString text; Style style;};
using Line=QList<Span>;
inline constexpr QRgb palette[]={
    0x000000,0x0000aa,0x00aa00,0x00aaaa,0xaa0000,0xaa00aa,0xffaa00,0xaaaaaa,
    0x555555,0x5555ff,0x55ff55,0x55ffff,0xff5555,0xff55ff,0xffff55,0xffffff
};

inline void append(Line &out,QString s,const Style &style) {
    if(s.isEmpty()) return;
    if(!out.isEmpty() && style==out.back().style) out.back().text+=s;
    else out.push_back({std::move(s),style});
}
inline void legacy(Line &out,const QString &s,Style style) {
    auto reset=style;reset.color=0xffffff;
    reset.bold=reset.italic=reset.underline=reset.strike=false;
    qsizetype begin=0;
    for(qsizetype i=0;i+1<s.size();++i) if(s[i]==QChar(0xa7)) {
        append(out,s.mid(begin,i-begin),style);
        const auto code=s[++i].toLower();
        const int index=QStringLiteral("0123456789abcdef").indexOf(code);
        if(index>=0) {style=reset;style.color=palette[index];}
        else if(code=='l') style.bold=true;
        else if(code=='m') style.strike=true;
        else if(code=='n') style.underline=true;
        else if(code=='o') style.italic=true;
        else if(code=='r') style=reset;
        begin=i+1;
    }
    append(out,s.mid(begin),style);
}

inline void component(Line &out,const QJsonValue &v,const Language &language,Style style={},int depth=0) {
    if(depth>16) return;
    if(v.isString()) {legacy(out,v.toString(),style);return;}
    if(v.isArray()) {
        for(const auto &e:v.toArray()) component(out,e,language,style,depth+1);
        return;
    }
    const auto obj=v.toObject();
    static const QStringList names={"black","dark_blue","dark_green","dark_aqua","dark_red","dark_purple","gold","gray",
        "dark_gray","blue","green","aqua","red","light_purple","yellow","white"};
    const int index=names.indexOf(obj.value("color").toString());
    if(index>=0) style.color=palette[index];
    style.bold=obj.value("bold").toBool(style.bold);
    style.italic=obj.value("italic").toBool(style.italic);
    style.underline=obj.value("underlined").toBool(style.underline);
    style.strike=obj.value("strikethrough").toBool(style.strike);
    if(obj.contains("clickEvent")) {
        const auto click=obj.value("clickEvent").toObject();
        style.action=click.value("action").toString();
        style.value=click.value("value").toString();
    }
    if(obj.value("insertion").isString()) style.insertion=obj.value("insertion").toString();
    if(obj.value("hoverEvent").isObject()) {
        const auto hover=obj.value("hoverEvent").toObject();
        style.hover=hover.value("action").toString()=="show_text"?hover.value("value"):QJsonValue{};
    }
    if(obj.contains("translate")) {
        const auto pattern=QString::fromUtf8(language(obj.value("translate").toString().toUtf8()));
        const auto args=obj.value("with").toArray();
        static const QRegularExpression place(QStringLiteral("%(?:(\\d+)\\$)?s|%%"));
        qsizetype begin=0;
        int implicit=0;
        auto m=place.globalMatch(pattern);
        while(m.hasNext()) {
            const auto p=m.next();
            legacy(out,pattern.mid(begin,p.capturedStart()-begin),style);
            if(p.captured()=="%%") append(out,"%",style);
            else {
                const int i=p.captured(1).isEmpty()?implicit++:p.captured(1).toInt()-1;
                if(i>=0 && i<args.size()) component(out,args[i],language,style,depth+1);
            }
            begin=p.capturedEnd();
        }
        legacy(out,pattern.mid(begin),style);
    } else if(obj.contains("text")) legacy(out,obj.value("text").toString(),style);
    else if(obj.contains("score")) legacy(out,obj.value("score").toObject().value("value").toString(),style);
    else if(obj.contains("selector")) legacy(out,obj.value("selector").toString(),style);
    for(const auto &e:obj.value("extra").toArray()) component(out,e,language,style,depth+1);
}
inline Line decode(const QString &json,const Language &language) {
    Line out;
    auto document=QJsonDocument::fromJson(("["+json+"]").toUtf8());
    if(!document.isNull() && !document.array().isEmpty()) component(out,document.array().first(),language);
    return out;
}

inline int advance(const Font &font,QChar c,const Style &style) {
    return font.advance(c)+(style.bold && c!=' '?1:0);
}
inline int width(const Font &font,const Span &span) {
    int w=0;
    for(auto c:span.text) w+=advance(font,c,span.style);
    return w;
}
inline void draw(QPainter &p,Font &font,int x,int y,const Line &line,bool colors=true) {
    for(const auto &s:line) {
        int w=width(font,s);
        QRgb color=colors?s.style.color:0xffffff;
        if(s.style.italic) {
            p.save();p.translate(x+2,y);p.shear(-.25,0);
            font.draw(p,0,0,s.text.toUtf8(),color,false,true,s.style.bold);
            p.restore();
        } else font.draw(p,x,y,s.text.toUtf8(),color,false,true,s.style.bold);
        if(s.style.underline) p.fillRect(x,y+8,w,1,QColor::fromRgb(color));
        if(s.style.strike) p.fillRect(x,y+4,w,1,QColor::fromRgb(color));
        x+=w;
    }
}

inline QList<Line> wrap(const Line &line,const Font &font,int limit) {
    struct Glyph {QChar ch;int width;const Style *style;};
    QList<Glyph> chars;
    for(const auto &span:line)
        for(auto c:span.text) chars.append({c,advance(font,c,span.style),&span.style});
    QList<Line> lines;
    for(qsizetype first=0;first<chars.size();) {
        qsizetype end=first,space=-1;
        int w=0;
        while(end<chars.size() && chars[end].ch!='\n' && (end==first || w+chars[end].width<=limit)) {
            if(chars[end].ch==' ') space=end;
            w+=chars[end++].width;
        }
        bool newline=end<chars.size() && chars[end].ch=='\n';
        if(!newline && end<chars.size() && space>first) end=space;
        Line next;
        for(auto i=first;i<end;++i) append(next,QString(chars[i].ch),*chars[i].style);
        lines.append(std::move(next));
        first=end;
        if(first<chars.size() && (newline || chars[first].ch==' ')) ++first;
    }
    return lines;
}

class History {
    struct Message {Line line;qint64 time;};
    QList<Message> messages,rows;
    Line actionBar;
    qint64 actionTime=0;
    int scroll=0,columns=0,visible=1;
    bool unicode=false,unread=false;
public:
    void clear() {messages.clear();rows.clear();actionBar.clear();close();}
    void close() {scroll=0;unread=false;}
    void add(Line line,qint64 time,Font &font,bool focused,int channel=0) {
        if(channel==2) {actionBar=std::move(line);actionTime=time;return;}
        if(line.isEmpty()) return;
        auto added=wrap(line,font,std::max(1,columns));
        messages.append({std::move(line),time});
        if(messages.size()>100) messages.removeFirst();
        if(focused && scroll) {scroll+=added.size();unread=true;}
        for(auto &row:added) rows.append({std::move(row),time});
        while(rows.size()>100) rows.removeFirst();
        move(0);
    }
    void move(int amount) {
        scroll=std::clamp(scroll+amount,0,std::max(0,int(rows.size())-visible));
        if(!scroll) unread=false;
    }
    int page() const {return std::max(1,visible-1);}
    void layout(Font &font,int width,int rowsVisible) {
        visible=rowsVisible;
        if(columns!=width || unicode!=font.unicode) {
            columns=width;unicode=font.unicode;rows.clear();close();
            for(const auto &m:messages) for(auto &row:wrap(m.line,font,columns)) rows.append({std::move(row),m.time});
            while(rows.size()>100) rows.removeFirst();
        }
        move(0);
    }
    void paint(QPainter &p,Font &font,int height,float scale,float opacity,bool full,bool colors,qint64 now) const {
        p.save();
        p.translate(2,height-28);
        p.scale(scale,scale);
        for(int i=0;i<visible && i+scroll<rows.size();++i) {
            const auto &m=rows[rows.size()-1-scroll-i];
            const double fade=full?1.:std::clamp((10000.-(now-m.time))/1000.,0.,1.);
            const double alpha=fade*fade*(.1+.9*opacity);
            if(alpha*255<=3) continue;
            p.setOpacity(alpha);
            p.fillRect(0,-9*(i+1),columns+4,9,QColor(0,0,0,127));
            draw(p,font,0,-9*i-8,m.line,colors);
        }
        p.setOpacity(1);
        if(full && rows.size()>visible) {
            int total=int(rows.size())*10,show=visible*10;
            int top=-scroll*show/int(rows.size()),length=show*show/total;
            int alpha=scroll?170:96;
            p.fillRect(-3,top-length,2,length,QColor::fromRgba((alpha<<24)|(unread?0xcc3333:0x3333aa)));
            p.fillRect(-2,top-length,1,length,QColor(204,204,204,alpha));
        }
        p.restore();
    }
    void paintAction(QPainter &p,Font &font,int w,int h,qint64 now,bool colors) const {
        auto age=now-actionTime;
        if(actionBar.isEmpty() || age>=3000) return;
        int span=0;for(const auto &part:actionBar) span+=width(font,part);
        p.save();p.setOpacity(std::clamp((3000.-age)/1000.,0.,1.));
        draw(p,font,(w-span)/2,h-68,actionBar,colors);p.restore();
    }
    Style clicked(const Font &font,QPoint at,int height,float scale) const {
        if(at.x()<2 || at.y()>=height-28) return {};
        int row=int((height-29-at.y())/(scale*9));
        if(row>=visible || row+scroll>=rows.size()) return {};
        int x=int((at.x()-2)/scale);
        for(const auto &part:rows[rows.size()-1-scroll-row].line) {
            x-=width(font,part);
            if(x<0) return part.style;
        }
        return {};
    }
};
}
