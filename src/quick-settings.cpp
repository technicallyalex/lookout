// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "quick-bridge.hpp"
#include "lookout.hpp"
#include "audio-levels.hpp"
#include "panel-visuals.hpp"
#include <QApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QScreen>
#include <QSet>
#include <util/dstr.h>
#include <algorithm>
#ifdef _WIN32
#include <windows.h>
#endif

namespace {
const QMap<QString, bool> switches{
 {"showBitrate",true},{"showAlertIcon",true},{"audioLevels",false},{"audioDbScale",false},
 {"showInCaptures",false},{"hoverHiddenPointer",false},
 {"independentCards",false},{"snapCards",true},{"snapScreen",true},
 {"storage",true},{"encoder",true},{"network",true},{"lifecycle",true}
};
struct Range { double initial, minimum, maximum; };
const QMap<QString, Range> numbers{
 {"panelMode",{0,0,2}},{"monitor",{0,0,64}},{"corner",{1,0,3}},
 {"thumbnailPosition",{0,0,4}},{"panelScale",{1,0,4}},{"customSizePercent",{100,45,300}},
 {"offsetX",{24,0,10000}},{"offsetY",{24,0,10000}},{"panelWidth",{520,128,960}},
 {"thumbnailWidth",{320,80,800}},{"cardSpacing",{8,0,64}},{"snapDistance",{12,0,64}},
 {"backgroundOpacity",{100,0,100}},{"logoTheme",{0,0,2}},
 {"chartDetail",{0,0,1}},{"graphWindow",{60,30,900}},
 {"storageWarningPercent",{10,1,99}}
};
const QStringList metrics{"recording","storage","streaming","encoder","camera","network","replay","cpu","memory","disk-time"};
const QStringList transitions{"instant","fade","flash","slide","blur","fall"};

QJsonObject paletteJson(const QPalette &palette)
{
 return {{"background",palette.color(QPalette::Window).name()},
         {"surface",palette.color(QPalette::Base).name()},
         {"text",palette.color(QPalette::WindowText).name()},
         {"muted",palette.color(QPalette::PlaceholderText).name()},
         {"edge",palette.color(QPalette::Mid).name()},
         {"accent",palette.color(QPalette::Highlight).name()}};
}
}

QString QuickPanelBridge::panelTransition() const
{
 const auto style=dock_->settings_.value("panelTransition").toString();
 return transitions.contains(style)?style:QStringLiteral("instant");
}

QString LookoutDock::hoverHideMode() const
{
 if(!settings_.value("hideOnHover",false).toBool())return QStringLiteral("off");
 return settings_.value("hoverHideScope").toString()=="all"?QStringLiteral("all"):QStringLiteral("panel");
}

bool LookoutDock::setHoverHideMode(const QString &mode)
{
 if(mode!="off" && mode!="panel" && mode!="all")return false;
 if(mode!="off")settings_.setValue("hoverHideScope",mode);
 settings_.setValue("hideOnHover",mode!="off");
 return true;
}

QString QuickPanelBridge::panelDesign() const
{
 const auto &settings=dock_->settings_;
 return LookoutVisuals::themeId(settings.value("panelDesign").toString(),settings.value("graphAppearance",0).toInt());
}

QString QuickPanelBridge::chartLines() const
{
 return LookoutVisuals::chartStyleId(dock_->settings_.value("chartLines").toString());
}

int QuickPanelBridge::chartDetail() const
{
 const auto &settings=dock_->settings_;
 const int fallback=settings.value("panelDesign").toString()=="minimal"?1:settings.value("obsDetail",0).toInt();
 return std::clamp(settings.value("chartDetail",fallback).toInt(),0,1);
}

QString QuickPanelBridge::alertColorKey(const QString &key) const
{
 return QStringLiteral("alertColors/%1/%2/%3").arg(panelDesign(),
  dock_->darkLogo()?QStringLiteral("dark"):QStringLiteral("light"),key);
}

QPalette QuickPanelBridge::panelPalette() const
{
 auto palette=LookoutVisuals::overlayTheme(panelDesign(),dock_->darkLogo());
 const auto alertColor=[&](const char *key,QColor fallback){
  const QColor custom(dock_->settings_.value(alertColorKey(QString::fromLatin1(key))).toString());
  return custom.isValid()?custom:fallback;
 };
 palette.setColor(QPalette::Link,alertColor("alertWarningColor",palette.color(QPalette::Link)));
 palette.setColor(QPalette::LinkVisited,alertColor("alertCriticalColor",palette.color(QPalette::LinkVisited)));
 return palette;
}

void QuickPanelBridge::openSettings()
{
#ifdef _WIN32
 if(process_.processId()>0)AllowSetForegroundWindow(DWORD(process_.processId()));
#endif
 settingsOpen_=true;
 lastSettings_.clear();
 publishSettings();
}

void QuickPanelBridge::publishSettings()
{
 if(!authenticated_ || !settingsOpen_)return;
 auto &dock=*dock_;
 QJsonObject values;
 for(auto it=switches.cbegin();it!=switches.cend();++it)
  values[it.key()]=dock.settings_.value(it.key(),it.value()).toBool();
 for(auto it=numbers.cbegin();it!=numbers.cend();++it)
  values[it.key()]=dock.settings_.value(it.key(),it.value().initial).toDouble();
 for(const auto &metric:metrics)values["iconVisible/"+metric]=dock.metricEnabled(metric);
 values["panelDesign"]=panelDesign();
 const auto presentation=dock.panelPresentation();
 values["panelPresentation"]=presentation==LookoutDock::PanelPresentation::Minimal?"minimal":
  presentation==LookoutDock::PanelPresentation::Icons?"icons":"full";
 values["panelTransition"]=panelTransition();
 values["hoverHideMode"]=dock.hoverHideMode();
 values["chartLines"]=chartLines();
 values["chartDetail"]=chartDetail();
 values["textStats"]=dock.textStatsEnabled();
 values["iconVisibility"]=dock.iconVisibility();
 values["graphVisibility"]=dock.graphVisibility();
 for(const auto &metric:HistoryGraphs::metrics)values[QString("graph/")+metric.id]=dock.graphMode(metric.id);
 for(const auto *id:dock.outputGraphIds_)values[QString("graph/")+id]=dock.graphMode(id);
 values["iconStrip"]=dock.iconStripMode();
 values["thumbnail"]=dock.thumbnailEnabled();
 const auto audioSources=dock.ready_?AudioLevels::sources():QJsonArray{};
 const auto audioSelection=dock.settings_.value("audioLevelSources").toStringList();
 for(const auto &entry:audioSources){
  const auto id=entry.toObject()["id"].toString();
  values["audioSource/"+id]=audioSelection.contains(id);
 }
 values["alertWarningColor"]=dock.warningColor(0).name();
 values["alertCriticalColor"]=dock.warningColor(1).name();
 QJsonArray monitors,presets;
 for(auto *screen:QGuiApplication::screens())monitors.append(screen->name());
 for(const auto &preset:dock.settings_.value("positionPresets").toList())
  presets.append(preset.toMap().value("name").toString());
 QMap<obs_hotkey_id,QStringList> bindings;
 if(dock.ready_)obs_enum_hotkey_bindings([](void *data,size_t,obs_hotkey_binding_t *binding){
  dstr label{};
  obs_key_combination_to_str(obs_hotkey_binding_get_key_combination(binding),&label);
  auto &items=*static_cast<QMap<obs_hotkey_id,QStringList>*>(data);
  items[obs_hotkey_binding_get_hotkey_id(binding)].append(QString::fromUtf8(label.array?label.array:""));
  dstr_free(&label);
  return true;
 },&bindings);
 QJsonArray shortcuts;
 for(const auto key:dock.keys_)shortcuts.append(bindings.value(key).join(" / "));
 QJsonArray dockOptions,dockOrder,dockButtonOrder,panelOptions,panelOrder;
 const auto panelOption=[&](const QString &id,const QString &label,const QString &icon){
  panelOptions.append(QJsonObject{{"id",id},{"label",label},{"icon",icon}});
 };
 panelOption("thumbnail","Thumbnail","thumbnail");
 panelOption("alert","Alerts","alerts");
 panelOption("stats","Session stats","stats");
 panelOption("performance","Performance stats","cpu");
 panelOption("active-icons","Icons","layout");
 panelOption("audio-levels","Volume levels","graphs");
 panelOption("bitrate","Bitrate graph","graphs");
 panelOption("replay","Replay Buffer graph","replay");
 for(const auto &metric:HistoryGraphs::metrics)
  panelOption(metric.card,QString::fromUtf8(metric.label)+" graph",metric.id);
 for(const auto &id:dock.panelOrder())panelOrder.append(id);
 QJsonObject statLabels;
 for(const auto &stat:dock.statDefinitions_)statLabels.insert(stat.id,QString::fromUtf8(stat.label.full));
 for(const auto &option:dock.dockButtonOptions_)
  dockOptions.append(QJsonObject{{"id",option.id},{"label",option.label},{"icon",option.icon}});
 for(const auto &id:dock.dockOrder_)dockOrder.append(id);
 for(const auto &id:dock.dockButtonOrder_)dockButtonOrder.append(id);
 QPalette obsPalette=QApplication::palette();
 if((obsPalette.color(QPalette::Window).lightness()<128)!=obs_frontend_is_theme_dark())
  obsPalette.setColor(QPalette::Window,obs_frontend_is_theme_dark()?QColor("#25272b"):QColor("#f1f2f4"));
 const auto colors=panelPalette();
 const QJsonObject previewPalette{
  {"top",colors.color(QPalette::Window).name()},{"bottom",colors.color(QPalette::Base).name()},
  {"text",colors.color(QPalette::WindowText).name()},{"muted",colors.color(QPalette::PlaceholderText).name()},
  {"edge",colors.color(QPalette::Mid).name()},{"accent",colors.color(QPalette::Highlight).name()},
  {"dark",colors.color(QPalette::Window).lightness()<128}};
 const QJsonObject state{{"values",values},{"panelPalette",previewPalette},{"monitors",monitors},{"presets",presets},{"shortcuts",shortcuts},
  {"themeIds",QJsonArray::fromStringList(LookoutVisuals::themeIds())},
  {"themeNames",QJsonArray::fromStringList(LookoutVisuals::themeNames())},
  {"chartStyleIds",QJsonArray::fromStringList(LookoutVisuals::chartStyleIds())},
  {"chartStyleNames",QJsonArray::fromStringList(LookoutVisuals::chartStyleNames())},
  {"shortcutLabels",QJsonArray::fromStringList(dock.shortcutLabels())},
  {"statLabels",statLabels},{"audioSources",audioSources},
  {"dockOptions",dockOptions},{"dockOrder",dockOrder},{"dockButtonOrder",dockButtonOrder},{"dockLabels",dock.dockShowsLabels()},
  {"panelOptions",panelOptions},{"panelOrder",panelOrder},
  {"panelOrderCustomized",dock.settings_.contains("panelOrder")},
  {"canUndoPanelOrder",dock.canUndoPanelOrder()},
  {"editing",dock.editMode_},{"hasAlerts",dock.alertActive_ || dock.sessionNotice_},
  {"hasPreview",dock.alertPreviewUntil_>dock.alertPreviewClock_.elapsed()},
  {"alertPreviewTitle",dock.previewAlertTitle_},
  {"thumbnailAlertPreview",dock.thumbnailAlertPreview_.isActive()},
  {"transitionPreview",transitionPreviewActive()},
  {"dark",obs_frontend_is_theme_dark()},{"logoDark",dock.darkLogo()},
  {"palette",paletteJson(obsPalette)},{"captureStatus",dock.captureStatus_},
  {"overlayStatus",dock.panelMode()==2 ? "Panels and alerts are off" : !dock.panelWarningReason_.isEmpty() ? "Panels paused" :
    dock.quickVisible_ ? "Panels enabled" : dock.panelMode()==0 ? "Waiting for an alert" : "No panels visible"},
  {"shortcutError",shortcutError_},
  {"version",QStringLiteral(LOOKOUT_VERSION)},{"build",QStringLiteral(LOOKOUT_BUILD)},
  {"canRestartObs",dock.ready_ && !dock.transitioningOutputs_ &&
   !dock.recordingActive_ && !dock.streamingActive_ && !dock.replayActive_ && !dock.cameraActive_},
  {"portableObs",QCoreApplication::arguments().contains("--portable") || QCoreApplication::arguments().contains("-p")}};
 const auto bytes=QJsonDocument(state).toJson(QJsonDocument::Compact);
 if(bytes==lastSettings_)return;
 send({{"type","settings"},{"state",state},{"open",lastSettings_.isEmpty()}});
 lastSettings_=bytes;
}

void QuickPanelBridge::settingsCommand(const QJsonObject &message)
{
 if(message["action"]=="restartObs"){
  QTimer::singleShot(0,this,[this]{
   const auto decline=[this](const QString &reason){send({{"type","updateRestartDeclined"},{"reason",reason}});};
   if(!settingsOpen_ || !dock_->ready_){
    decline("OBS is not available for an automatic restart.");
    return;
   }
   if(dock_->transitioningOutputs_ || obs_frontend_recording_active() || obs_frontend_streaming_active() ||
      obs_frontend_replay_buffer_active() || obs_frontend_virtualcam_active()){
    decline("OBS has an active output. lookout left it running.");
    return;
   }
   auto *window=static_cast<QWidget*>(obs_frontend_get_main_window());
   const QPointer<QuickPanelBridge> bridge(this);
   if((!window || QApplication::activeModalWidget() || !window->close()) && bridge)
    decline("OBS did not close automatically.");
  });
  return;
 }
 if(!settingsOpen_)return;
 auto &dock=*dock_;
 const QString action=message["action"].toString();
 const auto value=message["value"];
 const QString key=message["key"].toString();
 auto &settings=dock.settings_;
 if(action=="panelOrder"){
  if(!dock.ready_)return;
  if(value.isString())dock.editPanelOrder(key,value.toString());
  else if(value.isDouble())dock.editPanelOrder(key,"move",value.toInt(-1));
  else return;
  publish();publishSettings();return;
 }
 if(action=="dockLabels" && value.isBool()){
  dock.setDockLabels(value.toBool());
  publishSettings();
  return;
 }
 if(action=="dockButton"){
  if(value.isString())dock.editDockOrder(key,value.toString());
  else if(value.isDouble())dock.editDockOrder(key,"move",value.toInt(-1));
  else return;
  publishSettings();
  return;
 }
 if(action=="close"){
  settingsOpen_=capturingShortcut_=false;
  const bool wasPreviewing=dock.thumbnailAlertPreview_.isActive();
  dock.thumbnailAlertPreview_.stop();
  dock.setEditMode(false);
  finishTransitionPreview();
  if(wasPreviewing)dock.refreshPanel();
  return;
 }
 if(action=="capture"){
  capturingShortcut_=value.toBool();
  if(capturingShortcut_)shortcutError_.clear();
  publishSettings();
  return;
 }
 if(!dock.ready_)return;
 if(action=="shortcut"){
  const int index=message["index"].toInt(-1);
  const int native=value.toInt(0);
  if(index>=0 && index<LookoutDock::HotkeyCount && native>=0 && native<=255){
   const auto keyCode=obs_key_from_virtual_key(native);
   const int mask=message["modifiers"].toInt();
   uint32_t modifiers=0;
   if(mask & 1)modifiers|=INTERACT_SHIFT_KEY;
   if(mask & 2)modifiers|=INTERACT_CONTROL_KEY;
   if(mask & 4)modifiers|=INTERACT_ALT_KEY;
   if(mask & 8)modifiers|=INTERACT_COMMAND_KEY;
   shortcutError_.clear();
   if(native==0) dock.setHotkeyBinding(index,{0,OBS_KEY_NONE});
   else if(keyCode!=OBS_KEY_NONE){
    struct ShortcutCheck {
     obs_hotkey_id target;
     obs_key_combination_t requested;
     bool found=false;
    } check{dock.keys_[index],{modifiers,keyCode}};
    obs_enum_hotkey_bindings([](void *data,size_t,obs_hotkey_binding_t *binding){
     auto &check=*static_cast<ShortcutCheck*>(data);
     const auto combination=obs_hotkey_binding_get_key_combination(binding);
     if(obs_hotkey_binding_get_hotkey_id(binding)!=check.target &&
        combination.key==check.requested.key && combination.modifiers==check.requested.modifiers){
      check.found=true;
      return false;
     }
     return true;
    },&check);
    if(check.found)shortcutError_="That shortcut is already assigned in OBS. Choose another combination.";
    else dock.setHotkeyBinding(index,check.requested);
   }
  }
  publishSettings();
  return;
 }
 if(action=="previewThumbnailAlert"){
  dock.previewThumbnailAlert();
  publishSettings();
  return;
 }
 if(action=="previewTransition"){
  previewTransition();
  return;
 }
 if(action=="edit")dock.setEditMode(value.toBool());
 else if(action=="resetPosition")dock.defaultPosition();
 else if(action=="previewAlert")dock.previewAlert(value.toInt(-1));
 else if(action=="previewAlertColor")dock.previewAlertColor(value.toBool()?1:0);
 else if(action=="resetAlertColors"){settings.remove(alertColorKey("alertWarningColor"));settings.remove(alertColorKey("alertCriticalColor"));}
 else if(action=="dismiss")dock.dismissAlert();
 else if(action=="stopPreview"){
  dock.alertPreviewUntil_=0;dock.alertPreviewMetric_=-1;
  dock.previewAlertTitle_.clear();dock.previewAlertBody_.clear();
 }
 else if(action=="clearHistory"){
  dock.graphs_->clearHistory();dock.bitrates_->clearHistory();dock.replay_->clearHistory();
 }
 else if(action=="savePreset" || action=="loadPreset" || action=="removePreset"){
  const QString name=value.toString().trimmed().left(64);
  if(name.isEmpty())return;
  if(action=="savePreset"){
   const auto presets=settings.value("positionPresets").toList();
   if(std::any_of(presets.cbegin(),presets.cend(),[&](const QVariant &preset){
    return preset.toMap().value("name").toString()==name;
   }))return;
   dock.savePreset(name);
  }
  else if(action=="loadPreset")dock.loadPreset(name);
  else dock.removePreset(name);
 }
 else if(action=="set"){
  if(key=="iconVisibility" || key=="graphVisibility"){
   const int mode=value.toInt(-1);
   if(mode<LookoutDock::VisibilityOn || mode>LookoutDock::VisibilityOff)return;
   dock.setContentPreference(key,mode);
   return;
  }
  else if(key=="textStats" && value.isBool()){
   dock.setContentPreference(key,value.toBool());
   return;
  }
  else if(key.startsWith("graph/") && value.isDouble()){
   const QString id=key.mid(6);
   const int style=value.toInt(-1);
   const bool known=std::any_of(std::begin(HistoryGraphs::metrics),std::end(HistoryGraphs::metrics),
    [&](const auto &metric){return id==metric.id;}) || id=="bitrate" || id=="replay";
   if(!known || style<LookoutDock::GraphOff || style>LookoutDock::GraphFull)return;
   settings.setValue(key,style);
   if(style!=LookoutDock::GraphOff)dock.metricsVisible_=true;
  }
  else if(key.startsWith("audioSource/") && value.isBool()){
   const QString id=key.mid(12);
   const auto sources=AudioLevels::sources();
   if(std::none_of(sources.begin(),sources.end(),[&](const QJsonValue &source){
    return source.toObject()["id"].toString()==id;
   }))return;
   auto selected=settings.value("audioLevelSources").toStringList();
   selected.removeAll(id);
   if(value.toBool())selected.append(id);
   settings.setValue("audioLevelSources",selected);
  }
  else if(key=="thumbnail" && value.isBool())
   settings.setValue("showThumbnail",value.toBool());
  else if(key=="panelPresentation" && (value=="full" || value=="minimal" || value=="icons"))
   settings.setValue(key,value.toString());
  else if(key=="panelDesign" && LookoutVisuals::themeIds().contains(value.toString())){
   settings.setValue("chartLines",chartLines());
   settings.setValue("chartDetail",chartDetail());
   settings.setValue(key,value.toString());
   dock.updateBranding();
  }
  else if(key=="chartLines" && LookoutVisuals::chartStyleIds().contains(value.toString()))
   settings.setValue(key,value.toString());
  else if(key=="panelTransition" && transitions.contains(value.toString()))
   settings.setValue(key,value.toString());
  else if(key=="hoverHideMode"){
   if(!dock.setHoverHideMode(value.toString()))return;
  }
  else if(key=="alertWarningColor" || key=="alertCriticalColor"){
   const QColor color(value.toString());
   if(!color.isValid())return;
   settings.setValue(alertColorKey(key),color.name());
  }
  else if(value.isBool() && (switches.contains(key) || (key.startsWith("iconVisible/") && metrics.contains(key.mid(12))))){
   settings.setValue(key,value.toBool());
   if(value.toBool() && (key=="showBitrate" || key.startsWith("iconVisible/")))
    dock.metricsVisible_=true;
   dock.resetAlertRule(key);
  }
  else if(numbers.contains(key) && value.isDouble()){
   if(key=="logoTheme" && panelDesign()=="obs")return;
   const auto range=numbers.value(key);
   const double number=std::clamp(value.toDouble(),range.minimum,range.maximum);
   if(key=="panelScale"){
    if(int(number)==4)dock.applyCustomSize();
    else dock.applyScalePreset(int(number));
   }else if(key=="customSizePercent"){
    const double scale=number/100;
    settings.setValue(key,int(number));
    settings.setValue("customScale",scale);
    settings.setValue("customPanelWidth",qRound(320*scale)+16);
    settings.setValue("customThumbnailWidth",std::max(80,qRound(320*scale)-16));
    dock.applyCustomSize();
   }else{
    settings.setValue(key,int(number));
    if(key=="thumbnailPosition" && int(number)<2 && settings.contains("panelOrder")){
     auto order=dock.panelOrder();order.removeAll("thumbnail");
     if(int(number)==0)order.prepend("thumbnail");else order.append("thumbnail");
     settings.setValue("panelOrder",order);
    }
    if(key=="monitor" || key=="corner" || key=="offsetX" || key=="offsetY")
     settings.setValue("customPosition",false);
    if(key=="panelWidth" || key=="thumbnailWidth")dock.rememberCustomSize();
    if(key=="storageWarningPercent")dock.updateStorageAlert();
    if(key=="logoTheme")dock.updateBranding(true);
   }
  }else return;
 }else return;
 settings.sync();
 dock.refreshPanel();
 publish();
}
