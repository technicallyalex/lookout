// SPDX-License-Identifier: GPL-2.0-or-later
#include "panel-visuals.hpp"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>
#include <cstdlib>
#include <cmath>
void check(bool value,const char *message){if(!value){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}}
double luminance(QColor c){auto linear=[](double v){return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);};return .2126*linear(c.redF())+.7152*linear(c.greenF())+.0722*linear(c.blueF());}
double contrast(QColor a,QColor b){double x=luminance(a),y=luminance(b);return (std::max(x,y)+.05)/(std::min(x,y)+.05);}
int main(int argc,char **argv){QApplication app(argc,argv);
 const auto ids=LookoutVisuals::themeIds();
 check(ids==QStringList({"obs","limestone","rosewater","celadon","cobalt","saffron","monochrome"}),
       "Black & White is available alongside the existing themes");
 for(bool dark:{false,true}){
  const auto palette=LookoutVisuals::overlayTheme("monochrome",dark);
  for(auto role:{QPalette::Window,QPalette::Base,QPalette::WindowText,QPalette::PlaceholderText,
                 QPalette::Mid,QPalette::Highlight,QPalette::BrightText}){
   const auto ink=palette.color(role);
   check(ink.red()==ink.green() && ink.green()==ink.blue(),"Black & White uses achromatic surfaces and readings");
  }
  check(palette.color(QPalette::Link).saturation()>0 && palette.color(QPalette::LinkVisited).saturation()>0,
        "Black & White preserves warning and critical colors");
 }
 check(LookoutVisuals::themeId("graphite",0)=="limestone" &&
       LookoutVisuals::themeId("orchid",0)=="rosewater" &&
       LookoutVisuals::themeId("",7)=="celadon" && LookoutVisuals::themeId("obs",2)=="obs",
       "retired presets resolve to their replacements without overriding Follow OBS");
 check(LookoutVisuals::chartStyleId("area")=="area" && LookoutVisuals::chartStyleId("stepped")=="columns" &&
       LookoutVisuals::chartStyleId("grid")=="area" && LookoutVisuals::chartStyleId("dots")=="dots",
       "old chart settings resolve to the new styles");
 for(const auto &theme:ids)for(bool dark:{false,true}){
  const auto colors=LookoutVisuals::overlayTheme(theme,dark);
  for(auto background:{QPalette::Window,QPalette::Base})for(auto role:{QPalette::WindowText,QPalette::PlaceholderText,QPalette::Link,QPalette::LinkVisited}){
   const auto surface=colors.color(background);
   const auto ink=colors.color(role);
   if(contrast(surface,ink)<4.5)std::fprintf(stderr,"%s %s role %d contrast %.2f\n",qPrintable(theme),dark?"dark":"light",int(role),contrast(surface,ink));
   check(contrast(surface,ink)>=4.5,"theme text and alert colors meet contrast across the card");
   if(role==QPalette::Link || role==QPalette::LinkVisited){
    const double mix=dark?.09:.07;
    const auto callout=QColor::fromRgbF(surface.redF()*(1-mix)+ink.redF()*mix,
     surface.greenF()*(1-mix)+ink.greenF()*mix,surface.blueF()*(1-mix)+ink.blueF()*mix);
    check(contrast(callout,ink)>=4.5,"theme alert text remains readable on its tinted callout");
   }
  }
  for(auto background:{QPalette::Window,QPalette::Base})for(auto role:{QPalette::Highlight,QPalette::BrightText})
   check(contrast(colors.color(background),colors.color(role))>=3.0,"both chart series contrast with the full card");
  check(colors.color(QPalette::Link)!=colors.color(QPalette::LinkVisited),"warnings and critical alerts use distinct hues");
 }
 for(int design=1;design<ids.size();++design)for(bool dark:{false,true}){const auto colors=LookoutVisuals::panelPalette(app.palette(),design,dark);
  for(double opacity:{0.0,.25,1.0}){QImage image(160,100,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);QPainter p(&image);LookoutVisuals::paintCardSurface(p,QRectF(4,4,152,92),colors,design,opacity);p.end();check(image.pixelColor(0,0).alpha()==0 && image.pixelColor(4,4).alpha()==0,"rounded surfaces do not paint square corner fragments");check(std::abs(image.pixelColor(80,50).alpha()-int(opacity*255))<=1,"opacity applies consistently without accumulating decoration alpha");}
 }
 check(LookoutVisuals::panelPalette(app.palette(),0,false)==app.palette(),"Follow OBS keeps the native palette");
 const auto snapshotDirectory=qEnvironmentVariable("LOOKOUT_QA_SNAPSHOTS");
 if(!snapshotDirectory.isEmpty()){
  QJsonArray samples;
  for(const auto &theme:ids)for(bool dark:{false,true}){
   const auto palette=LookoutVisuals::overlayTheme(theme,dark);
   const auto color=[&](QPalette::ColorRole role){return palette.color(role).name();};
   samples.append(QJsonObject{{"design",theme},{"dark",dark},{"top",color(QPalette::Window)},
    {"bottom",color(QPalette::Base)},{"text",color(QPalette::WindowText)},{"muted",color(QPalette::PlaceholderText)},
    {"edge",color(QPalette::Mid)},{"accent",color(QPalette::Highlight)},{"secondary",color(QPalette::BrightText)},
    {"alertWarning",color(QPalette::Link)},{"alertCritical",color(QPalette::LinkVisited)}});
  }
  QFile output(QDir(snapshotDirectory).filePath("panel-theme-fixtures.json"));
  const auto json=QJsonDocument(samples).toJson();
  check(output.open(QIODevice::WriteOnly) && output.write(json)==json.size(),"export live theme palettes for renderer screenshots");
 }
 std::puts("PASS: preset migration, palette contrast, rounded surfaces and opacity");}
