// SPDX-License-Identifier: GPL-2.0-or-later
#include "panel-visuals.hpp"
#include <QMap>
#include <QPainterPath>
#include <algorithm>
#include <cmath>
#include <iterator>
namespace LookoutVisuals {
namespace {
struct Tone {const char *top,*bottom,*text,*muted,*edge,*accent,*secondary,*warning,*critical;};
struct Theme {const char *id,*name;Tone light,dark;};

constexpr Theme themes[]{
 {"obs","Follow OBS",
  {"#f6f8f9","#f6f8f9","#233138","#435765","#a5b2ba","#356aab","#96540e","#875009","#a62b45"},
  {"#15191e","#15191e","#f3f6fa","#b4c0cc","#39434d","#98bbeb","#f4b273","#f9d393","#ff99aa"}},
 {"limestone","Limestone",
  {"#faf8f0","#ece8da","#282720","#514f45","#a29f87","#61604e","#784d60","#745009","#9b293a"},
  {"#292824","#1b1b19","#f7f1dd","#ccc5b5","#6f6a60","#ded5a4","#f5aebd","#f0ce76","#ffabb2"}},
 {"rosewater","Rosewater",
  {"#fff3f0","#f5e3de","#431f22","#734a50","#c28b94","#943848","#3a616e","#774811","#9f2634"},
  {"#3b202d","#261721","#ffe9e3","#e2b8bf","#936071","#ffadc1","#a1d8d5","#f8ce86","#ffb0a0"}},
 {"celadon","Celadon",
  {"#edf6dc","#dcebd0","#223322","#425b42","#87a076","#356744","#6e4c79","#6a4c09","#982f51"},
  {"#1b3325","#10231e","#ebfae3","#b3cfb2","#507f61","#a5e1ab","#deb5f3","#f3d179","#ffacc0"}},
 {"cobalt","Cobalt",
  {"#edf1ff","#dce6ff","#182744","#435880","#829bd4","#244eb4","#8c365d","#775009","#a22c48"},
  {"#1f3264","#101c43","#f0f4ff","#bdc9eb","#5979c4","#a5c5ff","#ffc099","#ffdb82","#ffacc5"}},
 {"saffron","Saffron",
  {"#fff3cc","#f5e4a7","#37280c","#615122","#b39757","#81570c","#425f79","#6c4908","#932a44"},
  {"#3a2c13","#241c13","#fff1cf","#e2ca9b","#917844","#ffda76","#a9cbe8","#ffcea3","#ffa8b6"}},
 {"monochrome","Black & White",
  {"#ffffff","#ffffff","#151515","#575757","#b8b8b8","#242424","#686868","#754900","#a12636"},
  {"#121212","#121212","#f5f5f5","#bcbcbc","#464646","#f2f2f2","#a0a0a0","#ffc86a","#ff929d"}}
};
}
QStringList themeIds(){
 QStringList ids;
 for(const auto &theme:themes)ids.append(QString::fromLatin1(theme.id));
 return ids;
}
QStringList themeNames(){
 QStringList names;
 for(const auto &theme:themes)names.append(QString::fromLatin1(theme.name));
 return names;
}
QString themeId(const QString &saved,int legacyIndex){
 if(themeIds().contains(saved))return saved;
 static const QMap<QString,QString> retired{
  {"graphite","limestone"},{"layered","rosewater"},{"minimal","celadon"},
  {"studio","cobalt"},{"signal","saffron"},{"orchid","rosewater"}
 };
 if(!saved.isEmpty())return retired.value(saved,QStringLiteral("obs"));
 static const QStringList legacy{"obs","obs","rosewater","saffron","cobalt","rosewater","saffron","celadon","cobalt"};
 return legacy.value(legacyIndex,QStringLiteral("obs"));
}
QStringList chartStyleIds(){return {"area","columns","dots"};}
QStringList chartStyleNames(){return {"Filled area","Columns","Sample dots"};}
QString chartStyleId(const QString &saved){
 if(chartStyleIds().contains(saved))return saved;
 return saved=="stepped"?QStringLiteral("columns"):QStringLiteral("area");
}
QPalette overlayTheme(const QString &id,bool dark){
 const auto match=std::find_if(std::begin(themes),std::end(themes),[&](const Theme &theme){return id==QLatin1String(theme.id);});
 const auto &theme=match!=std::end(themes)?*match:themes[0];
 const auto &tone=dark?theme.dark:theme.light;
 QPalette palette;
 palette.setColor(QPalette::Window,QColor(tone.top));
 palette.setColor(QPalette::Base,QColor(tone.bottom));
 palette.setColor(QPalette::WindowText,QColor(tone.text));
 palette.setColor(QPalette::Text,QColor(tone.text));
 palette.setColor(QPalette::PlaceholderText,QColor(tone.muted));
 palette.setColor(QPalette::Mid,QColor(tone.edge));
 palette.setColor(QPalette::Highlight,QColor(tone.accent));
 palette.setColor(QPalette::BrightText,QColor(tone.secondary));
 palette.setColor(QPalette::Link,QColor(tone.warning));
 palette.setColor(QPalette::LinkVisited,QColor(tone.critical));
 return palette;
}
QPalette panelPalette(const QPalette &native,int design,bool dark){
 return design==0?native:overlayTheme(themeIds().value(design,QStringLiteral("obs")),dark);
}
void paintCardSurface(QPainter &painter,const QRectF &card,const QPalette &palette,int design,double opacity){
 opacity=std::clamp(opacity,0.0,1.0);painter.save();painter.setRenderHint(QPainter::Antialiasing);painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
 QColor top=palette.color(QPalette::Window),bottom=design?palette.color(QPalette::Base):top;top.setAlphaF(opacity);bottom.setAlphaF(opacity);
 QLinearGradient surface(card.topLeft(),card.bottomLeft());surface.setColorAt(0,top);surface.setColorAt(1,bottom);painter.setPen(Qt::NoPen);painter.setBrush(surface);painter.drawRoundedRect(card,PanelRadius,PanelRadius);
 QColor edge=palette.color(QPalette::Mid);edge.setAlphaF(opacity*.55);painter.setPen(QPen(edge,BorderWidth));painter.setBrush(Qt::NoBrush);painter.drawRoundedRect(card.adjusted(.5,.5,-.5,-.5),PanelRadius,PanelRadius);painter.restore();
}
void roundWidget(QWidget *widget,int radius){
 if(widget->size().isEmpty())return;
 QPainterPath shape;shape.addRoundedRect(QRectF(widget->rect()),radius,radius);
 const QRegion mask(shape.toFillPolygon().toPolygon());if(widget->mask()!=mask)widget->setMask(mask);
}
}
