// SPDX-License-Identifier: GPL-2.0-or-later
#include "audio-levels.hpp"
#include <QJsonObject>
#include <QPainter>
#include <QSet>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <obs.h>
#include <obs-audio-controls.h>
#include <util/platform.h>

namespace {
constexpr float floorDb=-60;
constexpr uint64_t decayTimeout=300000000;
constexpr int margin=8;
}

struct AudioLevels::Meter {
 obs_weak_source_t *source;
 obs_volmeter_t *volume;
 std::atomic<float> peak{floorDb};
 std::atomic<uint64_t> lastAudio{0};

 explicit Meter(obs_source_t *input)
  :source(obs_source_get_weak_source(input)),volume(obs_volmeter_create(OBS_FADER_LOG)){
  if(volume && obs_volmeter_attach_source(volume,input))
   obs_volmeter_add_callback(volume,onAudio,this);
  else {
   obs_volmeter_destroy(volume);
   volume=nullptr;
  }
 }

 ~Meter(){
  if(volume)obs_volmeter_remove_callback(volume,onAudio,this);
  obs_volmeter_destroy(volume);
  obs_weak_source_release(source);
 }

 QJsonObject reading(obs_source_t *input,uint64_t now) const {
  const bool muted=obs_source_muted(input);
  const auto last=lastAudio.load(std::memory_order_acquire);
  const float level=!muted && last && (last>=now || now-last<decayTimeout)
   ? peak.load(std::memory_order_relaxed):floorDb;
  const double db=std::round(std::clamp(level,floorDb,0.0f)*10)/10.0;
  return {{"db",db},{"muted",muted}};
 }

 static void onAudio(void *data,const float *,const float *levels,const float *){
  auto &meter=*static_cast<Meter*>(data);
  float level=floorDb;
  for(int channel=0;channel<MAX_AUDIO_CHANNELS;++channel)
   if(std::isfinite(levels[channel]))level=std::max(level,levels[channel]);
  const auto now=os_gettime_ns();
  const auto previous=meter.lastAudio.load(std::memory_order_relaxed);
  if(previous && now>=previous && now-previous<decayTimeout){
   const auto release=45.0f*float(now-previous)/1000000000.0f;
   level=std::max(level,meter.peak.load(std::memory_order_relaxed)-release);
  }
  meter.peak.store(level,std::memory_order_relaxed);
  meter.lastAudio.store(now,std::memory_order_release);
 }
};

AudioLevels::AudioLevels(QWidget *parent):QWidget(parent){
 setObjectName("panelAudioLevels");
 setAccessibleName("Volume levels");
 QSizePolicy policy(QSizePolicy::Expanding,QSizePolicy::Fixed);
 policy.setHeightForWidth(true);
 setSizePolicy(policy);
}

AudioLevels::~AudioLevels()=default;

QJsonArray AudioLevels::sources(){
 QList<QJsonObject> options;
 obs_enum_sources([](void *data,obs_source_t *source){
  if(obs_source_get_output_flags(source)&OBS_SOURCE_AUDIO){
   auto &result=*static_cast<QList<QJsonObject>*>(data);
   result.append(QJsonObject{{"id",QString::fromUtf8(obs_source_get_uuid(source))},
      {"name",QString::fromUtf8(obs_source_get_name(source))}});
  }
  return true;
 },&options);
 std::sort(options.begin(),options.end(),[](const auto &a,const auto &b){
  return a["name"].toString().localeAwareCompare(b["name"].toString())<0;
 });
 QJsonArray result;
 for(const auto &option:options)result.append(option);
 return result;
}

void AudioLevels::selectSources(const QStringList &ids){
 const QSet<QString> selected(ids.begin(),ids.end());
 const auto oldCount=meters_.size();
 for(auto it=meters_.begin();it!=meters_.end();){
  if(!selected.contains(it->first))it=meters_.erase(it);
  else ++it;
 }
 for(const auto &id:selected){
  auto *source=obs_get_source_by_uuid(id.toUtf8().constData());
  auto existing=meters_.find(id);
  if(source && (obs_source_get_output_flags(source)&OBS_SOURCE_AUDIO)){
   if(existing==meters_.end() || !obs_weak_source_references_source(existing->second->source,source)){
    auto meter=std::make_unique<Meter>(source);
    if(meter->volume)meters_.insert_or_assign(id,std::move(meter));
    else if(existing!=meters_.end())meters_.erase(existing);
   }
  }else if(existing!=meters_.end()){
   meters_.erase(existing);
  }
  obs_source_release(source);
 }
 if(oldCount!=meters_.size())updateGeometry();
 update();
}

QJsonArray AudioLevels::readings(bool includeLevels) const {
 QList<QJsonObject> rows;
 const auto now=os_gettime_ns();
 for(const auto &[id,meter]:meters_){
  auto *source=obs_weak_source_get_source(meter->source);
  if(!source)continue;
  auto row=includeLevels?meter->reading(source,now):QJsonObject{};
  row["id"]=id;
  row["name"]=QString::fromUtf8(obs_source_get_name(source));
  rows.append(row);
  obs_source_release(source);
 }
 std::sort(rows.begin(),rows.end(),[](const auto &a,const auto &b){
  return a["name"].toString().localeAwareCompare(b["name"].toString())<0;
 });
 QJsonArray result;
 for(const auto &row:rows)result.append(row);
 return result;
}

QJsonObject AudioLevels::meterLevels() const {
 QJsonObject levels;
 const auto now=os_gettime_ns();
 for(const auto &[id,meter]:meters_){
  auto *source=obs_weak_source_get_source(meter->source);
  if(!source)continue;
  levels[id]=meter->reading(source,now);
  obs_source_release(source);
 }
 return levels;
}

void AudioLevels::setDbScaleVisible(bool visible){
 if(showDbScale_==visible)return;
 showDbScale_=visible;
 updateGeometry();
 update();
}

int AudioLevels::heightForWidth(int) const {
 const int line=fontMetrics().height();
 return 2*margin+line+4+int(meters_.size())*(line+12)+(showDbScale_?line+6:0);
}

QSize AudioLevels::sizeHint() const {return {200,heightForWidth(200)};}

void AudioLevels::paintEvent(QPaintEvent *){
 QPainter painter(this);
 painter.setPen(palette().color(QPalette::WindowText));
 const int line=fontMetrics().height(), rowWidth=std::max(1,width()-2*margin);
 const auto position=[rowWidth](double db){return qRound(rowWidth*(db-floorDb)/-floorDb);};
 const std::array<int,4> edges{-60,-20,-9,0};
 const std::array<QColor,3> zones{QColor("#38a66a"),QColor("#e5b536"),QColor("#e45757")};
 int y=margin;
 painter.drawText(QRect(margin,y,rowWidth,line),Qt::AlignVCenter,"Volume levels");
 y+=line+4;
 for(const auto &value:readings()){
  const auto row=value.toObject();
  const int db=qRound(row["db"].toDouble());
  const QString valueText=row["muted"].toBool()?"Muted":db==floorDb?"−∞":QString::number(db)+" dB";
  const int valueWidth=fontMetrics().horizontalAdvance(valueText)+4;
  const auto name=fontMetrics().elidedText(row["name"].toString(),Qt::ElideRight,std::max(0,rowWidth-valueWidth));
  painter.drawText(QRect(margin,y,rowWidth-valueWidth,line),Qt::AlignVCenter,name);
  painter.drawText(QRect(margin,y,rowWidth,line),Qt::AlignRight|Qt::AlignVCenter,valueText);
  const QRect track(margin,y+line+2,rowWidth,4);
  if(showDbScale_){
   for(size_t zone=0;zone<zones.size();++zone){
    const int start=position(edges[zone]), end=position(edges[zone+1]);
    QColor dim=zones[zone];dim.setAlpha(75);
    painter.fillRect(track.x()+start,track.y(),end-start,track.height(),dim);
    const int filled=std::clamp(position(db)-start,0,end-start);
    painter.fillRect(track.x()+start,track.y(),filled,track.height(),zones[zone]);
   }
  }else{
   painter.fillRect(track,palette().color(QPalette::Mid));
   const QColor color=db>=-3?QColor("#e45757"):db>=-12?QColor("#d49936"):QColor("#38a66a");
   painter.fillRect(QRect(track.topLeft(),QSize(position(db),track.height())),color);
  }
  y+=line+12;
 }
 if(showDbScale_){
  const QList<int> ticks=rowWidth>=190?QList<int>{-60,-40,-20,-9,0}:QList<int>{-60,-30,0};
  for(const int db:ticks){
   const int mark=std::min(rowWidth-1,position(db));
   const QString label=QString::number(db)+(db==0?" dB":"");
   const int labelWidth=fontMetrics().horizontalAdvance(label);
   const int labelX=std::clamp(mark-labelWidth/2,0,std::max(0,rowWidth-labelWidth));
   painter.drawLine(margin+mark,y,margin+mark,y+3);
   painter.drawText(QRect(margin+labelX,y+4,labelWidth,line),Qt::AlignLeft,label);
  }
 }
}
