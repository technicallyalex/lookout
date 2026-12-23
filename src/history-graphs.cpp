// SPDX-License-Identifier: GPL-2.0-or-later
#include "history-graphs.hpp"
#include <QPainter>
#include <QPainterPath>
#include <QFontMetricsF>
#include <algorithm>
#include <cmath>
HistoryGraphs::HistoryGraphs(QWidget *parent):QWidget(parent){QSizePolicy policy(QSizePolicy::Preferred,QSizePolicy::Preferred);policy.setHeightForWidth(true);setSizePolicy(policy);setMinimumWidth(1);}
void HistoryGraphs::append(Sample sample){
 if(source_)return;
 if(!history_.empty() && sample.timeMs-history_.back().timeMs<1900)return;
 history_.push_back(sample);
 while(history_.size()>512 || (history_.size()>1 && history_[1].timeMs<sample.timeMs-900000))history_.pop_front();
 if(isVisible())update();
}
void HistoryGraphs::clearHistory(){if(!source_)history_.clear();if(isVisible())update();}
void HistoryGraphs::configure(int seconds,const std::array<bool,Count> &selected,const std::array<double,Count> &thresholds){
 seconds=std::clamp(seconds,30,900);if(seconds==seconds_ && selected==selected_ && thresholds==thresholds_)return;
 seconds_=seconds;selected_=selected;thresholds_=thresholds;updateGeometry();if(isVisible())update();
}
void HistoryGraphs::setCompactMetrics(const std::array<bool,Count> &compact){if(compact_==compact)return;compact_=compact;setMinimumWidth(1);updateGeometry();if(isVisible())update();}
void HistoryGraphs::setMetricIcons(const std::array<QIcon,Count> &icons){metricIcons_=icons;if(isVisible())update();}
void HistoryGraphs::setChartStyle(ChartStyle style){if(style_==style)return;style_=style;if(isVisible())update();}
void HistoryGraphs::setHistorySource(const HistoryGraphs *source){
 for(auto *item=source;item;item=item->source_.data())if(item==this)return;
 if(source_==source)return;
 disconnect(sourceConnection_);source_=source;
 if(source)sourceConnection_=connect(source,&QObject::destroyed,this,[this]{source_=nullptr;update();});
 if(isVisible())update();
}
double HistoryGraphs::uiScale() const {return std::clamp(property("uiScale").isValid()?property("uiScale").toDouble():1.0,0.4,4.0);}
QFont HistoryGraphs::drawingFont() const {
 QFont result=font();const double scale=uiScale();
 if(result.pixelSize()>0)result.setPixelSize(std::max(1,int(std::round(result.pixelSize()/scale))));else result.setPointSizeF(std::max(1.0,result.pointSizeF()/scale));
 return result;
}
int HistoryGraphs::columns(int width) const {return property("columns").toInt()==2 && width>=360*uiScale()?2:1;}
double HistoryGraphs::cardHeight(double logicalWidth,bool compact) const {
 if(compact)return 48;
 const double line=std::max(18.0,std::ceil(QFontMetricsF(drawingFont()).height())+2);
 const bool stacked=logicalWidth<260;
 return 8+line*(stacked?2:1)+6+64+line+8;
}
QVector<QRectF> HistoryGraphs::rectangles(int width) const {
 const double gap=std::clamp(property("cardSpacing").isValid()?property("cardSpacing").toDouble():8.0,0.0,128.0);
 const int cols=columns(width);
 const double cw=std::max(1.0,(width-gap*(cols-1))/cols);
 QVector<QRectF> result;
 double y=0,rowHeight=0;
 for(int i=0;i<Count;++i)if(selected_[i]){
  const int column=result.size()%cols;
  const double height=std::ceil(cardHeight(cw/uiScale(),compact(i))*uiScale());
  result<<QRectF(column*(cw+gap),y,cw,height);
  rowHeight=std::max(rowHeight,height);
  if(column==cols-1){y+=rowHeight+gap;rowHeight=0;}
 }
 return result;
}
int HistoryGraphs::heightForWidth(int width) const {
 double bottom=0;for(const auto &card:rectangles(width))bottom=std::max(bottom,card.bottom());
 return int(std::ceil(bottom));
}
QVector<QRectF> HistoryGraphs::cardRects() const {return rectangles(width());}
QRectF HistoryGraphs::metricRect(int metric) const {
 if(metric<0 || metric>=Count || !selected_[metric])return {};
 int index=0;for(int i=0;i<metric;++i)index+=selected_[i];return rectangles(width())[index];
}
QPainterPath HistoryGraphs::curve(const QVector<QPointF> &points,bool smooth){
 QPainterPath path;if(points.isEmpty())return path;path.moveTo(points.first());
 for(int i=1;i<points.size();++i){
  const auto previous=points[i-1],current=points[i];
  const double middle=(previous.x()+current.x())/2;
  if(smooth)path.cubicTo(QPointF(middle,previous.y()),QPointF(middle,current.y()),current);
  else path.lineTo(current);
 }
 return path;
}
void HistoryGraphs::paintSeries(QPainter &p,const QRectF &plot,const QVector<QVector<QPointF>> &segments,
 ChartStyle style,QColor ink,QColor surface,bool mini,bool hasCurrent,int series,int seriesCount){
 if(segments.isEmpty() || plot.width()<=1 || plot.height()<=1)return;
 const auto latest=segments.last().last();
 p.setPen(Qt::NoPen);
 p.setBrush(ink);
 if(style==ChartStyle::Columns){
  const int bins=std::max(1,int(plot.width()/(mini?6:9)));
  const double step=plot.width()/bins,span=step*.76/seriesCount,barWidth=span*.82;
  QVector<double> heights(bins,INFINITY);
  for(const auto &segment:segments)for(const auto &point:segment){
   const int bucket=std::clamp(int((point.x()-plot.left())/step),0,bins-1);
   heights[bucket]=std::min(heights[bucket],point.y());
  }
  ink.setAlphaF(.74);
  p.setBrush(ink);
  for(int bucket=0;bucket<bins;++bucket)if(std::isfinite(heights[bucket])){
   const double x=plot.left()+step*(bucket+.12)+span*series;
   const double y=std::min(plot.bottom()-1,heights[bucket]);
   const double radius=std::min({2.0,barWidth/2,plot.bottom()-y});
   QPainterPath bar;
   bar.moveTo(x,plot.bottom());bar.lineTo(x,y+radius);
   bar.quadTo(x,y,x+radius,y);bar.lineTo(x+barWidth-radius,y);
   bar.quadTo(x+barWidth,y,x+barWidth,y+radius);
   bar.lineTo(x+barWidth,plot.bottom());bar.closeSubpath();
   p.drawPath(bar);
  }
  return;
 }
 for(const auto &segment:segments){
  if(style==ChartStyle::Dots || segment.size()==1){
   double lastX=-INFINITY;
   for(const auto &point:segment)if(point.x()-lastX>=(mini?4:5)){
    const double radius=mini?1.4:1.8;
    p.setPen(Qt::NoPen);p.setBrush(ink);p.drawEllipse(point,radius,radius);lastX=point.x();
   }
   continue;
  }
  const QPainterPath line=curve(segment,true);
  QPainterPath area=line;
  area.lineTo(segment.last().x(),plot.bottom());area.lineTo(segment.first().x(),plot.bottom());area.closeSubpath();
  QLinearGradient fill(plot.topLeft(),plot.bottomLeft());
  QColor top=ink,middle=ink,bottom=ink;
  top.setAlphaF(.46);middle.setAlphaF(.25);bottom.setAlphaF(.07);
  fill.setColorAt(0,top);fill.setColorAt(.58,middle);fill.setColorAt(1,bottom);
  p.fillPath(area,fill);
  p.setPen(QPen(ink,mini?1.5:2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.setBrush(Qt::NoBrush);p.drawPath(line);
 }
 if(hasCurrent){
  p.setPen(QPen(ink,mini?1:1.5));p.setBrush(surface);
  const double radius=mini?2:3;
  const double inset=std::min(radius,plot.width()/2);
  p.drawEllipse(QPointF(std::clamp(latest.x(),plot.left()+inset,plot.right()-inset),latest.y()),radius,radius);
 }
}

void HistoryGraphs::paintEvent(QPaintEvent *){
 const double scale=uiScale();QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.scale(scale,scale);
 const QFont base=drawingFont();p.setFont(base);const double lineHeight=std::max(18.0,std::ceil(QFontMetricsF(base).height())+2);
 const QColor text=palette().color(QPalette::WindowText),muted=palette().color(QPalette::PlaceholderText),grid=palette().color(QPalette::Mid);

 const auto &history=samples();const qint64 now=history.empty()?0:history.back().timeMs,begin=now-qint64(seconds_)*1000;
 bool any=false;
 for(int metric=0;metric<Count;++metric){if(!selected_[metric])continue;any=true;const bool mini=compact(metric);
  const QRectF physical=metricRect(metric);QRectF card(physical.x()/scale,physical.y()/scale,physical.width()/scale,physical.height()/scale),cell=card.adjusted(8,8,-8,-8);
  const bool stacked=card.width()<260;const double headerHeight=lineHeight*(stacked?2:1);
  const double current=history.empty()?NAN:history.back().values[metric];
  const QColor alertColor=property(QString("metricColor%1").arg(metric).toUtf8().constData()).value<QColor>();const QColor headerColor=alertColor.isValid()?alertColor:text;
  if(mini){
   const int pixels=std::max(20,int(std::ceil(20*scale*devicePixelRatioF())));QPixmap icon=metricIcons_[metric].pixmap(pixels,pixels);icon.setDevicePixelRatio(1);
   if(!icon.isNull() && alertColor.isValid()){QPainter tint(&icon);tint.setCompositionMode(QPainter::CompositionMode_SourceIn);tint.fillRect(icon.rect(),alertColor);}
   p.drawPixmap(QRectF(cell.left(),card.center().y()-10,20,20),icon,QRectF(icon.rect()));
  }else{
  QFont title=base;title.setBold(true);
  p.setFont(title);p.setPen(headerColor);
  const auto label=QString::fromUtf8(metrics[metric].label);
  p.drawText(QRectF(cell.left(),cell.top(),cell.width(),lineHeight),Qt::AlignLeft|Qt::AlignVCenter,label);
  p.setFont(base);
  }
  double minimum=INFINITY,maximum=-INFINITY;for(const auto &sample:history)if(sample.timeMs>=begin && std::isfinite(sample.values[metric])){minimum=std::min(minimum,sample.values[metric]);maximum=std::max(maximum,sample.values[metric]);}
  const bool data=std::isfinite(minimum);if(!data){minimum=0;maximum=metric==0?1:std::max(1.0,thresholds_[metric]*1.25);}
  else if(metric==0){const double padding=std::max(1.0,(maximum-minimum)*0.15);minimum=std::max(0.0,minimum-padding);maximum+=padding;}
  else{minimum=0;maximum=std::max({1.0,thresholds_[metric]*1.25,maximum*1.15});}
  if(metric==3){minimum=0;maximum=100;}
  const QRectF plot=mini?QRectF(cell.left()+32,cell.top(),std::max(1.0,cell.width()-32),32):QRectF(cell.left()+39,cell.top()+headerHeight+6,std::max(1.0,cell.width()-43),64);
  QColor guide=grid;guide.setAlpha(88);p.setPen(QPen(guide,.7));
  const int divisions=mini || property("chartMinimal").toBool()?1:3;
  for(int i=1;i<=divisions;++i){const double y=plot.top()+i*plot.height()/divisions;p.drawLine(QPointF(plot.left(),y),QPointF(plot.right(),y));}
  if(!mini && !property("chartMinimal").toBool()){
  p.setPen(muted);p.drawText(QRectF(cell.left(),plot.top()-lineHeight/2,35,lineHeight),Qt::AlignRight|Qt::AlignVCenter,QString::number(maximum,'f',metric==0?1:0));p.drawText(QRectF(cell.left(),plot.bottom()-lineHeight/2,35,lineHeight),Qt::AlignRight|Qt::AlignVCenter,QString::number(minimum,'f',metric==0?1:0));
  const QString duration=seconds_<60?QStringLiteral("−%1s").arg(seconds_):QStringLiteral("−%1m").arg(seconds_/60);
  p.drawText(QRectF(plot.left(),plot.bottom()+2,70,lineHeight),Qt::AlignLeft|Qt::AlignVCenter,duration);p.drawText(QRectF(plot.right()-40,plot.bottom()+2,40,lineHeight),Qt::AlignRight|Qt::AlignVCenter,"Now");
  }
  p.save();p.setClipRect(plot.adjusted(-1,-1,1,1));
  auto y=[&](double value){return plot.bottom()-3-std::clamp((value-minimum)/(maximum-minimum),0.0,1.0)*(plot.height()-6);};
  if(thresholds_[metric]>=minimum && thresholds_[metric]<=maximum){QColor threshold=palette().color(QPalette::Link);threshold.setAlpha(160);p.setPen(QPen(threshold,1,Qt::DashLine));p.drawLine(QPointF(plot.left(),y(thresholds_[metric])),QPointF(plot.right(),y(thresholds_[metric])));}
  const QColor ink=mini && alertColor.isValid()?alertColor:palette().color(QPalette::Highlight);
  QVector<QVector<QPointF>> segments;QVector<QPointF> points;
  for(const auto &sample:history){if(sample.timeMs<begin)continue;const double value=sample.values[metric];if(!std::isfinite(value)){if(!points.isEmpty()){segments<<points;points.clear();}continue;}points<<QPointF(plot.left()+double(sample.timeMs-begin)/(seconds_*1000.0)*plot.width(),y(value));}
  if(!points.isEmpty())segments<<points;
  paintSeries(p,plot,segments,style_,ink,palette().color(QPalette::Base),mini,std::isfinite(current));
  p.restore();if(!data && !mini){p.setPen(muted);p.drawText(plot,Qt::AlignCenter,"Waiting for samples");}
 }
 if(!any){p.setPen(muted);p.drawText(QRectF(8,8,std::max(1.0,width()/scale-16),cardHeight(width()/scale,false)-16),Qt::AlignCenter|Qt::TextWordWrap,"Select a metric in Settings > Appearance > Layout");}
}
