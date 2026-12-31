// SPDX-License-Identifier: GPL-2.0-or-later
#include "lookout.hpp"
#include "audio-levels.hpp"
#include "settings-migration.hpp"
#include "panel-visuals.hpp"
#include "lookout-brand.hpp"
#include "quick-bridge.hpp"
#include <QJsonArray>
#include <QApplication>
#include <QTemporaryDir>
#include <QEventLoop>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QDialog>
#include <QGroupBox>
#include <QPushButton>
#include <QTabWidget>
#include <QScrollArea>
#include <QScrollBar>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QKeyEvent>
#include <QScreen>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QMouseEvent>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif
#include <QRegularExpression>
#include <QJsonDocument>
#include <util/config-file.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <graphics/vec4.h>
#include <obs-source.h>
#include <util/platform.h>
namespace {
bool replayTesting=false;obs_output_t *replayTestOutput=nullptr;std::atomic<int> qaVideoColor{0};
QString obsTestPath(const QString &relative)
{
 return qEnvironmentVariable("LOOKOUT_OBS_ROOT","C:/Program Files/obs-studio")+"/"+relative;
}
void qaDraw(void*,uint32_t,uint32_t)
{
 vec4 color;
 if(qaVideoColor==2){
  static unsigned step=0;
  vec4_set(&color,.08f,.10f+float(step++%12)*.06f,.9f,1);
 }else if(qaVideoColor==1)vec4_set(&color,.9f,.15f,.05f,1);
 else vec4_set(&color,.08f,.36f,.9f,1);
 gs_clear(GS_CLEAR_COLOR,&color,1,0);
}
}
struct LookoutTestAccess {
 static bool sampling(const LookoutDock &dock){return dock.timer_.isActive();}
 static void quickMigration(LookoutDock &dock){
  const QString executable=qEnvironmentVariable("LOOKOUT_QUICK_QA");if(executable.isEmpty())return;
  auto wait=[](int ms){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();};
  QVariantMap saved;for(const auto &key:dock.settings_.allKeys())saved[key]=dock.settings_.value(key);
  // Exercise the normal OBS scene render. A pre-render clear can otherwise
  // populate the texture early enough to hide a broken thumbnail callback.
  obs_source_info solid{};
  solid.id="lookout_thumbnail_regression";
  solid.type=OBS_SOURCE_TYPE_INPUT;
  solid.output_flags=OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW;
  solid.get_name=[](void *){return "lookout test color";};
  solid.create=[](obs_data_t *,obs_source_t *source)->void *{return source;};
  solid.destroy=[](void *){};
  solid.get_width=[](void *)->uint32_t{return 1280;};
  solid.get_height=[](void *)->uint32_t{return 720;};
  solid.video_render=[](void *,gs_effect_t *){qaDraw(nullptr,1280,720);};
  obs_register_source(&solid);
  auto *program=obs_source_create(solid.id,"lookout thumbnail test",nullptr,nullptr);
  auto *programScene=obs_scene_create("lookout thumbnail regression scene");
  checkState(program && programScene,"create normal thumbnail program scene");
  auto *programItem=obs_scene_add(programScene,program);
  obs_remove_main_render_callback(qaDraw,nullptr);
  obs_set_output_source(0,obs_scene_get_source(programScene));
  QWidget backdrop;backdrop.setWindowFlags(Qt::Tool|Qt::WindowStaysOnTopHint|Qt::WindowDoesNotAcceptFocus);backdrop.setStyleSheet("background:#123a2a;");backdrop.setGeometry(0,0,2000,1400);backdrop.show();dock.dialog_->hide();
  dock.settings_.setValue("panelMode",1);dock.metricsVisible_=true;format(dock,0);dock.settings_.setValue("showThumbnail",true);dock.settings_.setValue("showInCaptures",true);dock.settings_.setValue("panelWidth",400);dock.settings_.setValue("thumbnailWidth",320);dock.settings_.setValue("thumbnailPosition",1);dock.settings_.setValue("blurAmount",0);dock.settings_.setValue("customPosition",true);dock.settings_.setValue("positionX",100);dock.settings_.setValue("positionY",60);dock.setEditMode(false);dock.enableQuickRenderer(executable);wait(2500);
  checkState(dock.quick_->connected(),"bundled QML renderer authenticates over private local connection");checkState(!dock.badge_->isVisible(),"QML renderer replaces native overlay rather than duplicating it");
  if(!dock.quick_->diagnostic_.isEmpty())std::fprintf(stderr,"Renderer diagnostics: %s\n",dock.quick_->diagnostic_.constData());
  checkState(!dock.quick_->diagnostic_.contains("qrc:/quick/") && dock.quick_->process_.state()==QProcess::Running,"QML components load without runtime errors");
  const auto firstCards=dock.quick_->snapshot()["cards"].toArray();
  checkState(!firstCards.isEmpty(),"saved Readings mode is visible on renderer startup");
  for(const auto &card:firstCards)
   checkState(!card.toObject()["graphs"].toBool(),"saved Readings mode starts without graph plots");
  format(dock,1);dock.refreshPanel();wait(350);
  const QStringList metrics{"recording","storage","streaming","encoder","camera","network","cpu","memory","disk-time","bitrate","replay"};
  auto statsCard=[&](const char *id="stats"){
   for(const auto &entry:dock.quick_->snapshot()["cards"].toArray())
    if(entry.toObject()["id"]==id)return entry.toObject();
   return QJsonObject{};
  };
  auto checkReadings=[&](int count){
   int total=0;
   for(const auto *id:{"stats","performance"}){
    const auto card=statsCard(id);
    const auto rows=card["rows"].toArray();
    total+=rows.size();
    int previousBottom=0;
    for(const auto &row:rows){
     const auto name=row.toObject()["nameRect"].toObject();
     const int y=name["y"].toInt(),height=name["h"].toInt();
     checkState(y>=previousBottom && height>0 && y+height<=card["h"].toInt(),
                "quick readings have separate rows inside their card after metrics are restored");
     previousBottom=y+height;
    }
   }
   checkState(total==count,"quick session and performance cards contain each enabled metric");
  };
  checkReadings(LookoutDock::StatCount);
  auto reading=[&](const char *card,const char *id){
   for(const auto &row:statsCard(card)["rows"].toArray())
    if(row.toObject()["stat"]==id)return row.toObject()["value"].toString();
   return QString{};
  };
  checkState(reading("performance","cpu").endsWith('%') &&
             reading("performance","memory").endsWith(" MiB") &&
             reading("stats","disk-time")=="Idle",
             "Quick publishes the live OBS process metrics and the idle disk estimate");
  const auto savedFreeBytes=dock.freeBytes_;
  auto diskTime=[&]{
   dock.refreshPanel();
   return reading("stats","disk-time");
  };
  dock.recordingActive_=true;dock.freeBytes_=3600000000;
  checkState(diskTime()=="Calculating…","disk estimate waits for measured recording throughput");
  dock.recordingSpace_.update(8000000);
  checkState(diskTime().contains("1 h"),"disk estimate publishes remaining recording time");
  dock.recordingPaused_=true;
  checkState(diskTime()=="Paused","paused recordings show no stale countdown");
  dock.freeBytes_=0;
  checkState(diskTime()=="0 min","a full recording drive reports zero remaining time");
  dock.recordingActive_=dock.recordingPaused_=false;dock.freeBytes_=savedFreeBytes;
  dock.recordingSpace_.update(std::nullopt);dock.refreshPanel();
  for(const bool independent:{false,true}){
   dock.settings_.setValue("independentCards",independent);
   for(const auto &metric:metrics){
    dock.settings_.setValue(metric=="bitrate"?"showBitrate":"iconVisible/"+metric,false);
    dock.refreshPanel();wait(30);
   }
   checkState(statsCard().isEmpty() && statsCard("performance").isEmpty() && dock.quick_->snapshot()["hasThumbnail"].toBool(),
              "turning off all readings leaves the thumbnail by itself");
   for(int i=0;i<metrics.size();++i){
    dock.settings_.setValue(metrics[i]=="bitrate"?"showBitrate":"iconVisible/"+metrics[i],true);
    dock.refreshPanel();wait(30);
    checkReadings(qMin(i+1,int(LookoutDock::StatCount)));
   }
  }
  dock.settings_.setValue("independentCards",false);
  dock.refreshPanel();
  const QVariant scaleSetting=dock.settings_.value("panelScale",1);
  for(int preset:{0,1,2,3,4}){
   dock.settings_.setValue("panelScale",preset);
   int metricsWidth=0,thumbnailWidth=0;
   for(int placement:{0,1,2,3}){
    dock.settings_.setValue("thumbnailPosition",placement);
    dock.refreshPanel();
    const QRect stats(dock.stats_->mapTo(dock.badge_,QPoint()),dock.stats_->size());
    const QRect thumbnail(dock.previewCard_->mapTo(dock.badge_,QPoint()),dock.previewCard_->size());
    if(placement==0){metricsWidth=stats.width();thumbnailWidth=thumbnail.width();}
    checkState(stats.width()==metricsWidth && thumbnail.width()==thumbnailWidth && stats.width()==thumbnail.width(),
               "grouped thumbnail placement keeps the same width as stats on every side");
    checkState(!stats.intersects(thumbnail) && dock.badge_->rect().contains(thumbnail),
               "thumbnail and metrics are separate and inside the overlay");
    checkState(placement==0?thumbnail.bottom()<stats.top():placement==1?thumbnail.top()>stats.bottom():
               placement==2?thumbnail.right()<stats.left():thumbnail.left()>stats.right(),
               "all four requested thumbnail positions are respected");
   }
  }
  dock.settings_.setValue("panelScale",scaleSetting);dock.settings_.setValue("panelWidth",400);
  dock.settings_.setValue("thumbnailWidth",320);dock.settings_.setValue("thumbnailPosition",1);
  dock.refreshPanel();wait(350);
  const auto scene=dock.quick_->snapshot();checkState(scene["cards"].toArray().size()>=6 && scene["hasThumbnail"].toBool(),"QML receives stats, bitrate, replay, health charts and thumbnail");
  QList<QRect> publishedCards;
  for(const auto &entry:scene["cards"].toArray()){
   const auto card=entry.toObject();
   const QRect bounds(card["x"].toInt(),card["y"].toInt(),card["w"].toInt(),card["h"].toInt());
   for(const auto &earlier:publishedCards){
    if(earlier.intersects(bounds)){
     std::fprintf(stderr,"Restored card %s (%d,%d %dx%d) overlaps (%d,%d %dx%d)\n",
                  qPrintable(card["id"].toString()),bounds.x(),bounds.y(),bounds.width(),bounds.height(),
                  earlier.x(),earlier.y(),earlier.width(),earlier.height());
     const auto *layout=dock.information_->layout();
     for(int i=0;i<layout->count();++i){
      auto *widget=layout->itemAt(i)->widget();
      const auto g=widget->geometry();
      std::fprintf(stderr,"Item %d %s: %d,%d %dx%d hidden=%d\n",i,qPrintable(widget->objectName()),
                   g.x(),g.y(),g.width(),g.height(),widget->isHidden());
     }
    }
    checkState(!earlier.intersects(bounds),"regrouped cards do not overlap after restoring metrics");
   }
   publishedCards.append(bounds);
  }
#ifdef _WIN32
  struct Find {DWORD pid;HWND window=nullptr;};Find target{DWORD(dock.quick_->process_.processId())};auto find=[](HWND w,LPARAM data)->BOOL{auto *target=reinterpret_cast<Find*>(data);DWORD pid=0;GetWindowThreadProcessId(w,&pid);wchar_t title[128]{};GetWindowTextW(w,title,128);if(pid==target->pid && wcscmp(title,L"lookout panels")==0)target->window=w;return TRUE;};EnumWindows(find,reinterpret_cast<LPARAM>(&target));checkState(target.window && IsWindowVisible(target.window),"QML native panel is visible");DWORD affinity=99;checkState(GetWindowDisplayAffinity(target.window,&affinity) && affinity==WDA_NONE,"public QML panel is capturable");
  auto grab=[&](QString name){const QRect bounds=dock.badge_->geometry();auto pix=QGuiApplication::primaryScreen()->grabWindow(0,bounds.x(),bounds.y(),bounds.width(),bounds.height());checkState(pix.save(qEnvironmentVariable("LOOKOUT_GPU_CAPTURE")+name+".png"),"QML desktop evidence saved");return pix.toImage();};
  const auto publicImage=grab(".qml-public");const QPointF center=dock.preview_->mapTo(dock.badge_,dock.preview_->rect().center());const QColor pixel=publicImage.pixelColor(qRound(center.x()*publicImage.devicePixelRatio()),qRound(center.y()*publicImage.devicePixelRatio()));std::fprintf(stdout,"QML live thumbnail pixel: %d,%d,%d\n",pixel.red(),pixel.green(),pixel.blue());checkState(pixel.blue()>150 && pixel.blue()>pixel.red()*2,"real OBS GPU thumbnail reaches the QML texture across processes");
  qaVideoColor=1;wait(700);const auto nextFrame=grab(".qml-live-red");const QColor red=nextFrame.pixelColor(qRound(center.x()*nextFrame.devicePixelRatio()),qRound(center.y()*nextFrame.devicePixelRatio()));checkState(red.red()>180 && red.red()>red.blue()*2,"QML thumbnail keeps updating when OBS output changes");qaVideoColor=0;wait(250);
  // Sample what Qt Quick actually presents, not the OBS callback count.
  RECT overlay{};
  GetWindowRect(target.window,&overlay);
  const double displayScale=publicImage.devicePixelRatio();
  const int sampleX=overlay.left+qRound(center.x()*displayScale);
  const int sampleY=overlay.top+qRound(center.y()*displayScale);
  const HDC desktop=GetDC(nullptr);
  checkState(desktop!=nullptr,"acquire desktop pixel sampler");
  COLORREF previous=CLR_INVALID;
  int changes=0;
  QTimer sampling;
  sampling.setTimerType(Qt::PreciseTimer);
  QObject::connect(&sampling,&QTimer::timeout,[&]{
   const auto pixel=GetPixel(desktop,sampleX,sampleY);
   if(pixel==CLR_INVALID || GetBValue(pixel)<150 || pixel==previous)return;
   previous=pixel;
   ++changes;
  });
  qaVideoColor=2;
  wait(150);
  QElapsedTimer sampleTime;
  sampleTime.start();
  sampling.start(3);
  wait(1800);
  sampling.stop();
  const double delivered=changes*1000.0/sampleTime.elapsed();
  ReleaseDC(nullptr,desktop);
  const double expected=std::min<double>(60.0,QGuiApplication::primaryScreen()->refreshRate());
  std::fprintf(stdout,"QML thumbnail: %.1f displayed frame changes/s (60 fps OBS source)\n",delivered);
  checkState(delivered>=expected*.75,"thumbnail tracks OBS cadence without the old 15 fps cap");
  qaVideoColor=0;
  dock.settings_.setValue("showThumbnail",false);
  dock.refreshPanel();
  wait(250);
  checkState(!dock.quick_->thumbnail_,"hidden thumbnail pauses transfer");
  dock.settings_.setValue("showThumbnail",true);
  dock.refreshPanel();
  wait(600);
  const auto resumed=grab(".qml-resumed");
  checkState(resumed.pixelColor(qRound(center.x()*resumed.devicePixelRatio()),qRound(center.y()*resumed.devicePixelRatio())).blue()>150,
             "thumbnail resumes after toggling");
  obs_set_output_source(0,nullptr);
  obs_sceneitem_remove(programItem);
  obs_scene_release(programScene);
  obs_source_release(program);
  obs_wait_for_destroy_queue();
  obs_add_main_render_callback(qaDraw,nullptr);
  dock.previewAlert(5);wait(350);grab(".qml-alert");const double dpi=publicImage.devicePixelRatio();
  dock.settings_.setValue("showInCaptures",false);dock.refreshPanel();wait(500);checkState(IsWindowVisible(target.window) && GetWindowDisplayAffinity(target.window,&affinity) && affinity==WDA_EXCLUDEFROMCAPTURE,"private QML window remains visible on desktop but excluded from capture");const auto privateImage=grab(".qml-private");checkState(privateImage!=publicImage,"private screenshot excludes QML cards");
  const QPoint hiddenCenter=dock.preview_->mapTo(dock.badge_,dock.preview_->rect().center());const QColor hidden=privateImage.pixelColor(qRound(hiddenCenter.x()*dpi),qRound(hiddenCenter.y()*dpi));auto backdropPixel=[](const QColor &p){return std::abs(p.red()-18)<4 && std::abs(p.green()-58)<4 && std::abs(p.blue()-42)<4;};checkState(backdropPixel(hidden),"private capture reveals the known backdrop instead of the thumbnail");
  if(!qEnvironmentVariableIsEmpty("LOOKOUT_WGC_QA")){
   SetDllDirectoryW(reinterpret_cast<LPCWSTR>(obsTestPath("bin/64bit").utf16()));obs_module_t *module=nullptr;checkState(obs_open_module(&module,obsTestPath("core/win-capture/win-capture.dll").toUtf8().constData(),obsTestPath("core/win-capture/data").toUtf8().constData())==MODULE_SUCCESS && obs_init_module(module),"load actual OBS Windows capture module");auto *settings=obs_data_create();obs_data_set_int(settings,"method",2);auto *props=obs_get_source_properties("monitor_capture");checkState(props,"display capture properties");auto *monitors=obs_properties_get(props,"monitor_id");checkState(monitors && obs_property_list_item_count(monitors)>0,"enumerate real displays");obs_data_set_string(settings,"monitor_id",obs_property_list_item_string(monitors,0));obs_properties_destroy(props);obs_data_set_bool(settings,"capture_cursor",false);obs_data_set_bool(settings,"force_sdr",true);auto *capture=obs_source_create("monitor_capture","lookout isolated WGC QA",settings,nullptr);obs_data_release(settings);checkState(capture,"create actual OBS WGC display source");obs_source_inc_showing(capture);obs_source_inc_active(capture);wait(2500);const uint32_t w=obs_source_get_width(capture),h=obs_source_get_height(capture);checkState(w && h,"actual OBS WGC receives display frames");
   auto *scene=obs_scene_create("lookout isolated WGC scene");checkState(scene,"create isolated OBS compositor scene");auto *item=obs_scene_add(scene,capture);vec2 scale;vec2_set(&scale,1280.f/w,720.f/h);obs_sceneitem_set_scale(item,&scale);obs_remove_main_render_callback(qaDraw,nullptr);obs_set_output_source(0,obs_scene_get_source(scene));
   struct Pixel {std::atomic<int> x{0},y{0};std::atomic<uint32_t> rgb{0},frames{0};} pixel;
   auto read=[](void *p,video_data *frame){auto &v=*static_cast<Pixel*>(p);const auto *b=frame->data[0]+v.y.load()*frame->linesize[0]+v.x.load()*4;v.rgb=(uint32_t(b[2])<<16)|(uint32_t(b[1])<<8)|b[0];++v.frames;};obs_add_raw_video_callback(nullptr,read,&pixel);
   auto sample=[&]{RECT native{};GetWindowRect(target.window,&native);const auto p=dock.stats_->mapTo(dock.badge_,QPoint(dock.stats_->width()*2/3,8));pixel.x=std::clamp(qRound((native.left+p.x()*dpi)*1280/w),0,1279);pixel.y=std::clamp(qRound((native.top+p.y()*dpi)*720/h),0,719);const auto count=pixel.frames.load();wait(850);checkState(pixel.frames>count,"OBS delivered new compositor frames");return QColor::fromRgb(pixel.rgb.load());};
   const auto privatePixel=sample();dock.settings_.setValue("showInCaptures",true);dock.refreshPanel();wait(250);const auto publicPixel=sample();std::fprintf(stdout,"OBS WGC public/private pixel: %s / %s\n",qPrintable(publicPixel.name()),qPrintable(privatePixel.name()));checkState(privatePixel!=publicPixel,"actual OBS compositor sees public QML cards but excludes private cards");dock.settings_.setValue("showInCaptures",false);dock.refreshPanel();wait(250);const auto privateAgain=sample();checkState(std::abs(privateAgain.red()-privatePixel.red())<4 && std::abs(privateAgain.green()-privatePixel.green())<4 && std::abs(privateAgain.blue()-privatePixel.blue())<4,"actual OBS WGC exclusion restores consistently");
   auto setCaptureMethod=[&](int method){
    auto *config=obs_source_get_settings(capture);
    obs_data_set_int(config,"method",method);
    obs_source_update(capture,config);
    obs_data_release(config);
   };
   setCaptureMethod(0);
   wait(400);
   checkState(!IsWindowVisible(target.window) && !dock.quick_->thumbnail_,
              "Automatic Display Capture immediately pauses private panels and thumbnail transfer");
   auto *activeScene=obs_get_output_source(0);
   auto *captureConfig=obs_source_get_settings(capture);
   checkState(activeScene==obs_scene_get_source(scene) && obs_sceneitem_visible(item) &&
              obs_source_active(capture) && obs_data_get_int(captureConfig,"method")==0,
              "lookout does not modify the source, capture method or active scene");
   obs_data_release(captureConfig);
   obs_source_release(activeScene);
   setCaptureMethod(2);
   wait(500);
   checkState(IsWindowVisible(target.window) && dock.quick_->thumbnail_,
              "private panels and thumbnail resume with explicitly compatible Display Capture");
   obs_set_output_source(0,nullptr);obs_remove_raw_video_callback(read,&pixel);obs_sceneitem_remove(item);obs_scene_release(scene);obs_wait_for_destroy_queue();obs_add_main_render_callback(qaDraw,nullptr);obs_source_dec_active(capture);obs_source_dec_showing(capture);obs_source_release(capture);obs_wait_for_destroy_queue();std::puts("PASS: actual OBS capture isolation and public/private compositor verification");
  }
  dock.settings_.setValue("showInCaptures",true);dock.settings_.setValue("backgroundOpacity",0);
  dock.alertPreviewUntil_=0;dock.dismissAlert();dock.refreshPanel();wait(300);
  backdrop.setCursor(Qt::BlankCursor);
  RECT panelRect{};GetWindowRect(target.window,&panelRect);
  const QPoint local=dock.stats_->mapTo(dock.badge_,dock.stats_->rect().center());
  const POINT overStats{panelRect.left+qRound(local.x()*dpi),panelRect.top+qRound(local.y()*dpi)};
  const POINT outsidePanel{panelRect.left-24,overStats.y};
  POINT savedPointer{};GetCursorPos(&savedPointer);
  auto cursorAt=[&](POINT point){
   SetCursorPos(point.x,point.y);wait(100);
   CURSORINFO cursor{sizeof(cursor)};
   checkState(GetCursorInfo(&cursor),"read the underlying window's cursor");
   return cursor.hCursor;
  };
  const auto blank=cursorAt(outsidePanel);
  {
   dock.refreshPanel();wait(250);
   const auto hit=WindowFromPoint(overStats);
   const auto cursor=cursorAt(overStats);
   wchar_t hitClass[128]{};
   GetClassNameW(hit,hitClass,128);
   std::fprintf(stdout,"Passive overlay: hit=%ls, enabled=%d, styles=%lx, underlying hit=%d, cursor preserved=%d\n",
                hitClass,IsWindowEnabled(hit),static_cast<unsigned long>(GetWindowLongPtrW(hit,GWL_EXSTYLE)),
                GetAncestor(hit,GA_ROOT)==reinterpret_cast<HWND>(backdrop.winId()),cursor==blank);
   SetCursorPos(savedPointer.x,savedPointer.y);
   checkState(GetAncestor(hit,GA_ROOT)==reinterpret_cast<HWND>(backdrop.winId()) && cursor==blank,
              "passive panels pass pointer input through and preserve the hidden cursor");
   cursorAt(outsidePanel);
  }
  SetCursorPos(savedPointer.x,savedPointer.y);
  backdrop.unsetCursor();
  const HWND previousForeground=GetForegroundWindow();
  QWidget hoverApp;
  hoverApp.setWindowFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint);
  const QRect display=QGuiApplication::primaryScreen()->geometry();
  const QRect desktopWindow=display.adjusted(0,0,-display.width()/4,-display.height()/4);
  hoverApp.setGeometry(desktopWindow);hoverApp.show();hoverApp.raise();hoverApp.activateWindow();
  const HWND hoverWindow=reinterpret_cast<HWND>(hoverApp.winId());
  SetForegroundWindow(hoverWindow);
  if(GetForegroundWindow()!=hoverWindow){
   const DWORD foregroundThread=GetWindowThreadProcessId(GetForegroundWindow(),nullptr);
   const DWORD testThread=GetCurrentThreadId();
   const bool attached=foregroundThread!=testThread && AttachThreadInput(testThread,foregroundThread,TRUE);
   SetForegroundWindow(hoverWindow);
   if(attached)AttachThreadInput(testThread,foregroundThread,FALSE);
  }
  wait(100);
  checkState(GetForegroundWindow()==hoverWindow,"activate a normal desktop window for hover QA");
  SetCursorPos(outsidePanel.x,outsidePanel.y);
  dock.settings_.setValue("hideOnHover",true);dock.settings_.setValue("blurAmount",50);
  // The live sampler clears real encoder alerts when no encoder is overloaded.
  // Use a synthetic alert so the hover test can isolate visibility.
  dock.notify("Hover QA alert","Hover test",true,true);
  dock.refreshPanel();wait(250);
  GetWindowRect(target.window,&panelRect);
  const auto hoverLocal=dock.stats_->mapTo(dock.badge_,dock.stats_->rect().center());
  const POINT hoverPoint{panelRect.left+qRound(hoverLocal.x()*dpi),panelRect.top+qRound(hoverLocal.y()*dpi)};
  SetCursorPos(hoverPoint.x,hoverPoint.y);wait(400);
  checkState(dock.quick_->hoveredCard_=="stats:stats" && IsWindowVisible(target.window) && dock.quick_->thumbnail_ && dock.alertActive_,"hover targets one card");
  const auto hoverScene=QJsonDocument::fromJson(dock.quick_->lastScene_).object();int hiddenCards=0;
  for(const auto &entry:hoverScene["cards"].toArray())hiddenCards+=entry.toObject()["hoverHidden"].toBool();
  checkState(hiddenCards==1,"the renderer receives exactly one faded card");
  wait(300);checkState(dock.quick_->hoveredCard_=="stats:stats","hidden card bounds prevent flickering while the pointer stays still");
  const auto thumbnailLocal=dock.previewCard_->mapTo(dock.badge_,dock.previewCard_->rect().center());
  SetCursorPos(panelRect.left+qRound(thumbnailLocal.x()*dpi),panelRect.top+qRound(thumbnailLocal.y()*dpi));wait(300);
  checkState(dock.quick_->hoveredCard_=="thumbnail:thumbnail" && !dock.quick_->thumbnail_,
             "moving onto the thumbnail restores stats and pauses only the hidden thumbnail");
  SetCursorPos(hoverPoint.x,hoverPoint.y);wait(300);
  dock.setEditMode(true);wait(250);
  checkState(dock.quick_->hoveredCard_.isEmpty(),"placement editing overrides hover hiding");
  dock.setEditMode(false);wait(350);
  checkState(dock.quick_->hoveredCard_=="stats:stats","hover hiding resumes when placement editing ends");
  int cursorHides=0;do{++cursorHides;}while(ShowCursor(FALSE)>=0);
  wait(350);
  const bool visibleWithHiddenCursor=dock.quick_->hoveredCard_.isEmpty();
  while(cursorHides-->0)ShowCursor(TRUE);
  checkState(visibleWithHiddenCursor,"a hidden game cursor leaves monitoring panels visible");
  hoverApp.setGeometry(QGuiApplication::primaryScreen()->geometry());wait(350);
  checkState(dock.quick_->hoveredCard_=="stats:stats","a visible game cursor hides the hovered card in borderless fullscreen");
  hoverApp.setGeometry(desktopWindow);wait(350);
  checkState(dock.quick_->hoveredCard_=="stats:stats","returning to a desktop window restores hover hiding");
  SetCursorPos(panelRect.left-24,hoverPoint.y);wait(350);
  checkState(dock.quick_->hoveredCard_.isEmpty() && dock.quick_->thumbnail_,"leaving the panel restores the card and live thumbnail");
  SetCursorPos(hoverPoint.x,hoverPoint.y);wait(250);
  dock.settings_.setValue("hideOnHover",false);dock.quick_->publish();wait(300);
  checkState(dock.quick_->hoveredCard_.isEmpty(),"disabling hover hiding restores the card under the pointer");
  dock.dismissAlert();hoverApp.hide();SetForegroundWindow(previousForeground);SetCursorPos(savedPointer.x,savedPointer.y);
  std::puts("PASS: individual card hover fading, visible and hidden game cursors, placement editing and surface restoration");
  dock.settings_.setValue("backgroundOpacity",100);
  dock.activateAction(1);dock.dismissAlert();wait(350);checkState(!IsWindowVisible(target.window),"Hide removes QML cards");dock.activateAction(0);wait(350);checkState(IsWindowVisible(target.window),"Show restores QML panels immediately");
  dock.alertPreviewUntil_=0;dock.settings_.setValue("showInCaptures",true);dock.settings_.setValue("blurAmount",50);dock.settings_.setValue("showThumbnail",false);dock.settings_.setValue("panelWidth",320);dock.setEditMode(true);dock.refreshPanel();wait(250);const QPoint old=dock.badge_->pos(),start=dock.stats_->mapToGlobal(dock.stats_->rect().center());auto drag=[&](QString phase){dock.quick_->command({{"type","transform"},{"phase",phase},{"card","stats"},{"sx",start.x()},{"sy",start.y()},{"ex",start.x()+30},{"ey",start.y()+20}});};drag("begin");drag("move");checkState(dock.dragging_ && dock.badge_->pos()==old+QPoint(30,20),"QML window follows the pointer before release");drag("end");checkState(!dock.dragging_ && dock.badge_->pos()==old+QPoint(30,20),"QML drag commits with existing persistent placement controls");
  wait(180);
  target.window=nullptr;
  EnumWindows(find,reinterpret_cast<LPARAM>(&target));
  checkState(target.window && IsWindowVisible(target.window),"editable QML window is visible");
  const QPoint previousPointer=QCursor::pos();
  const QPoint grip=dock.badge_->pos()+dock.stats_->mapTo(dock.badge_,dock.stats_->rect().bottomRight()-QPoint(6,6));
  QCursor::setPos(grip);
  POINT pointer{};GetCursorPos(&pointer);
  const auto hit=WindowFromPoint(pointer);
  checkState(hit==target.window,"the native resize grip is hit-testable");
  auto button=[](DWORD action){INPUT input{};input.type=INPUT_MOUSE;input.mi.dwFlags=action;return SendInput(1,&input,sizeof(input))==1;};
  const int originalWidth=dock.badge_->width();
  RECT nativeBefore{};GetWindowRect(target.window,&nativeBefore);
  checkState(button(MOUSEEVENTF_LEFTDOWN),"send test mouse press");wait(160);
  const bool grabbed=dock.dragging_ && dock.resizing_;
  QCursor::setPos(grip+QPoint(35,8));wait(160);
  const bool resized=dock.badge_->width()>originalWidth;
  RECT nativeAfter{};GetWindowRect(target.window,&nativeAfter);
  button(MOUSEEVENTF_LEFTUP);wait(120);
  QCursor::setPos(previousPointer);
  if(!dock.quick_->diagnostic_.isEmpty())std::fprintf(stderr,"Renderer while testing backdrop and input: %s\n",dock.quick_->diagnostic_.constData());
  checkState(grabbed,"native QML resize grip reaches the placement backend");
  checkState(resized,"QML resize grip changes size before release");
  checkState(nativeAfter.right-nativeAfter.left>nativeBefore.right-nativeBefore.left,
             "the rendered native overlay follows the resize during the gesture");
  checkState(!dock.dragging_ && dock.settings_.value("panelScale").toInt()==4,"QML resize commits the custom size");
  dock.settings_.setValue("independentCards",true);dock.refreshPanel();const QPoint cardStart=dock.stats_->mapToGlobal(dock.stats_->rect().center());dock.quick_->command({{"type","transform"},{"card","stats"},{"sx",cardStart.x()},{"sy",cardStart.y()},{"ex",cardStart.x()+50},{"ey",cardStart.y()+40}});checkState(dock.settings_.value("cardPositions").toMap().contains("stats"),"QML individual-card drag preserves existing preset keys and snapping");dock.settings_.setValue("independentCards",false);dock.setEditMode(false);
  dock.openSettings();
  wait(650);
  Find settingsWindow{target.pid};
  EnumWindows([](HWND window,LPARAM data)->BOOL{
   auto *found=reinterpret_cast<Find*>(data);
   DWORD pid=0; GetWindowThreadProcessId(window,&pid);
   if(pid==found->pid && GetPropW(window,L"LookoutSettings"))found->window=window;
   return TRUE;
  },reinterpret_cast<LPARAM>(&settingsWindow));
  checkState(settingsWindow.window && IsWindowVisible(settingsWindow.window),"dock opens the QML settings window");
  const auto savedAlertIcon=dock.settings_.value("showAlertIcon");
  dock.settings_.setValue("showAlertIcon",false);
  dock.settings_.setValue("showInCaptures",false);
  dock.settings_.setValue("panelMode",0);
  dock.dismissAlert();
  const QJsonObject thumbnailPreview{{"action","previewThumbnailAlert"}};
  dock.quick_->settingsCommand(thumbnailPreview);
  wait(1400);
  const auto sample=dock.quick_->snapshot();
  QJsonObject thumbnailCard;
  for(const auto &entry:sample["cards"].toArray())
   if(entry.toObject()["id"]=="thumbnail")thumbnailCard=entry.toObject();
  checkState(sample["visible"].toBool() && !sample["public"].toBool() &&
             thumbnailCard["alertIcon"].toBool() && thumbnailCard["alertRole"]=="storage",
             "thumbnail preview shows a sample alert icon in the private overlay");
  checkState(!dock.thumbnailEnabled() && !dock.settings_.value("showAlertIcon").toBool() &&
             !dock.alertActive_ && dock.alertPreviewUntil_==0,
             "thumbnail preview leaves saved preferences and real alerts alone");
  dock.quick_->settingsCommand(thumbnailPreview);
  checkState(!dock.thumbnailAlertPreview_.isActive() && !dock.quick_->snapshot()["visible"].toBool(),
             "stopping thumbnail preview restores alert-only visibility");
  dock.thumbnailAlertPreview_.setInterval(50);
  dock.quick_->settingsCommand(thumbnailPreview);
  wait(150);
  checkState(!dock.thumbnailAlertPreview_.isActive() && !dock.quick_->snapshot()["visible"].toBool(),
             "thumbnail preview expires automatically");
  dock.thumbnailAlertPreview_.setInterval(10000);
  if(savedAlertIcon.isValid())dock.settings_.setValue("showAlertIcon",savedAlertIcon);
  else dock.settings_.remove("showAlertIcon");
  const auto savedTransition=dock.settings_.value("panelTransition");
  dock.settings_.setValue("panelTransition","fade");
  const QJsonObject transitionPreview{{"action","previewTransition"}};
  dock.quick_->settingsCommand(transitionPreview);
  wait(550);
  checkState(IsWindowVisible(target.window) && GetWindowDisplayAffinity(target.window,&affinity) &&
             affinity==WDA_EXCLUDEFROMCAPTURE,
             "transition preview reveals private panels even in alert-only mode");
  wait(1150);
  checkState(!IsWindowVisible(target.window),"transition preview plays the hide animation");
  wait(900);
  checkState(!dock.quick_->transitionPreviewActive() && !IsWindowVisible(target.window) && dock.panelMode()==0,
             "transition preview restores the original visibility and leaves preferences alone");
  if(savedTransition.isValid())dock.settings_.setValue("panelTransition",savedTransition);
  else dock.settings_.remove("panelTransition");
  dock.settings_.setValue("showInCaptures",true);
  dock.settings_.setValue("panelMode",1);
  dock.refreshPanel();
  dock.quick_->settingsCommand({{"action","dockButton"},{"key","toggleThumbnail"},{"value","add"}});
  checkState(dock.dockOrder_.last()=="toggleThumbnail","Dock settings adds the chosen action");
  dock.quick_->settingsCommand({{"action","dockButton"},{"key","toggleThumbnail"},{"value",0}});
  checkState(dock.dockOrder_.first()=="toggleThumbnail","Dock settings moves the dragged action to its drop index");
  dock.quick_->settingsCommand({{"action","dockButton"},{"value","reset"}});
  checkState(dock.dockOrder_==dock.defaultDockOrder(),"Dock settings restores the default actions");
  dock.quick_->settingsCommand({{"action","dockLabels"},{"value",true}});
  checkState(dock.dockShowsLabels() && !dock.dockButtons_["showPanels"]->text().isEmpty(),"Dock settings enables native labels");
  dock.quick_->settingsCommand({{"action","dockLabels"},{"value",false}});
  wchar_t settingsTitle[128]{};
  GetWindowTextW(settingsWindow.window,settingsTitle,128);
  checkState(QString::fromWCharArray(settingsTitle).trimmed().isEmpty(),"settings caption contains no visible text");
  const auto captionIcon=reinterpret_cast<HICON>(SendMessageW(settingsWindow.window,WM_GETICON,ICON_SMALL,0));
  ICONINFO iconInfo{};
  checkState(captionIcon && GetIconInfo(captionIcon,&iconInfo),"settings overrides the default caption icon");
  std::array<BYTE,64> iconMask{};
  const bool transparent=!iconInfo.hbmColor && GetBitmapBits(iconInfo.hbmMask,DWORD(iconMask.size()),iconMask.data())==LONG(iconMask.size()) &&
   std::count(iconMask.begin(),iconMask.end(),BYTE(0xff))==32 &&
   std::count(iconMask.begin(),iconMask.end(),BYTE(0))==32;
  DeleteObject(iconInfo.hbmMask);
  if(iconInfo.hbmColor)DeleteObject(iconInfo.hbmColor);
  checkState(transparent,"native settings caption has no visible icon");
  const auto windowIcon=[&]{
   const auto icon=reinterpret_cast<HICON>(SendMessageW(settingsWindow.window,WM_GETICON,ICON_BIG,0));
   return icon?QImage::fromHICON(icon):QImage{};
  };
  checkState(!windowIcon().isNull(),"settings supplies a large Windows icon");
  HICON executableIcon=nullptr;
  checkState(ExtractIconExW(reinterpret_cast<LPCWSTR>(executable.utf16()),0,&executableIcon,nullptr,1)==1 &&
             executableIcon && !QImage::fromHICON(executableIcon).isNull(),
             "renderer executable supplies an icon for the Windows shell fallback");
  DestroyIcon(executableIcon);
  dock.quick_->settingsCommand({{"action","set"},{"key","chartLines"},{"value","area"}});
  dock.quick_->settingsCommand({{"action","set"},{"key","chartDetail"},{"value",1}});
  for(const auto &style:LookoutVisuals::themeIds()){
   dock.quick_->settingsCommand({{"action","set"},{"key","panelDesign"},{"value",style}});
   const auto colors=dock.quick_->snapshot();
   checkState(colors["design"]==style && colors["chartLines"]=="area" && colors["chartDetail"]==1,
              "palette changes preserve the line design and detail");
   if(style!="obs"){
    for(int theme:{1,2}){
     dock.quick_->settingsCommand({{"action","set"},{"key","logoTheme"},{"value",theme}});
     const auto palette=dock.quick_->panelPalette();
     const bool light=theme==1;
     const int surface=palette.color(QPalette::Window).lightness();
     const int text=palette.color(QPalette::WindowText).lightness();
     checkState(light?surface>190 && text<100:surface<100 && text>190,
                "each lookout palette has distinct light and dark card colors");
    }
   }
   wait(140);
  }
  auto set=[&](const QString &key,const QJsonValue &value){
   dock.quick_->settingsCommand({{"action","set"},{"key",key},{"value",value}});
  };
  set("panelDesign","celadon");
  set("logoTheme",2);
  wait(180);
  const auto darkIcon=windowIcon();
  const auto darkPalette=dock.quick_->panelPalette();
  set("backgroundOpacity",25);
  set("blurAmount",50);
  const auto effects=dock.quick_->snapshot();
  checkState(dock.quick_->panelPalette()==darkPalette && effects["logoDark"].toBool() &&
             effects["opacity"].toDouble()==.25 && !effects.contains("blurAmount"),
             "opacity and blur updates preserve the dark palette and logo");
  auto surfacePixel=[&](const QString &name){
   wait(280);
   const auto image=grab(name);
   const auto point=dock.stats_->mapTo(dock.badge_,QPoint(dock.stats_->width()/2,dock.stats_->height()-5));
   return image.pixelColor(qRound(point.x()*image.devicePixelRatio()),qRound(point.y()*image.devicePixelRatio()));
  };
  const auto darkSurface=surfacePixel(".qml-dark-effects");
  set("logoTheme",1);
  const auto lightSurface=surfacePixel(".qml-light-effects");
  const auto lightIcon=windowIcon();
  checkState(!darkIcon.isNull() && !lightIcon.isNull() && darkIcon!=lightIcon &&
             reinterpret_cast<HICON>(SendMessageW(settingsWindow.window,WM_GETICON,ICON_SMALL,0))==captionIcon,
             "Windows icon follows Light and Dark while the settings caption stays blank");
  checkState(!dock.quick_->snapshot()["logoDark"].toBool() &&
             lightSurface.lightness()>darkSurface.lightness()+10,
             "light and dark palettes render visibly different cards at 25% opacity and 50% blur");
  backdrop.hide();
  set("backgroundOpacity",100);
  set("blurAmount",0);
  set("panelDesign","saffron");
  set("logoTheme",2);
  dock.activateAction(4);
  checkState(!dock.metricsVisible_,"the stats shortcut hides the stats card");
  set("iconVisible/recording",true);
  checkState(dock.metricsVisible_ && !dock.stats_->isHidden(),
             "enabling a stat in Panels restores the stats card after the shortcut hides it");
  dock.quick_->settingsCommand({{"action","set"},{"key","graph/cpu"},{"value",1}});
  dock.quick_->settingsCommand({{"action","set"},{"key","graph/memory"},{"value",2}});
  dock.quick_->settingsCommand({{"action","set"},{"key","graph/disk-time"},{"value",1}});
  for(int mode:{5,4,0}){
   dock.setDisplayMode(mode);
   checkState(dock.displayMode()==mode,"dock display presets are available with the QML renderer");
   if(mode==0){
    const auto snapshot=dock.quick_->snapshot();
    QMap<QString,bool> styles;
    for(const auto &entry:snapshot["cards"].toArray()){
     const auto card=entry.toObject();
     if(card["type"]=="chart")styles.insert(card["icon"].toString(),card["compact"].toBool());
    }
    checkState(styles.contains("cpu") && styles["cpu"] && styles.contains("memory") && !styles["memory"] &&
               styles.contains("disk-time") && styles["disk-time"],"QML publishes mixed full and mini graphs");
   }else checkState(dock.stats_->isHidden() && dock.graphs_->isHidden(),"icon modes suspend readings and charts");
   wait(150);
  }
  format(dock,0);
  dock.refreshPanel();
  wait(200);
  for(const QString style:{"fade","flash","slide","blur","fall"}){
   dock.quick_->settingsCommand({{"action","set"},{"key","panelTransition"},{"value",style}});
   checkState(dock.quick_->snapshot()["transition"].toString()==style,"transition choice is saved and sent to the renderer");
   dock.activateAction(1);
   wait(80);
   checkState(IsWindowVisible(target.window),"animated hide keeps the card surface alive");
   if(style=="fall"){
    dock.activateAction(0);wait(1050);
    checkState(IsWindowVisible(target.window),"reversing a fall returns to the visible layout");
    dock.activateAction(1);
   }
   wait(1100);
   checkState(!IsWindowVisible(target.window),"animated hide finishes with the native window hidden");
   dock.activateAction(0);wait(850);
   checkState(IsWindowVisible(target.window),"animated show finishes with the window visible");
   RECT placed{};GetWindowRect(target.window,&placed);
   const qreal dpi=dock.badge_->devicePixelRatioF();
   checkState(std::abs(placed.right-placed.left-qRound(dock.badge_->width()*dpi))<=2 &&
              std::abs(placed.bottom-placed.top-qRound(dock.badge_->height()*dpi))<=2,
              "the animation canvas returns to the normal panel geometry");
  }
  dock.settings_.setValue("showInCaptures",false);dock.refreshPanel();wait(300);
  dock.activateAction(1);wait(90);
  checkState(IsWindowVisible(target.window) && GetWindowDisplayAffinity(target.window,&affinity) &&
             affinity==WDA_EXCLUDEFROMCAPTURE,"the falling exit stays capture-excluded");
  dock.settings_.setValue("showInCaptures",true);dock.refreshPanel();wait(100);
  checkState(!IsWindowVisible(target.window),"a privacy change immediately clears any outgoing frame");
  dock.quick_->settingsCommand({{"action","set"},{"key","panelTransition"},{"value","instant"}});
  dock.activateAction(0);wait(250);
  dock.settings_.setValue("statsDisplay",0);dock.settings_.setValue("textStats",true);
  dock.settings_.setValue("iconVisibility",2);dock.settings_.setValue("graphVisibility",0);
  dock.settings_.setValue("showThumbnail",true);
  dock.settings_.setValue("graph/encoder",2);dock.settings_.setValue("graph/memory",1);
  dock.quick_->settingsCommand({{"action","panelOrder"},{"key","stats"},{"value",0}});
  dock.quick_->settingsCommand({{"action","panelOrder"},{"key","alert"},{"value",1}});
  dock.notify("Encoder overload","Sorting preview",true,true);wait(300);
  const auto sortedScene=dock.quick_->snapshot();QMap<QString,QJsonObject> sortedCards;
  for(const auto &entry:sortedScene["cards"].toArray()){
   const auto card=entry.toObject();const auto id=card["id"].toString();
   checkState(!sortedCards.contains(id),"sorted QML cards have independent transform identities");sortedCards[id]=card;
  }
  checkState(sortedCards.contains("stats") && sortedCards.contains("alert") && sortedCards.contains("encoder"),
             "the QML renderer receives sorted stats, alerts and graph cards");
  double previousBottom=-INFINITY;
  for(const auto &id:dock.panelOrder())if(sortedCards.contains(id) && id!="thumbnail"){
   const auto card=sortedCards[id];checkState(card["y"].toDouble()>=previousBottom,"QML card positions follow the saved order");
   previousBottom=card["y"].toDouble()+card["h"].toDouble();
  }
  grab(".qml-sorted-panels");
  dock.quick_->settingsCommand({{"action","panelOrder"},{"value","reset"}});
  dock.dismissAlert();wait(150);
  const auto oldPid=dock.quick_->process_.processId();dock.quick_->process_.kill();dock.quick_->process_.waitForFinished(1000);wait(2000);checkState(dock.quick_->connected() && dock.quick_->process_.processId()!=oldPid,"renderer restarts after an isolated failure without restarting OBS");if(!dock.quick_->diagnostic_.isEmpty())std::fprintf(stderr,"Renderer diagnostics: %s\n",dock.quick_->diagnostic_.constData());checkState(dock.quick_->diagnostic_.isEmpty(),"QML settings, designs and presentation switches produce no runtime warnings");std::puts("PASS: QML settings, scene thumbnail, capture privacy, blur, transforms, five designs, formats and renderer recovery");
#endif
  delete dock.quick_;dock.quick_=nullptr;dock.quickVisible_=false;dock.badge_->setProperty("quickModel",false);dock.alertPreviewUntil_=0;dock.dismissAlert();dock.settings_.clear();for(auto it=saved.cbegin();it!=saved.cend();++it)dock.settings_.setValue(it.key(),it.value());dock.refreshPanel();
 }
 static void realReplay(LookoutDock &dock){
#ifdef _WIN32
  SetDllDirectoryW(reinterpret_cast<LPCWSTR>(obsTestPath("bin/64bit").utf16()));
#endif
  auto wait=[](int ms){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();};
  for(const char *name:{"obs-x264","obs-ffmpeg"}){obs_module_t *module=nullptr;const QByteArray root=obsTestPath(QString("core/")+name).toUtf8();checkState(obs_open_module(&module,(root+"/"+name+".dll").constData(),(root+"/data").constData())==MODULE_SUCCESS && obs_init_module(module),"load official OBS encoders for isolated replay QA");}
  obs_audio_info audioInfo{};audioInfo.samples_per_sec=48000;audioInfo.speakers=SPEAKERS_STEREO;checkState(obs_reset_audio(&audioInfo),"initialize isolated silent audio");
  obs_source_info silenceInfo{};silenceInfo.id="lookout_qa_silence";silenceInfo.type=OBS_SOURCE_TYPE_INPUT;silenceInfo.output_flags=OBS_SOURCE_AUDIO;silenceInfo.get_name=[](void*){return "lookout QA silence";};silenceInfo.create=[](obs_data_t*,obs_source_t *source)->void*{return source;};silenceInfo.destroy=[](void*){};obs_register_source(&silenceInfo);
  auto *silence=obs_source_create("lookout_qa_silence","lookout QA silence",nullptr,nullptr);checkState(silence,"silent test source");obs_set_output_source(0,silence);
  float zeros[480]{};QTimer audioTimer;audioTimer.setInterval(10);QObject::connect(&audioTimer,&QTimer::timeout,[&]{obs_source_audio audio{};audio.data[0]=audio.data[1]=reinterpret_cast<uint8_t*>(zeros);audio.frames=480;audio.speakers=SPEAKERS_STEREO;audio.format=AUDIO_FORMAT_FLOAT_PLANAR;audio.samples_per_sec=48000;audio.timestamp=os_gettime_ns();obs_source_output_audio(silence,&audio);});audioTimer.start();
  auto *settings=obs_data_create();obs_data_set_string(settings,"preset","ultrafast");obs_data_set_string(settings,"rate_control","CBR");obs_data_set_int(settings,"bitrate",1000);obs_data_set_int(settings,"keyint_sec",1);auto *video=obs_video_encoder_create("obs_x264","lookout QA video",settings,nullptr);obs_data_release(settings);checkState(video,"real software video encoder");obs_encoder_set_preferred_video_format(video,VIDEO_FORMAT_I420);obs_encoder_set_video(video,obs_get_video());
  settings=obs_data_create();obs_data_set_int(settings,"bitrate",128);auto *audio=obs_audio_encoder_create("ffmpeg_aac","lookout QA audio",settings,0,nullptr);obs_data_release(settings);checkState(audio,"real software audio encoder");obs_encoder_set_audio(audio,obs_get_audio());
  settings=obs_data_create();obs_data_set_int(settings,"max_time_sec",3);obs_data_set_int(settings,"max_size_mb",8);replayTestOutput=obs_output_create("replay_buffer","lookout QA replay",settings,nullptr);obs_data_release(settings);checkState(replayTestOutput,"real replay buffer output");obs_output_set_video_encoder(replayTestOutput,video);obs_output_set_audio_encoder(replayTestOutput,audio,0);
  replayTesting=true;dock.updateReplay();checkState(obs_output_start(replayTestOutput),"start isolated replay buffer without saving a clip");wait(6200);dock.tick();const auto fill=dock.replayTracker_.sample();checkState(fill.known && fill.bytes>0 && fill.seconds>0 && fill.percent>0,"live replay callback tracks actual encoded packets");checkState(dock.lastOutput_==replayTestOutput && dock.encoderSampleValid_,"replay-only session participates in encoder health sampling");std::fprintf(stdout,"Replay integration: %.2fs, %llu bytes, %.0f%% fill\n",fill.seconds,static_cast<unsigned long long>(fill.bytes),fill.percent);
  obs_output_stop(replayTestOutput);wait(1000);checkState(!obs_output_active(replayTestOutput),"isolated replay buffer stops cleanly");replayTesting=false;dock.tick();checkState(!dock.replayOutput_ && !dock.replayTracker_.sample().known,"replay callback and tracked state detach after stop");obs_output_release(replayTestOutput);replayTestOutput=nullptr;obs_encoder_release(video);obs_encoder_release(audio);audioTimer.stop();obs_set_output_source(0,nullptr);obs_source_release(silence);
 }
 static void universalMetrics(LookoutDock &dock){
  QVariantMap saved;
  for(const auto &key:dock.settings_.allKeys())saved[key]=dock.settings_.value(key);
  dock.timer_.stop();dock.dismissAlert();dock.settings_.setValue("panelMode",1);
  dock.settings_.setValue("showThumbnail",false);format(dock,0);
  auto *diskGraph=dock.dialog_->findChild<QComboBox*>("graph_storage");
  auto *cpuGraph=dock.dialog_->findChild<QComboBox*>("graph_cpu");
  auto *bitrateGraph=dock.dialog_->findChild<QComboBox*>("graph_bitrate");
  auto *replayGraph=dock.dialog_->findChild<QComboBox*>("graph_replay");
  checkState(diskGraph && cpuGraph && bitrateGraph && replayGraph,"each numeric metric has a graph control");
  checkState(!dock.statNames_[LookoutDock::BitrateStat]->isHidden() && !dock.statNames_[LookoutDock::ReplayStat]->isHidden() &&
             dock.bitrates_->isHidden() && dock.replay_->isHidden(),"bitrate and replay readings share the stats card");
  diskGraph->setCurrentIndex(LookoutDock::GraphFull);
  cpuGraph->setCurrentIndex(LookoutDock::GraphMini);
  bitrateGraph->setCurrentIndex(LookoutDock::GraphMini);
  replayGraph->setCurrentIndex(LookoutDock::GraphFull);
  checkState(!dock.graphs_->isHidden() && dock.graphs_->metricRect(0).height()>dock.graphs_->metricRect(3).height() &&
             !dock.bitrates_->isHidden() && !dock.replay_->isHidden(),"mini and full graphs have independent card sizes");
  dock.dialog_->findChild<QCheckBox*>("metric_storage")->setChecked(false);
  checkState(dock.statNames_[LookoutDock::StorageStat]->isHidden() && !dock.graphs_->metricRect(0).isEmpty(),
             "turning off a reading preserves its graph");
  dock.setDisplayMode(5);
  checkState(dock.stats_->isHidden() && dock.graphs_->isHidden() && !dock.activeIcons_->isHidden(),"Icons uses selected metric glyphs");
  dock.setDisplayMode(0);
  checkState(!dock.graphs_->isHidden() && dock.graphs_->compact(3) && dock.statNames_[LookoutDock::StorageStat]->isHidden(),
             "returning to Custom restores the individual choices");
  auto *graphs=dock.dialog_->findChild<QComboBox*>("graphVisibility");
  auto *icons=dock.dialog_->findChild<QComboBox*>("iconVisibility");
  checkState(graphs && icons,"graphs and icons have independent global controls");
  dock.recordingActive_=dock.streamingActive_=dock.replayActive_=dock.cameraActive_=false;
  graphs->setCurrentIndex(LookoutDock::VisibilityOff);
  icons->setCurrentIndex(LookoutDock::VisibilityOn);
  checkState(dock.graphs_->isHidden() && dock.bitrates_->isHidden() && dock.replay_->isHidden() &&
             !dock.stats_->isHidden() && !dock.activeIcons_->roles().contains("storage"),
             "global modes do not affect text stats or override per-metric selections");
  graphs->setCurrentIndex(LookoutDock::VisibilityActive);
  icons->setCurrentIndex(LookoutDock::VisibilityActive);
  checkState(dock.graphs_->isHidden() && dock.activeIcons_->isHidden(),"Active graphs and icons are hidden while idle");
  dock.streamingActive_=true;dock.refreshPanel();
  checkState(!dock.bitrates_->isHidden() && dock.replay_->isHidden() && dock.graphs_->metricRect(0).isEmpty() &&
             !dock.graphs_->metricRect(3).isEmpty() && dock.activeIcons_->roles().contains("streaming") &&
             !dock.activeIcons_->roles().contains("recording"),"streaming shows bitrate and process metrics but no recording or replay panels");
  dock.recordingActive_=dock.replayActive_=true;dock.refreshPanel();
  checkState(!dock.replay_->isHidden() && !dock.graphs_->metricRect(0).isEmpty() &&
             !dock.activeIcons_->roles().contains("storage"),"starting outputs restores their graphs without enabling unselected icons");
  dock.recordingActive_=dock.streamingActive_=dock.replayActive_=false;
  graphs->setCurrentIndex(LookoutDock::VisibilityOn);
  icons->setCurrentIndex(LookoutDock::VisibilityOff);
  checkState(!dock.graphs_->isHidden() && dock.graphs_->compact(3) && !dock.bitrates_->isHidden() &&
             !dock.replay_->isHidden() && dock.activeIcons_->isHidden(),
             "On restores saved graph sizes while icon Off only hides the icon card");
  icons->setCurrentIndex(LookoutDock::VisibilityOn);
  checkState(dock.activeIcons_->roles().contains("recording") && !dock.activeIcons_->roles().contains("storage"),
             "re-enabling icons restores the saved selection");
  const QSettings persisted(dock.settings_.fileName(),QSettings::IniFormat);
  checkState(persisted.value("iconVisibility").toInt()==LookoutDock::VisibilityOn &&
             persisted.value("graph/cpu").toInt()==LookoutDock::GraphMini &&
             !persisted.value("iconVisible/storage",true).toBool(),"visibility and individual choices persist to disk");
  format(dock,0);
  for(const auto &metric:LookoutDock::statDefinitions_)
   dock.settings_.setValue(QString(metric.id)=="bitrate"?"showBitrate":QString("iconVisible/")+metric.id,false);
  dock.refreshPanel();
  checkState(dock.stats_->isHidden() && dock.bitrates_->isHidden() && dock.replay_->isHidden() && dock.information_->isHidden(),
             "all readings and graphs off leaves no empty cards");
  dock.settings_.clear();
  for(auto it=saved.cbegin();it!=saved.cend();++it)dock.settings_.setValue(it.key(),it.value());
  dock.refreshPanel();dock.timer_.start(2000);
 }
 static void format(LookoutDock &dock,int mode){
  const int graph=mode==1 || mode==2?LookoutDock::GraphFull:mode==3?LookoutDock::GraphMini:LookoutDock::GraphOff;
  for(int i=0;i<HistoryGraphs::Count;++i)
   dock.settings_.setValue(QString("graph/")+HistoryGraphs::metrics[i].id,i<3?graph:0);
  dock.settings_.setValue("graph/bitrate",graph);dock.settings_.setValue("graph/replay",graph);
  dock.settings_.setValue("statsDisplay",mode==4 || mode==5?mode:0);
  dock.refreshPanel();
 }
 static void styleMatrix(LookoutDock &dock){
  QVariantMap saved;for(const auto &key:dock.settings_.allKeys())saved[key]=dock.settings_.value(key);dock.dismissAlert();dock.settings_.setValue("showThumbnail",false);dock.settings_.setValue("panelMode",1);dock.settings_.setValue("showInCaptures",true);dock.metricsVisible_=true;dock.settings_.setValue("independentCards",false);dock.settings_.setValue("panelScale",4);dock.settings_.setValue("glowEnabled",false);dock.settings_.setValue("blurAmount",0);dock.timer_.stop();const QString nativeSheet=qApp->styleSheet();qApp->setStyleSheet("QWidget {color: #ffffff; font-size: 14px;} QLabel {background: transparent;}");
  for(const auto &style:LookoutVisuals::themeIds())for(int mode:{0,1,3,4,5})for(int width:{160,240,480})for(double scale:{.65,1.5}){
   dock.settings_.setValue("panelDesign",style);format(dock,mode);dock.settings_.setValue("panelWidth",width);dock.settings_.setValue("customScale",scale);dock.refreshPanel();QApplication::processEvents();
   checkState(dock.statNames_[0]->palette().color(QPalette::WindowText)==dock.badge_->palette().color(QPalette::WindowText),"OBS global text styles cannot override overlay contrast");
   for(auto *widget:dock.movableCards()){const QRect bounds(widget->mapTo(dock.badge_,QPoint()),widget->size());if(!dock.badge_->rect().adjusted(-1,-1,1,1).contains(bounds))std::fprintf(stderr,"style=%s mode=%d width=%d scale=%.2f card=%s root=%dx%d card=%dx%d at %d,%d\n",qPrintable(style),mode,width,scale,qPrintable(widget->objectName()),dock.badge_->width(),dock.badge_->height(),widget->width(),widget->height(),bounds.x(),bounds.y());checkState(dock.badge_->rect().adjusted(-1,-1,1,1).contains(bounds),"style/mode/scale switches keep every card inside its panel");}
   for(auto *widget:QVector<QWidget*>{dock.graphs_,dock.bitrates_,dock.replay_})if(!widget->isHidden())checkState(widget->height()+1>=widget->heightForWidth(widget->width()),"each graph keeps enough height after changing styles and compact modes");
  }
  qApp->setStyleSheet(nativeSheet);dock.settings_.clear();for(auto it=saved.cbegin();it!=saved.cend();++it)dock.settings_.setValue(it.key(),it.value());dock.syncVisibilityControls();dock.refreshPanel();dock.timer_.start(2000);
 }
 static void iconMode(LookoutDock &dock){
  QVariantMap saved;for(const auto &key:dock.settings_.allKeys())saved[key]=dock.settings_.value(key);const bool rec=dock.recordingActive_,stream=dock.streamingActive_;
  dock.setEditMode(false);dock.dismissAlert();dock.settings_.setValue("animationStyle",0);dock.settings_.setValue("statsDisplay",4);dock.settings_.setValue("showThumbnail",false);dock.metricsVisible_=true;dock.settings_.setValue("panelMode",1);dock.settings_.setValue("showInCaptures",true);dock.recordingActive_=dock.streamingActive_=false;dock.refreshPanel();checkState(!dock.badge_->isVisible(),"idle icon mode has no empty panel");
  dock.recordingActive_=true;dock.refreshPanel();checkState(!dock.activeIcons_->isHidden() && dock.activeIcons_->roles().contains("recording") && !dock.activeIcons_->roles().contains("streaming"),"icon mode appears automatically for active recording");
  dock.streamingActive_=true;dock.refreshPanel();checkState(dock.activeIcons_->roles().contains("network") && dock.stats_->isHidden() && dock.graphs_->isHidden() && dock.bitrates_->isHidden() && dock.previewCard_->isHidden() && dock.badgeText_->isHidden(),"icon mode excludes normal cards and inactive stats");
  const int activeCount=dock.activeIcons_->iconCount();
  dock.notify("Network interruption","Connection lost",true);checkState(dock.activeIcons_->hasAlerts() && dock.activeIcons_->iconCount()==activeCount,"network alert highlights its existing icon");dock.dismissAlert();checkState(dock.activeIcons_->iconCount()==activeCount,"dismiss keeps active status icons");
  dock.recordingActive_=dock.streamingActive_=false;dock.notify("Storage full","No recording space",true);checkState(dock.activeIcons_->roles()==QStringList{"alert:storage"},"idle alert displays the relevant icon alone");dock.activateAction(2);checkState(!dock.badge_->isVisible() && dock.alerts_.isEmpty(),"Disable panel suppresses the icon overlay and alerts");
  dock.settings_.setValue("statsDisplay",5);dock.settings_.setValue("panelMode",1);dock.refreshPanel();checkState(dock.activeIcons_->iconCount()==LookoutDock::StatCount && dock.activeIcons_->roles().contains("replay") && !dock.activeIcons_->isHidden(),"all-icons mode retains every status including replay while idle");dock.notify("Storage full","No space",true);checkState(dock.activeIcons_->iconCount()==LookoutDock::StatCount && dock.activeIcons_->toolTip().contains("Storage full"),"all-icons alerts highlight the existing relevant glyph without duplicating it");if(!qEnvironmentVariableIsEmpty("LOOKOUT_GPU_CAPTURE")){QApplication::processEvents();checkState(dock.badge_->grab().save(qEnvironmentVariable("LOOKOUT_GPU_CAPTURE")+".all-icons.png"),"all-icons native layout screenshot");}dock.dismissAlert();dock.replayActive_=true;dock.settings_.setValue("statsDisplay",4);dock.refreshPanel();checkState(dock.activeIcons_->roles().contains("replay") && !dock.activeIcons_->roles().contains("bitrate"),"active-icons mode includes the running replay buffer without recording or streaming bitrate");dock.replayActive_=false;

  for(int mode:{4,5}){format(dock,mode);dock.settings_.setValue("panelMode",1);dock.recordingActive_=dock.streamingActive_=dock.cameraActive_=dock.replayActive_=true;dock.notify("Storage full","No space",true);dock.notify("Encoder issue","Skipped frames",true);dock.notify("Network issue","Disconnected",true);dock.refreshPanel();
   const QStringList metrics{"recording","storage","streaming","encoder","camera","network","cpu","memory","disk-time","bitrate","replay"};
   for(const auto &id:metrics){
    auto *toggle=dock.dialog_->findChild<QCheckBox*>("metric_"+id);
    checkState(toggle && toggle->isEnabled(),"each stat has a toggle in both icon-only modes");
    toggle->setChecked(false);
    checkState(!dock.activeIcons_->roles().contains(id),"disabled metrics do not appear as regular status icons");
   }
   checkState(dock.activeIcons_->iconCount()==3 && dock.activeIcons_->roles().contains("alert:encoder"),
              "disabling every metric preserves alert-only icons");
   dock.dismissAlert();
   checkState(dock.activeIcons_->iconCount()==0 && dock.activeIcons_->isHidden(),"dismissing alerts leaves no empty icon card");
   for(const auto &id:metrics)dock.dialog_->findChild<QCheckBox*>("metric_"+id)->setChecked(true);
  }
  dock.cameraActive_=dock.replayActive_=false;dock.dismissAlert();dock.recordingActive_=rec;dock.streamingActive_=stream;dock.settings_.clear();for(auto it=saved.cbegin();it!=saved.cend();++it)dock.settings_.setValue(it.key(),it.value());dock.syncVisibilityControls();dock.refreshPanel();
 }
 static void alertPresentation(LookoutDock &dock){
  QVariantMap saved;
  for(const auto &key:dock.settings_.allKeys())saved[key]=dock.settings_.value(key);
  dock.settings_.setValue("statsDisplay",0);
  dock.settings_.setValue("panelMode",1);

  dock.settings_.setValue("showThumbnail",true);
  dock.settings_.setValue("showAlertIcon",true);
  dock.settings_.setValue("graph/encoder",LookoutDock::GraphFull);
  dock.metricsVisible_=true;
  dock.notify("Encoder overload","40.8% skipped",true);
  for(bool text:{false,true})for(bool metric:{false,true})for(int icons:{0,1,2})for(int graphs:{0,1,2}){
   dock.settings_.setValue("textStats",text);
   dock.settings_.setValue("iconVisible/encoder",metric);
   dock.settings_.setValue("iconVisibility",icons);
   dock.settings_.setValue("graphVisibility",graphs);
   dock.refreshPanel();
   checkState(!dock.badgeText_->isHidden() && dock.badgeText_->text().contains("40.8% skipped"),
              "panel content switches preserve the current alert callout");
   checkState(!dock.alertIcon_->isHidden() && dock.alertIcon_->property("alertRole")=="encoder" &&
              dock.alertIcon_->property("alertColor").value<QColor>()==dock.warningColor(1),
              "panel content switches preserve the thumbnail symbol and its original severity");
  }
  dock.settings_.setValue("showAlertIcon",false);
  dock.refreshPanel();
  checkState(dock.alertIcon_->isHidden() && !dock.badgeText_->isHidden(),"the thumbnail symbol can be turned off independently");
  dock.settings_.setValue("showAlertIcon",true);
  dock.notify("Stream stopped with an error","The encoder stopped unexpectedly",true);
  checkState(dock.alertIcon_->property("alertRole")=="network","alert details cannot change which icon is used");
  dock.dismissAlert();
  checkState(dock.alertIcon_->isHidden() && dock.badgeText_->isHidden(),"dismissing clears both alert surfaces");
  dock.settings_.clear();
  for(auto it=saved.cbegin();it!=saved.cend();++it)dock.settings_.setValue(it.key(),it.value());
  dock.refreshPanel();
 }
 static void nativePanels(LookoutDock &dock,const QString &path){
#ifdef _WIN32
  SetDllDirectoryW(reinterpret_cast<LPCWSTR>(obsTestPath("bin/64bit").utf16()));
#endif
  auto wait=[](int ms){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();};
  dock.dialog_->hide();dock.setEditMode(false);dock.settings_.setValue("animationStyle",0);dock.settings_.setValue("showInCaptures",true);dock.settings_.setValue("showThumbnail",true);dock.metricsVisible_=true;format(dock,0);dock.settings_.setValue("showBitrate",true);dock.settings_.setValue("panelMode",1);dock.settings_.setValue("blurAmount",0);dock.settings_.setValue("backgroundOpacity",100);dock.settings_.setValue("customPosition",true);dock.settings_.setValue("positionX",180);dock.settings_.setValue("positionY",160);dock.settings_.setValue("thumbnailPosition",1);dock.settings_.setValue("panelScale",4);dock.settings_.setValue("customScale",1);dock.settings_.setValue("panelWidth",336);dock.refreshPanel();wait(250);
  auto capture=[&](QString suffix){const QRect bounds=dock.badge_->geometry();auto image=QGuiApplication::primaryScreen()->grabWindow(0,bounds.x(),bounds.y(),bounds.width(),bounds.height());checkState(!image.isNull() && image.save(path+suffix+".png"),"native GPU panel capture");return image.toImage();};
  auto hasVideo=[&]{const QPoint center=dock.preview_->mapToGlobal(dock.preview_->rect().center());const auto image=QGuiApplication::primaryScreen()->grabWindow(0,center.x()-2,center.y()-2,4,4).toImage();const auto color=image.pixelColor(1,1);return color.blue()>150 && color.green()>50 && color.red()<80;};
  checkState(hasVideo(),"real native GPU thumbnail renders the known test output");capture(".baseline");const auto stable=dock.visibleCardRects();
  for(int i=0;i<3;++i){dock.settings_.setValue("panelMode",0);dock.hidePanel();checkState(!dock.badge_->isVisible(),"native panels hide immediately");dock.settings_.setValue("panelMode",1);dock.refreshPanel();wait(60);checkState(dock.badge_->isVisible() && dock.visibleCardRects()==stable && hasVideo(),"native panels show immediately with live video and stable geometry");}
  QWidget backdrop;backdrop.setWindowFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint);backdrop.setStyleSheet("background: #123726;");backdrop.setGeometry(QGuiApplication::primaryScreen()->geometry());backdrop.show();
  dock.previewAlert(5);capture(".public-alert");
  dock.alertPreviewUntil_=0;dock.settings_.setValue("showThumbnail",false);dock.badge_->hide();
 }
 static void hoverModes(LookoutDock &dock){
  dock.settings_.remove("hoverHideScope");
  dock.settings_.setValue("hideOnHover",true);
  checkState(dock.hoverHideMode()=="panel","existing hover settings keep the hovered-panel behavior");
  checkState(dock.setHoverHideMode("all") && dock.hoverHideMode()=="all","all panels is selectable");
  QJsonObject game{{"visible",true},{"bounds",QJsonObject{{"x",-500},{"y",100}}},
   {"cards",QJsonArray{QJsonObject{{"id","stats"},{"type","stats"},{"x",8},{"y",8},{"w",160},{"h",50}},
                       QJsonObject{{"id","thumbnail"},{"type","thumbnail"},{"x",8},{"y",66},{"w",160},{"h",90}}}}};
  const QPoint menuPointer(-450,130);
  const auto target=QuickPanelBridge::hoverTarget(game,menuPointer,{},CURSOR_SHOWING,false);
  checkState(target=="stats:stats","a visible game menu cursor targets a card on a secondary display");
  checkState(QuickPanelBridge::hoverTarget(game,menuPointer,target,0,false).isEmpty() &&
             QuickPanelBridge::hoverTarget(game,menuPointer,target,CURSOR_SHOWING,true).isEmpty(),
             "hidden and point-locked game cursors restore all cards");
  checkState(QuickPanelBridge::hoverTarget(game,{-450,160},target,CURSOR_SHOWING,false)==target &&
             QuickPanelBridge::hoverTarget(game,{-450,163},target,CURSOR_SHOWING,false).isEmpty() &&
             QuickPanelBridge::hoverTarget(game,{-450,180},target,CURSOR_SHOWING,false)=="thumbnail:thumbnail",
             "hover retains its edge tolerance, restores on exit and switches cards");
  checkState(QuickPanelBridge::hoverTarget(game,menuPointer,{},0,false,true)==target &&
             QuickPanelBridge::hoverTarget(game,{-450,180},target,0,false,true)=="thumbnail:thumbnail" &&
             QuickPanelBridge::hoverTarget(game,{-450,260},target,0,false,true).isEmpty(),
             "opt-in hidden pointer targets cards, switches cards and restores them on exit");
  checkState(QuickPanelBridge::hoverTarget(game,menuPointer,target,0,true,true).isEmpty() &&
             QuickPanelBridge::hoverTarget(game,menuPointer,target,CURSOR_SUPPRESSED,false,true).isEmpty(),
             "opt-in does not override point locks or touch suppression");
  game["edit"]=true;
  checkState(QuickPanelBridge::hoverTarget(game,menuPointer,target,CURSOR_SHOWING,false).isEmpty() &&
             QuickPanelBridge::hoverTarget(game,menuPointer,target,0,false,true).isEmpty(),
             "placement editing keeps the panels visible");
  std::puts("PASS: hidden-pointer-policy");
  std::puts("PASS: game-pointer-policy");
  QJsonObject scene{{"cards",QJsonArray{
   QJsonObject{{"id","stats"},{"type","stats"}},
   QJsonObject{{"id","thumbnail"},{"type","thumbnail"}},
   QJsonObject{{"id","alert"},{"type","alert"}}}}};
  checkState(!QuickPanelBridge::applyHoverVisibility(scene,"stats:stats",false),
             "single-card hover keeps the live thumbnail active");
  auto hiddenCount=[&]{
   int hidden=0;
   for(const auto &card:scene["cards"].toArray())hidden+=card.toObject()["hoverHidden"].toBool();
   return hidden;
  };
  checkState(hiddenCount()==1,"only the hovered panel is marked hidden in single-card mode");
  checkState(QuickPanelBridge::applyHoverVisibility(scene,"stats:stats",true) && hiddenCount()==3,
             "all-panel hover hides the thumbnail and every other card");
  checkState(!QuickPanelBridge::applyHoverVisibility(scene,{},true) && hiddenCount()==0,
             "all panels return on pointer exit");
  dock.activateAction(LookoutDock::DockHover);
  checkState(dock.hoverHideMode()=="off","the dock can disable hover hiding");
  dock.activateAction(LookoutDock::DockHover);
  checkState(dock.hoverHideMode()=="all","the dock restores the selected hover scope");
  checkState(dock.setHoverHideMode("off") && !dock.setHoverHideMode("invalid"),
             "off and invalid modes leave a safe persisted state");
  checkState(dock.settings_.value("hoverHideScope").toString()=="all","off preserves the selected scope");
 }
 static void qaSettings(LookoutDock &dock){
  QVariantMap saved;for(const auto &key:dock.settings_.allKeys())saved[key]=dock.settings_.value(key);const bool rec=dock.recordingActive_,stream=dock.streamingActive_;const auto recRate=dock.recordingBitrate_,streamRate=dock.streamingBitrate_;dock.settings_.setValue("animationStyle",0);dock.settings_.setValue("showInCaptures",true);dock.settings_.setValue("panelMode",1);
  auto *record=dock.dialog_->findChild<QCheckBox*>("metric_recording"),*live=dock.dialog_->findChild<QCheckBox*>("metric_streaming"),*card=dock.dialog_->findChild<QCheckBox*>("metric_bitrate");checkState(record && live && card,"bitrate panel has dedicated card/recording/stream controls");
  format(dock,1);dock.recordingActive_=dock.streamingActive_=true;dock.recordingBitrate_=12000000;dock.streamingBitrate_=6000000;record->setChecked(false);live->setChecked(false);dock.refreshPanel();checkState(dock.bitrates_->hasActiveOutputs(),"bitrate graph follows outputs independently of status readings");record->setChecked(true);live->setChecked(true);
  dock.graphs_->append({240000,{1,2,3}});dock.updateBitrateCard();dock.dialog_->findChild<QPushButton*>("clearHistory")->click();checkState(dock.graphs_->sampleCount()==0 && dock.bitrates_->sampleCount()==0,"Clear history clears metrics and bitrate together");
  dock.settings_.setValue("thumbnailPosition",2);dock.savePreset("QA layout");dock.settings_.setValue("thumbnailPosition",3);checkState(dock.loadPreset("QA layout") && dock.settings_.value("thumbnailPosition").toInt()==2 && dock.dialog_->findChild<QComboBox*>("thumbnailPosition")->currentIndex()==2,"presets restore thumbnail arrangement and its control");
  dock.notify("QA critical","test",true);checkState(dock.dismiss_.interval()==6000,"event notices use the automatic duration");dock.notify("QA retained","test",true,true);dock.dialog_->findChild<QPushButton*>("dismissCurrentAlerts")->click();checkState(dock.alerts_.isEmpty() && !dock.alertActive_,"retained notifications have a reachable dismiss action");
  for(int mode:{0,4,5}){
   dock.settings_.setValue("showThumbnail",true);format(dock,mode);dock.refreshPanel();
   checkState(dock.thumbnailEnabled() && !dock.previewCard_->isHidden(),"enabled thumbnail survives every display mode");
   auto *metrics=mode==0?dock.stats_:static_cast<QWidget*>(dock.activeIcons_);
   for(int position:{0,1,2,3}){
    dock.settings_.setValue("thumbnailPosition",position);dock.refreshPanel();
    checkState(!metrics->isHidden() && (mode==0?dock.previewCard_->width()==metrics->width():
               metrics->width()<=dock.activeIcons_->sizeHint().width()),
               "grouped stats match the thumbnail while icon cards use their natural width");
   }
   dock.settings_.setValue("showThumbnail",false);dock.refreshPanel();
   checkState(!dock.thumbnailEnabled() && dock.previewCard_->isHidden(),"disabled thumbnail stays hidden in every display mode");
  }
  const bool camera=dock.cameraActive_,replay=dock.replayActive_;
  format(dock,4);
  dock.settings_.setValue("panelScale",4);
  dock.settings_.setValue("showThumbnail",true);
  dock.settings_.setValue("thumbnailWidth",160);
  dock.recordingActive_=dock.streamingActive_=false;
  for(const auto *id:{"encoder","cpu","memory"})
   dock.settings_.setValue(QString("iconVisible/")+id,false);
  dock.settings_.setValue("iconVisible/replay",true);
  dock.settings_.setValue("iconVisible/camera",true);
  for(int position:{0,1,2,3}){
   dock.settings_.setValue("thumbnailPosition",position);
   for(int count:{0,1,2}){
    dock.replayActive_=count>=1;
    dock.cameraActive_=count==2;
    dock.refreshPanel();
    const bool matches=dock.activeIcons_->iconCount()==count && dock.preview_->width()==160 &&
                       (count==0 || (dock.activeIcons_->width()==dock.activeIcons_->sizeHint().width() &&
                                     dock.activeIcons_->width()<dock.previewCard_->width()));
    if(!matches)std::fprintf(stderr,"Thumbnail layout: position=%d icons=%d/%d preview=%d card=%d icon bar=%d\n",
      position,dock.activeIcons_->iconCount(),count,dock.preview_->width(),dock.previewCard_->width(),dock.activeIcons_->width());
    checkState(matches,"the icon card fits its icons while the thumbnail keeps its configured width");
   }
  }
  dock.settings_.setValue("showThumbnail",false);
  dock.refreshPanel();
  checkState(dock.activeIcons_->width()==dock.activeIcons_->sizeHint().width(),
             "the icon bar stays compact when the thumbnail is hidden");
  dock.cameraActive_=camera;dock.replayActive_=replay;
  dock.recordingActive_=dock.streamingActive_=true;
  for(const auto *id:{"encoder","cpu","memory","replay","camera"}){
   const QString key=QString("iconVisible/")+id;
   dock.settings_.setValue(key,saved.value(key,true));
  }
  format(dock,0);
  dock.settings_.setValue("showThumbnail",true);
  dock.settings_.setValue("panelScale",4);
  dock.settings_.setValue("thumbnailPosition",0);
  dock.settings_.setValue("panelWidth",400);
  dock.refreshPanel();
  QApplication::processEvents();
  // Qt Quick uses the geometry of a hidden widget tree without waiting for layout events.
  dock.badge_->hide();
  for(int width:{300,401,268}){
   dock.settings_.setValue("panelWidth",width);
   dock.place(dock.badge_,"");
   const auto frame=dock.preview_->geometry();
   const auto card=dock.previewCard_->rect();
   checkState(card.contains(frame) && std::abs(frame.left()-(card.right()-frame.right()))<=1 &&
              frame.top()==8 && card.bottom()-frame.bottom()==8,
              "hidden thumbnail geometry is centered immediately after resizing");
  }
  const auto centered=dock.preview_->pos();
  dock.preview_->move(centered+QPoint(41,0));
  dock.place(dock.badge_,"");
  checkState(dock.preview_->pos()==centered,"layout corrects a stale thumbnail offset even when the card size stays the same");
  dock.settings_.setValue("showThumbnail",false);
  format(dock,1);dock.refreshPanel();
  for(const char *key:{"graph_storage","graph_encoder","graph_network"})dock.dialog_->findChild<QComboBox*>(key)->setCurrentIndex(0);checkState(dock.graphs_->isHidden(),"no empty graph card is drawn with every chart off");
  dock.dialog_->findChild<QCheckBox*>("independentCards")->setChecked(true);dock.settings_.setValue("thumbnailWidth",120);dock.settings_.setValue("panelWidth",400);dock.refreshPanel();checkState(dock.previewCard_->width()==136 && !dock.dialog_->findChild<QComboBox*>("thumbnailPosition")->isEnabled(),"independent thumbnail respects width and grouped-position control is disabled");
  const double previousScale=dock.panelScale();const int previousWidth=dock.stats_->width();const int previousReplay=dock.replay_->width();QWidget *resize=dock.stats_;const QPointF corner=resize->rect().bottomRight()-QPoint(2,2),global=resize->mapToGlobal(corner.toPoint());QMouseEvent press(QEvent::MouseButtonPress,corner,global,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(resize,&press);checkState(dock.resizing_,"card corner exposes a resize transform while settings is open");QMouseEvent move(QEvent::MouseMove,corner+QPointF(40,20),global+QPointF(40,20),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(resize,&move);QMouseEvent release(QEvent::MouseButtonRelease,corner+QPointF(40,20),global+QPointF(40,20),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);QApplication::sendEvent(resize,&release);checkState(!dock.resizing_ && !dock.dragging_ && dock.panelScale()==previousScale && dock.stats_->width()>previousWidth && dock.replay_->width()==previousReplay,"individual resize changes only the selected card width");
  dock.settings_.setValue("offsetX",10000);dock.settings_.setValue("offsetY",10000);dock.place(dock.badge_,"");checkState(dock.cardGeometry_["stats"].width()>=160,"large insets cannot collapse card widths");
  dock.settings_.clear();for(auto it=saved.cbegin();it!=saved.cend();++it)dock.settings_.setValue(it.key(),it.value());dock.settings_.sync();dock.recordingActive_=rec;dock.streamingActive_=stream;dock.recordingBitrate_=recRate;dock.streamingBitrate_=streamRate;for(auto *box:dock.dialog_->findChildren<QCheckBox*>())if(saved.contains(box->objectName())){QSignalBlocker guard(box);box->setChecked(saved.value(box->objectName()).toBool());}dock.syncVisibilityControls();dock.syncGeometryControls();dock.refreshPanel();
 }
 static void audioLevels(LookoutDock &dock){
  obs_audio_info audioConfig{};
  if(!obs_get_audio_info(&audioConfig)){
   audioConfig.samples_per_sec=48000;
   audioConfig.speakers=SPEAKERS_STEREO;
   checkState(obs_reset_audio(&audioConfig),"initialize isolated OBS audio");
  }
  obs_source_info type{};
  type.id="lookout_test_audio_meter";
  type.type=OBS_SOURCE_TYPE_INPUT;
  type.output_flags=OBS_SOURCE_AUDIO;
  type.get_name=[](void*){return "Test audio input";};
  type.create=[](obs_data_t*,obs_source_t *source)->void*{return source;};
  type.destroy=[](void*){};
  obs_register_source(&type);
  auto *mic=obs_source_create(type.id,"Test microphone",nullptr,nullptr);
  auto *desktop=obs_source_create(type.id,"Test desktop",nullptr,nullptr);
  checkState(mic && desktop,"create two OBS mixer sources");
  const auto id=QString::fromUtf8(obs_source_get_uuid(mic));
  checkState(AudioLevels::sources().size()>=2,"enumerate OBS audio sources");
  const int originalMode=dock.panelMode();
  dock.settings_.setValue("panelMode",1);
  dock.settings_.setValue("audioLevels",true);
  dock.settings_.setValue("audioLevelSources",QStringList{id});
  dock.refreshPanel();
  auto *panel=dock.audioLevels_;
  checkState(dock.movableCards().contains("audio-levels") && panel->readings().size()==1,
             "the volume card shows only selected OBS audio sources");
  std::array<float,1024> samples;
  samples.fill(0.5f);
  obs_source_audio audio{};
  audio.data[0]=audio.data[1]=reinterpret_cast<const uint8_t*>(samples.data());
  audio.frames=uint32_t(samples.size());
  audio.samples_per_sec=audioConfig.samples_per_sec;
  audio.speakers=SPEAKERS_STEREO;
  audio.format=AUDIO_FORMAT_FLOAT_PLANAR;
  audio.timestamp=os_gettime_ns();
  obs_source_output_audio(mic,&audio);
  checkState(panel->readings().first().toObject()["db"].toInt()==-6,"OBS audio updates the peak level");
  checkState(panel->meterLevels().size()==1 && panel->meterLevels()[id].toObject()["db"].toInt()==-6,
             "the live meter stream contains the selected source and its OBS peak");
  obs_source_set_name(mic,"Renamed microphone");
  obs_source_set_muted(mic,true);
  const auto muted=panel->readings().first().toObject();
  checkState(muted["name"]=="Renamed microphone" && muted["muted"].toBool() && muted["db"].toInt()==-60,
             "source selection survives a rename and the meter reflects mute");
  const auto oldFree=dock.freeBytes_,oldTotal=dock.totalBytes_;
  dock.freeBytes_=84LL<<30;
  dock.totalBytes_=256LL<<30;
  const auto savedThumbnail=dock.settings_.value("showThumbnail");
  dock.settings_.setValue("showThumbnail",true);
  for(const auto *detail:{"minimal","icons"}){
   dock.settings_.setValue("panelPresentation",detail);
   dock.refreshPanel();
   checkState(dock.movableCards().value("stats")==dock.compactStats_ && panel->isHidden() && panel->hasMeters(),
              "compact presentations share the stats position and keep their selected meter attached");
   checkState(dock.movableCards().contains("thumbnail")==(QString::fromLatin1(detail)=="minimal"),
              "Minimal preserves the enabled thumbnail while Icons remains icon-only");
   const auto rows=dock.compactReadings();
   checkState(rows.size()>=3 && rows.at(1).toObject()["value"]=="84.0 GiB" &&
              std::abs(rows.at(1).toObject()["fraction"].toDouble()-84.0/256)<0.0001 &&
              rows.at(2).toObject()["id"]==id,"compact disk and audio readings use live OBS model data");
  }
  dock.settings_.remove("panelPresentation");
  if(savedThumbnail.isValid())dock.settings_.setValue("showThumbnail",savedThumbnail);
  else dock.settings_.remove("showThumbnail");
  dock.freeBytes_=oldFree;
  dock.totalBytes_=oldTotal;
  dock.settings_.remove("audioLevels");
  dock.settings_.remove("audioLevelSources");
  dock.settings_.setValue("panelMode",originalMode);
  dock.refreshPanel();
  checkState(panel->readings().isEmpty() && !dock.movableCards().contains("audio-levels"),
             "disabling the panel detaches its meters");
  obs_source_release(mic);
  obs_source_release(desktop);
 }
 static void panelWarning(LookoutDock &dock){
  const int originalMode=dock.panelMode();
  const auto originalThumbnail=dock.settings_.value("showThumbnail");
  dock.settings_.setValue("showThumbnail",true);
  dock.activateAction(0);
  QTemporaryDir empty;
  dock.enableQuickRenderer(empty.filePath("missing-lookout-ui.exe"));
  QEventLoop loop;QTimer::singleShot(350,&loop,&QEventLoop::quit);loop.exec();
  auto *warning=dock.findChild<QSystemTrayIcon*>("lookoutPanelWarning");
  checkState(warning && warning->isVisible() && warning->toolTip().contains("renderer"),
             "a renderer startup failure shows the panel warning in the notification area");
  dock.activateAction(2);
  checkState(!warning->isVisible(),"intentionally disabling panels clears the warning");
  delete dock.quick_;dock.quick_=nullptr;
  dock.quickVisible_=false;dock.badge_->setProperty("quickModel",false);
  if(originalThumbnail.isValid())dock.settings_.setValue("showThumbnail",originalThumbnail);
  else dock.settings_.remove("showThumbnail");
  dock.settings_.setValue("panelMode",originalMode);dock.refreshPanel();
 }
 static void rendererStartupGate(LookoutDock &dock,const QString &executable){
  dock.enableQuickRenderer(executable);
  checkState(!dock.quick_ && !dock.isEnabled(),"post-load does not start the renderer before OBS is ready");
  LookoutDock::event(OBS_FRONTEND_EVENT_FINISHED_LOADING,&dock);
  checkState(dock.quick_ && dock.isEnabled(),"OBS readiness starts the pending renderer");
  LookoutDock::event(OBS_FRONTEND_EVENT_EXIT,&dock);
 }
 static void panelSorting(LookoutDock &dock){
  QVariantMap saved;for(const auto &key:dock.settings_.allKeys())saved[key]=dock.settings_.value(key);
  dock.dismissAlert();dock.setEditMode(false);
  dock.settings_.setValue("panelMode",1);dock.settings_.setValue("showInCaptures",true);
  dock.settings_.setValue("independentCards",false);dock.settings_.setValue("showThumbnail",true);
  dock.settings_.setValue("textStats",true);dock.settings_.setValue("iconVisibility",2);
  dock.settings_.setValue("graphVisibility",0);
  dock.settings_.setValue("cardSpacing",11);dock.metricsVisible_=true;
  for(const auto &metric:HistoryGraphs::metrics)dock.settings_.setValue(QString("graph/")+metric.id,0);
  dock.settings_.setValue("graph/encoder",2);dock.settings_.setValue("graph/memory",1);
  dock.settings_.setValue("graph/bitrate",0);dock.settings_.setValue("graph/replay",0);
  dock.settings_.setValue("panelOrder",QStringList{"unknown","stats","stats","memory"});
  checkState(dock.panelOrder().size()==14 && dock.panelOrder().contains("audio-levels") && dock.panelOrder().contains("performance") && dock.panelOrder().first()=="stats" && dock.panelOrder()[1]=="memory",
             "panel order ignores unknown and duplicate entries and restores missing cards");
  dock.editPanelOrder("thumbnail","move",2);dock.editPanelOrder("alert","move",1);
  const auto order=dock.panelOrder();
  dock.notify("Encoder overload","Test alert",true);
  for(int preset=0;preset<5;++preset){
   dock.applyScalePreset(preset);
   for(int position=0;position<4;++position){
    dock.settings_.setValue("thumbnailPosition",position);dock.refreshPanel();
    const auto cards=dock.visibleCardRects();
    checkState(cards.contains("stats") && cards.contains("performance") && cards.contains("alert") && cards.contains("thumbnail") &&
               cards.contains("memory") && cards.contains("encoder"),"every enabled card survives sorted layout changes");
    double bottom=-INFINITY;
    for(const auto &id:order)if(cards.contains(id) && !(position>=2 && id=="thumbnail")){
     checkState(cards[id].top()>=bottom,"sorted cards preserve their spacing at every scale and thumbnail placement");
     bottom=cards[id].bottom()+10;
    }
    checkState(cards["memory"].top()<cards["encoder"].top(),"individual graph cards follow the saved order");
   }
  }
  dock.settings_.setValue("thumbnailPosition",0);dock.refreshPanel();
  checkState(!dock.independentLayout_ && !dock.badge_->layout()->isEnabled(),"sorting keeps grouped movement with stable widget ownership");
  dock.settings_.setValue("textStats",false);dock.dismissAlert();dock.refreshPanel();
  checkState(!dock.visibleCardRects().contains("stats") && !dock.visibleCardRects().contains("performance") &&
             !dock.visibleCardRects().contains("alert") && dock.panelOrder()==order,
             "hidden cards retain their order without empty card slots");
  dock.settings_.setValue("textStats",true);dock.notify("Encoder overload","Test alert",true);
  checkState(dock.visibleCardRects()["stats"].top()<dock.visibleCardRects()["alert"].top(),"restored stats and alerts return to their saved slots");
  dock.savePreset("QA sorted panels");dock.editPanelOrder("","reset");
  checkState(dock.loadPreset("QA sorted panels") && dock.panelOrder()==order,"position presets preserve the panel order");
  dock.settings_.sync();QSettings persisted(dock.settings_.fileName(),QSettings::IniFormat);
  checkState(persisted.value("panelOrder").toStringList()==order,"panel order is saved for the next OBS launch");
  dock.settings_.setValue("independentCards",true);dock.settings_.remove("cardPositions");dock.refreshPanel();
  checkState(dock.independentLayout_ && dock.visibleCardRects()["stats"].top()<dock.visibleCardRects()["alert"].top(),
             "individually movable cards use the saved order for automatic positions");
  dock.settings_.setValue("cardPositions",QVariantMap{{"stats",QPointF(.3,.7)}});
  dock.editPanelOrder("memory","move",0);
  checkState(dock.settings_.value("cardPositions").toMap().value("stats").toPointF()==QPointF(.3,.7)
             && dock.panelOrder().first()=="memory" && dock.canUndoPanelOrder(),
             "reordering preserves manually placed cards and supports undo");
  dock.editPanelOrder("","undo");
  checkState(dock.panelOrder()==order && !dock.canUndoPanelOrder()
             && dock.settings_.value("cardPositions").toMap().value("stats").toPointF()==QPointF(.3,.7),
             "undo restores the previous panel order without moving individually placed cards");
  dock.settings_.setValue("independentCards",false);dock.editPanelOrder("","reset");
  checkState(dock.badge_->layout()->isEnabled() && !dock.graphs_->isHidden(),"restoring defaults recovers the original grouped layout");
  dock.dismissAlert();
  dock.settings_.setValue("graphVisibility",2);
  dock.applyScalePreset(0);
  for(const auto *layout:{"grouped","ordered","independent"}){
   const auto mode=QString::fromLatin1(layout);
   dock.settings_.setValue("independentCards",mode=="independent");
   if(mode=="ordered")dock.settings_.setValue("panelOrder",order);
   else dock.settings_.remove("panelOrder");
   for(int position:{0,1,2,3}){
    dock.settings_.setValue("thumbnailPosition",position);
    dock.settings_.setValue("panelPresentation","full");dock.refreshPanel();
    const auto card=dock.previewCard_->size();
    const auto frame=dock.preview_->geometry();
    dock.settings_.setValue("panelPresentation","minimal");dock.refreshPanel();
    checkState(!dock.previewCard_->isHidden() && dock.previewCard_->size()==card && dock.preview_->geometry()==frame,
               "Full and Minimal retain the same thumbnail card and video frame");
   }
  }
  dock.dismissAlert();dock.settings_.clear();
  for(auto it=saved.cbegin();it!=saved.cend();++it)dock.settings_.setValue(it.key(),it.value());
  dock.settings_.sync();dock.refreshPanel();
 }
 static void exercise(LookoutDock &dock){
  const char *dockButtons[]={"showPanels","hidePanels","cycleDefaultPositions","cyclePositionPresets","panelControls","lookoutSettings"};
  const QStringList legacyButtons{"showPanels","hidePanels","cycleDefaultPositions","cyclePositionPresets","panelControls","lookoutSettings"};
  dock.dockButtonOrder_=dock.completeDockOrder(legacyButtons);
  dock.applyDockOrder(legacyButtons);
  for(const char *name:dockButtons){auto *button=dock.findChild<QPushButton*>(name);checkState(button && button->text().isEmpty() && !button->toolTip().isEmpty() && !button->accessibleName().isEmpty(),"dock is icon-only with accessible action labels");}
  for(const QSize size:{QSize(237,36),QSize(132,68),QSize(100,68),QSize(68,100),QSize(43,196),QSize(237,36)}){
   dock.resize(size);dock.show();QApplication::processEvents();
   checkState(dock.minimumHeight()==size.height(),"dock minimum height follows its current width");
   const int columns=qBound(1,(size.width()-4)/32,6);
   const int left=(size.width()-(columns*32-4))/2;
   QList<QRect> placed;
   for(const char *name:dockButtons){
    auto *button=dock.findChild<QPushButton*>(name);
    const QRect rect(button->mapTo(&dock,QPoint()),button->size());
    checkState(dock.rect().contains(rect),"dock actions fit horizontal, wrapped and narrow vertical slots");
    checkState(rect.topLeft()==QPoint(left+(placed.size()%columns)*32,4+(placed.size()/columns)*32),
               "each dock action shares the centered grid and uniform spacing");
    for(const auto &other:placed)checkState(!other.intersects(rect),"dock action slots do not overlap");
    placed.append(rect);
   }
  }
  dock.setDockLabels(true);
  dock.resize(100,dock.minimumHeight());QApplication::processEvents();
  for(const auto &id:dock.dockOrder_){
   auto *button=dock.dockButtons_[id];
   checkState(!button->text().isEmpty() && !button->icon().isNull() &&
              dock.rect().contains(button->geometry()),"icons and labels fit in a narrow dock");
  }
  dock.resize(dock.sizeHint());QApplication::processEvents();
  for(const auto &id:dock.dockOrder_){
   auto *button=dock.dockButtons_[id];
   checkState(button->text()==button->accessibleName(),"the full label is visible when the dock is wide enough");
  }
  const QSettings labelsPreference(dock.settings_.fileName(),QSettings::IniFormat);
  checkState(labelsPreference.value("dockLabels").toBool(),"dock label mode is saved");
  dock.setDockLabels(false);
  for(const auto &id:dock.dockOrder_)
   checkState(dock.dockButtons_[id]->text().isEmpty(),"switching back restores icon-only buttons");
  dock.editDockOrder("lookoutSettings","remove");
  dock.editDockOrder("toggleThumbnail","add");
  dock.editDockOrder("toggleThumbnail","add");
  dock.editDockOrder("toggleThumbnail","move",0);
  checkState(dock.dockOrder_.first()=="toggleThumbnail","dragging can move an action across multiple slots");
  dock.editDockOrder("toggleThumbnail","move",5);
  dock.editDockOrder("toggleThumbnail","up");
  checkState(dock.dockOrder_.size()==6 && dock.dockOrder_[4]=="toggleThumbnail" &&
             dock.dockButtons_["lookoutSettings"]->isHidden(),"dock actions can be added once, removed, and reordered");
  QSettings persisted(dock.settings_.fileName(),QSettings::IniFormat);
  checkState(persisted.value("dockButtons").toStringList()==dock.dockOrder_,"dock order is saved immediately");
  const auto buttonOrder=dock.dockButtonOrder_;
  const auto enabledOrder=dock.dockOrder_;
  dock.editDockOrder("toggleThumbnail","remove");
  persisted.sync();
  checkState(dock.dockButtonOrder_==buttonOrder && persisted.value("dockButtonOrder").toStringList()==buttonOrder &&
             !dock.dockOrder_.contains("toggleThumbnail"),"disabling keeps the saved row and hides only its dock button");
  dock.editDockOrder("toggleThumbnail","add");
  checkState(dock.dockOrder_==enabledOrder,"re-enabling restores the previous dock position");
  dock.resize(100,68);QApplication::processEvents();
  checkState(dock.dockButtons_["toggleThumbnail"]->pos()==QPoint(36,36),"custom order controls visual placement");
  const bool thumbnail=dock.thumbnailEnabled();
  dock.dockButtons_["toggleThumbnail"]->click();
  checkState(dock.thumbnailEnabled()!=thumbnail &&
             dock.dockButtons_["toggleThumbnail"]->isChecked()==dock.thumbnailEnabled(),"optional toggle reflects the live setting");
  dock.dockButtons_["toggleThumbnail"]->click();
  for(const auto &id:QStringList(dock.dockOrder_))dock.editDockOrder(id,"remove");
  persisted.sync();
  checkState(dock.dockOrder_.isEmpty() && persisted.contains("dockButtons") &&
             persisted.value("dockButtons").toStringList().isEmpty(),"an intentionally empty dock is retained");
  dock.editDockOrder({},"reset");
  checkState(dock.dockOrder_==QStringList({"togglePanels","lookoutSettings"}),"restoring defaults keeps one visibility action and settings");
  const auto savedPanelMode=dock.settings_.value("panelMode");
  const bool savedEditHidden=dock.editHidden_;
  const bool savedSessionNotice=dock.sessionNotice_;
  dock.dockButtons_["togglePanels"]->click();
  const bool shown=dock.panelMode()==1;
  checkState(dock.dockButtons_["togglePanels"]->isChecked()==shown,"the consolidated dock action reflects panel visibility");
  dock.dockButtons_["togglePanels"]->click();
  checkState((dock.panelMode()==1)!=shown,"the consolidated dock action toggles panel visibility");
  dock.settings_.setValue("panelMode",savedPanelMode);
  dock.editHidden_=savedEditHidden;
  dock.sessionNotice_=savedSessionNotice;
  dock.refreshPanel();
  dock.hide();
  for(const char *theme:{"light","dark"})for(const char *name:{"show","hide","settings","recording","streaming","storage","encoder","network","virtual-camera","thumbnail","stats","graphs","layout","alerts","hotkeys","about","cpu","memory","disk-time"}){const QIcon glyph(QString(":/lookout/icons/%1/%2.svg").arg(theme,name));checkState(!glyph.isNull() && !glyph.pixmap(24,24).isNull(),"all approved light and dark icons are embedded and renderable");}
  checkState(dock.styleSheet().isEmpty() && !dock.badge_->styleSheet().isEmpty(),"dock stays native while custom overlay styles are scoped");
  dock.dialog_->resize(980,720);
  auto *tabs=dock.dialog_->findChild<QTabWidget*>();
  for(int i=0;i<tabs->count();++i){tabs->setCurrentIndex(i);QApplication::processEvents();checkState(dock.editMode_,"card dragging stays enabled without extra handle boxes");
   auto *area=qobject_cast<QScrollArea*>(tabs->widget(i));checkState(area->verticalScrollBar()->maximum()==0 && area->horizontalScrollBar()->maximum()==0,"all tab controls fit at desktop size without scrolling");}
  tabs->setCurrentIndex(0);
  dock.dialog_->findChild<QComboBox*>("panelDesign")->setCurrentIndex(1);
  auto *logoMode=dock.dialog_->findChild<QComboBox*>("logoTheme");checkState(logoMode && logoMode->count()==3,"light dark system logo modes");
  logoMode->setCurrentIndex(1);checkState(!dock.brandingDark_ && dock.settings_.value("logoTheme").toInt()==1 && !dock.dialog_->windowIcon().isNull(),"light logo applies and saves throughout settings");const auto lightKey=dock.dialog_->findChild<QLabel*>("lookoutBadge")->pixmap().cacheKey();
  logoMode->setCurrentIndex(2);checkState(dock.brandingDark_ && dock.dialog_->findChild<QLabel*>("lookoutBadge")->pixmap().cacheKey()!=lightKey && !dock.findChild<QPushButton*>("lookoutSettings")->icon().isNull(),"dark logo updates About and dock settings button");logoMode->setCurrentIndex(0);checkState(dock.brandingDark_==dock.darkLogo(),"system logo resolves current operating system preference");
  const auto brandLight=LookoutBrand::badge(false,256).toImage(),brandDark=LookoutBrand::badge(true,256).toImage();checkState(brandLight.pixelColor(0,0).alpha()==0 && brandDark.pixelColor(0,0).alpha()==0,"arch logo preserves transparent outside corners");checkState(brandLight.pixelColor(128,244).lightness()<100 && brandDark.pixelColor(128,244).lightness()>180,"connected foreground follows light and dark identity palettes");const QColor window=brandLight.pixelColor(137,132);checkState(window==QColor("#7b6971"),"light-mode windows match the rear mountain without sky slivers");const QColor core=brandLight.pixelColor(96,106);checkState(core.red()>core.green()*1.5 && core.red()>core.blue()*1.5,"tally retains a predominantly red recording-light identity");const auto retina=LookoutBrand::badge(true,64,2);checkState(retina.width()==128 && retina.devicePixelRatio()==2,"logo renders at physical display density");
  if(!qEnvironmentVariableIsEmpty("LOOKOUT_SCREENSHOT")){const QString path=qEnvironmentVariable("LOOKOUT_SCREENSHOT");checkState(brandLight.save(path+".brand-light.png") && brandDark.save(path+".brand-dark.png"),"production logo previews");LookoutBrand::wordmark(false,QSize(600,160),2).save(path+".wordmark-light.png");LookoutBrand::wordmark(true,QSize(600,160),2).save(path+".wordmark-dark.png");for(int size:{16,24,32,64}){LookoutBrand::badge(false,size,2).save(path+QString(".brand-light-%1.png").arg(size));LookoutBrand::badge(true,size,2).save(path+QString(".brand-dark-%1.png").arg(size));}}
  for(int i=0;i<5;++i){auto *button=dock.dialog_->findChild<QPushButton*>(QString("sizePreset%1").arg(i));checkState(button && !button->menu(),"size presets are plain buttons");}auto *custom=dock.dialog_->findChild<QSpinBox*>("customSizePercent");checkState(custom!=nullptr,"one editable custom size field");const int priorWidth=dock.settings_.value("panelWidth").toInt();custom->setValue(125);const int customWidth=dock.settings_.value("panelWidth").toInt();dock.dialog_->findChild<QPushButton*>("sizePreset0")->click();dock.dialog_->findChild<QPushButton*>("sizePreset4")->click();checkState(dock.settings_.value("panelWidth").toInt()==customWidth && custom->value()==125,"custom size survives switching to a standard preset and back");dock.settings_.setValue("panelWidth",priorWidth);dock.settings_.setValue("panelScale",4);dock.settings_.setValue("customScale",1);dock.refreshPanel();auto *diskWarning=dock.dialog_->findChild<QSpinBox*>("storageWarningPercent");checkState(diskWarning && diskWarning->minimum()>0,"storage warning must be greater than zero");checkState(!dock.dialog_->findChild<QWidget*>("storageApproach") && !dock.dialog_->findChild<QWidget*>("qualityApproach"),"percentage based approach settings are removed");
  auto *shortcut=dock.findChild<QLineEdit*>("hotkeyEditor0");checkState(shortcut!=nullptr,"direct hotkey field available");
  QKeyEvent shortcutEvent(QEvent::KeyPress,Qt::Key_F8,Qt::ControlModifier|Qt::ShiftModifier,0,obs_key_to_virtual_key(OBS_KEY_F8),0);QApplication::sendEvent(shortcut,&shortcutEvent);
  auto *beforeRelease=obs_hotkey_save(dock.keys_[0]);checkState(obs_data_array_count(beforeRelease)==0,"binding waits until assigned key released");obs_data_array_release(beforeRelease);
  QKeyEvent shortcutRelease(QEvent::KeyRelease,Qt::Key_F8,Qt::ControlModifier|Qt::ShiftModifier,0,obs_key_to_virtual_key(OBS_KEY_F8),0);QApplication::sendEvent(shortcut,&shortcutRelease);QEventLoop keyLoop;QTimer::singleShot(150,&keyLoop,&QEventLoop::quit);keyLoop.exec();
  auto *saved=obs_hotkey_save(dock.keys_[0]);checkState(obs_data_array_count(saved)==1 && !shortcut->text().isEmpty(),"shortcut editor applies to real OBS binding");obs_data_array_release(saved);
  obs_key_combination_t external={INTERACT_ALT_KEY,OBS_KEY_F9};obs_hotkey_load_bindings(dock.keys_[0],&external,1);const QString before=shortcut->text();dock.refreshHotkeyEditors();checkState(shortcut->text()!=before,"external OBS hotkey edits reflected in settings");
  checkState(dock.dialog_->findChildren<QLineEdit*>(QRegularExpression("^hotkeyEditor[0-9]+$")).size()==LookoutDock::HotkeyCount,"all plugin shortcuts have editors");
  checkState(dock.dialog_->findChildren<QLineEdit*>(QRegularExpression("^coreHotkey")).isEmpty(),"native OBS shortcut editors absent");
  checkState(!config_get_string(obs_frontend_get_profile_config(),"Hotkeys","OBSBasic.StartRecording"),"native OBS bindings untouched");
  dock.setHotkeyBinding(1,{INTERACT_ALT_KEY,OBS_KEY_F11});dock.findChild<QPushButton*>("clearHotkey1")->click();saved=obs_hotkey_save(dock.keys_[1]);checkState(obs_data_array_count(saved)==0,"Clear removes OBS binding");obs_data_array_release(saved);
  const auto smooth=HistoryGraphs::curve({QPointF(0,5),QPointF(10,1),QPointF(20,7),QPointF(30,2)},true);
  for(int i=0;i<=1000;++i){const auto point=smooth.pointAtPercent(i/1000.0);checkState(point.y()>=1-0.001 && point.y()<=7+0.001,"smooth graph curves do not invent overshooting values");}
  auto *preset=dock.findChild<QComboBox*>("panelDesign");
  checkState(preset && preset->count()==LookoutVisuals::themeIds().size() && preset->itemText(0)=="Follow OBS",
             "only the rebuilt palettes and Follow OBS are selectable");
  preset->setCurrentIndex(2);
  checkState(dock.settings_.value("panelDesign").toString()=="rosewater","panel theme applies and saves immediately");
  checkState(dock.dialog_->findChild<QTabWidget*>("appearanceSections")!=nullptr,"graphs belong to Appearance");
  auto *theme=dock.dialog_->findChild<QComboBox*>("logoTheme");
  for(int mode:{1,2}){
   theme->setCurrentIndex(mode);
   checkState(dock.badge_->palette().color(QPalette::WindowText)==LookoutVisuals::overlayTheme("rosewater",mode==2).color(QPalette::WindowText),
              "the active panel palette follows light and dark");
  }
  auto *chartStyle=dock.dialog_->findChild<QComboBox*>("chartLines");
  checkState(chartStyle && chartStyle->count()==3,"chart style is independently selectable");
  chartStyle->setCurrentIndex(1);
  checkState(dock.graphs_->chartStyle()==ChartStyle::Columns,"the chart style reaches the native renderer");
  preset->setCurrentIndex(1);
  checkState(dock.graphs_->chartStyle()==ChartStyle::Columns,"changing themes preserves the chart style");
  theme->setCurrentIndex(1);
  preset->setCurrentIndex(0);
  checkState(!theme->isEnabled() && dock.darkLogo() && dock.settings_.value("logoTheme").toInt()==1,
             "Follow OBS uses the OBS theme and preserves the saved light appearance");
  preset->setCurrentIndex(1);
  checkState(theme->isEnabled() && !dock.darkLogo(),"leaving Follow OBS restores the saved appearance");
  preset->setCurrentIndex(2);
  HistoryGraphs history;history.configure(300,{true,true,true},{20,2,2});
  for(int i=0;i<=600;++i)history.append({qint64(i)*2000,{800-i*0.05,i%9==0?NAN:double(i%5),double(i%7)}});
  checkState(history.sampleCount()<=452 && history.samples().front().timeMs>=1200000-902000,"graph history is bounded to fifteen minutes");
  const auto retained=history.sampleCount();history.append({1200000,{1,1,1}});checkState(history.sampleCount()==retained,"rapid duplicate samples are ignored");
  history.append({1202000,{799,NAN,NAN}});checkState(std::isnan(history.samples().back().values[1]),"unavailable metric remains a history gap");
  if(!qEnvironmentVariableIsEmpty("LOOKOUT_SCREENSHOT")){history.resize(600,history.heightForWidth(600));checkState(history.grab().save(qEnvironmentVariable("LOOKOUT_SCREENSHOT")+".graphs.png"),"labeled graph rendering");for(int preset=0;preset<3;++preset){history.setChartStyle(static_cast<ChartStyle>(preset));history.resize(600,history.heightForWidth(600));checkState(history.grab().save(qEnvironmentVariable("LOOKOUT_SCREENSHOT")+QString(".preset%1.png").arg(preset)),"graph preset rendering");}}
  history.setChartStyle(ChartStyle::Area);const int compactGraphHeight=history.heightForWidth(600);history.setChartStyle(ChartStyle::Dots);checkState(history.heightForWidth(600)==compactGraphHeight,"all designs default to the same single-column arrangement");
  history.clearHistory();checkState(history.sampleCount()==0,"graph history can be cleared");
  checkState(dock.findChild<QComboBox*>("graph_cpu") && !dock.findChild<QComboBox*>("presentation"),
             "graph sizes are configured per metric without a display-mode dropdown");format(dock,1);
  checkState(!dock.stats_->isHidden() && !dock.graphs_->isHidden(),"graphs can accompany text stats");format(dock,2);
  checkState(!dock.stats_->isHidden() && !dock.graphs_->isHidden(),"graphs always accompany the selected readings");format(dock,0);
  format(dock,3);dock.refreshPanel();
  checkState(dock.graphs_->compact() && dock.statsLayout_->indexOf(dock.statIcons_[LookoutDock::DiskTimeStat])>=0 && dock.previewCard_->isHidden(),"mini graphs retain the selected readings and respect the thumbnail setting");
  checkState(!dock.statNames_[0]->isHidden(),"mini graphs can accompany the readings card");
  dock.recordingActive_=true;dock.streamingActive_=true;dock.recordingBitrate_=12000000;dock.streamingBitrate_=6000000;dock.updateBitrateCard();dock.refreshPanel();
  checkState(!dock.bitrates_->isHidden() && dock.bitrates_->compact() && dock.visibleCardRects().contains("bitrate"),"combined bitrate card participates in compact panel geometry");
  if(!qEnvironmentVariableIsEmpty("LOOKOUT_SCREENSHOT")){dock.settings_.setValue("panelWidth",240);dock.settings_.setValue("panelMode",1);dock.refreshPanel();QApplication::processEvents();QImage mini(dock.badge_->size(),QImage::Format_ARGB32_Premultiplied);mini.fill(Qt::transparent);dock.badge_->render(&mini,QPoint(),QRegion(dock.badge_->rect()),QWidget::DrawWindowBackground|QWidget::DrawChildren|QWidget::IgnoreMask);checkState(mini.save(qEnvironmentVariable("LOOKOUT_SCREENSHOT")+".gaming.png"),"compact gaming overlay preview");dock.transformTimer_.stop();format(dock,1);dock.settings_.setValue("panelWidth",400);dock.refreshPanel();QApplication::processEvents();QImage bitrate(dock.badge_->size(),QImage::Format_ARGB32_Premultiplied);bitrate.fill(Qt::transparent);dock.badge_->render(&bitrate,QPoint(),QRegion(dock.badge_->rect()),QWidget::DrawWindowBackground|QWidget::DrawChildren|QWidget::IgnoreMask);checkState(bitrate.save(qEnvironmentVariable("LOOKOUT_SCREENSHOT")+".bitrates.png"),"shared bitrate panel preview");dock.transformTimer_.stop();dock.settings_.setValue("panelWidth",480);format(dock,3);dock.refreshPanel();}
  dock.settings_.setValue("independentCards",true);dock.setIndependentLayout(true);dock.refreshPanel();checkState(dock.movableCards().contains("bitrate") && dock.cardGeometry_.contains("bitrate"),"bitrate card can be moved independently");dock.settings_.setValue("independentCards",false);dock.setIndependentLayout(false);
  dock.recordingActive_=false;dock.streamingActive_=false;dock.recordingBitrate_.reset();dock.streamingBitrate_.reset();dock.updateBitrateCard();checkState(!dock.bitrates_->isHidden() && !dock.bitrates_->hasActiveOutputs(),"enabled bitrate panel stays discoverable while idle without active lines");
  format(dock,0);dock.refreshPanel();checkState(!dock.graphs_->compact() && !dock.statNames_[0]->isHidden(),"text stats restore after leaving gaming mode");
  auto *range=dock.findChild<QComboBox*>("graphWindow");range->setCurrentIndex(range->findData(300));checkState(dock.settings_.value("graphWindow").toInt()==300,"history range saves immediately");
  auto *position=dock.findChild<QComboBox*>("thumbnailPosition");checkState(position!=nullptr,"thumbnail placement available");
  const auto originalPanelWidth=dock.settings_.value("panelWidth");
  dock.settings_.setValue("panelMode",1);format(dock,0);dock.metricsVisible_=true;
  dock.settings_.setValue("showThumbnail",true);dock.settings_.setValue("panelWidth",300);dock.settings_.setValue("thumbnailWidth",180);dock.refreshPanel();
  checkState(!dock.previewCard_->isHidden() && !dock.information_->isHidden(),"placement test shows both columns");
  const bool fitsSide=QGuiApplication::primaryScreen()->availableGeometry().width()>=
   2*dock.stats_->width()+16+dock.panelLayout_->spacing();
  position->setCurrentIndex(2);dock.place(dock.badge_,"");
  checkState(dock.panelLayout_->direction()==(fitsSide?QBoxLayout::RightToLeft:QBoxLayout::BottomToTop),
             "left thumbnail stacks above the metrics only when the display is too narrow");
  position->setCurrentIndex(0);dock.place(dock.badge_,"");
  checkState(dock.panelLayout_->direction()==QBoxLayout::BottomToTop,"above thumbnail layout");
  position->setCurrentIndex(3);dock.place(dock.badge_,"");
  checkState(dock.panelLayout_->direction()==(fitsSide?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom),
             "right thumbnail stacks below the metrics only when the display is too narrow");
  checkState(!dock.badge_->mask().contains(QPoint(0,0)) && dock.badge_->mask().contains(dock.stats_->mapTo(dock.badge_,dock.stats_->rect().center())),"card mask excludes the global background and includes visible stats");
  LookoutVisuals::roundWidget(dock.preview_,LookoutVisuals::PreviewRadius);checkState(!dock.preview_->mask().contains(QPoint(0,0)),"native thumbnail has rounded clipping");
  dock.settings_.setValue("panelWidth",originalPanelWidth);
  dock.settings_.setValue("thumbnailWidth",180);
  const qint64 previousFree=dock.freeBytes_,previousTotal=dock.totalBytes_;
  const bool storageWasUnavailable=dock.storageUnavailable_,polling=dock.timer_.isActive();
  dock.timer_.stop();
  dock.storageUnavailable_=false;
  dock.settings_.setValue("storageWarningPercent",20);dock.totalBytes_=100LL*1024*1024*1024;dock.freeBytes_=10LL*1024*1024*1024;
  checkState(std::abs(dock.metricRisk(1)-0.5)<0.001,"low disk space sets the warning risk");
  dock.settings_.setValue("alertWarningColor","#22aaee");dock.settings_.setValue("alertCriticalColor","#ff3355");
  checkState(dock.warningColor(0).name()=="#22aaee" && dock.warningColor(1).name()=="#ff3355","custom alert colors");
  dock.freeBytes_=20LL*1024*1024*1024;
  dock.updateStats();
  checkState(dock.metricRisk(1)==0 && dock.statValues_[1]->styleSheet().contains("#22aaee") &&
             dock.statValues_[1]->text()=="20.0 GiB","storage shows only free space and warns at the configured threshold");
  dock.freeBytes_=1;
  dock.updateStats();
  checkState(dock.statValues_[1]->styleSheet().contains("#22aaee") && dock.statValues_[1]->text()=="<0.1 GiB",
             "positive remaining space stays warning colored and never rounds to zero");
  dock.freeBytes_=0;
  dock.updateStats();
  checkState(dock.metricRisk(1)==1 && dock.statValues_[1]->styleSheet().contains("#ff3355") &&
             dock.statValues_[1]->text()=="0.0 GiB","storage becomes critical only when no bytes remain");
  dock.freeBytes_=50LL*1024*1024*1024;checkState(dock.metricRisk(1)<0,"healthy metrics have no alert color");dock.updateStats();checkState(dock.statValues_[1]->styleSheet().isEmpty(),"healthy stat inherits OBS theme");
  dock.reconnectAlarm_=true;checkState(dock.metricRisk(5)==1,"stream interruption is urgent");dock.reconnectAlarm_=false;
  dock.dismissAlert();
  dock.updateStorageAlert();
  dock.freeBytes_=20LL*1024*1024*1024;
  dock.updateStorageAlert();
  checkState(dock.alerts_.contains("Storage running low") && !dock.alerts_["Storage running low"].critical,
             "recording disk warns exactly at the configured percentage");
  dock.activateAction(LookoutDock::DockDismissAlerts);
  dock.updateStorageAlert();
  dock.restoreDismissedAlerts();
  checkState(!dock.alertActive_ && dock.dismissedAlerts_.contains("Storage running low"),
             "dismissal hides a continuing warning for one minute");
  dock.dismissedAlerts_["Storage running low"].reminder.setRemainingTime(0);
  dock.restoreDismissedAlerts();
  checkState(dock.alertActive_ && dock.alerts_.contains("Storage running low"),
             "a persistent storage warning returns after dismissal");
  dock.dismissAlert();
  dock.freeBytes_=0;
  dock.updateStorageAlert();
  checkState(dock.alerts_.contains("Recording disk full") && dock.alerts_["Recording disk full"].critical &&
             dock.dismissedAlerts_.isEmpty(),"disk full immediately replaces a dismissed warning");
  dock.notify("Stream reconnected","Connection restored");
  dock.dismiss_.stop();
  QMetaObject::invokeMethod(&dock.dismiss_,"timeout",Qt::DirectConnection);
  checkState(dock.alerts_.contains("Recording disk full") && !dock.alerts_.contains("Stream reconnected"),
             "a brief event expiring leaves an ongoing disk alert visible");
  dock.freeBytes_=1;
  dock.updateStorageAlert();
  checkState(!dock.alerts_.contains("Recording disk full") && dock.alerts_.contains("Storage running low"),
             "freeing a small amount of space clears the full alert and restores the warning");
  dock.dismissAlert();
  dock.freeBytes_=21LL*1024*1024*1024;
  dock.updateStorageAlert();
  checkState(dock.dismissedAlerts_.isEmpty() && !dock.alertActive_,"recovery cancels the reminder");
  dock.freeBytes_=20LL*1024*1024*1024;
  dock.updateStorageAlert();
  checkState(dock.alerts_.contains("Storage running low"),"a second threshold crossing alerts immediately");
  dock.dismissAlert();
  dock.settings_.setValue("panelMode",2);
  dock.refreshPanel();
  checkState(dock.dismissedAlerts_.isEmpty(),"turning panels off cancels pending reminders");
  dock.settings_.setValue("panelMode",1);
  dock.freeBytes_=previousFree;dock.totalBytes_=previousTotal;dock.storageUnavailable_=storageWasUnavailable;
  if(polling)dock.timer_.start();
  dock.updateStats();checkState(dock.statNames_[1]->text()=="Disk space" && dock.statValues_[0]->text()=="Inactive","compact stats labels and OBS output status");
  checkState(!dock.settings_.value("showInCaptures",false).toBool(),"capture visibility is private by default");
  obs_source_info sourceInfo{};sourceInfo.id="monitor_capture";sourceInfo.type=OBS_SOURCE_TYPE_INPUT;
  sourceInfo.get_name=[](void *){return "Test Display Capture";};sourceInfo.create=[](obs_data_t *,obs_source_t *source)->void *{return source;};sourceInfo.destroy=[](void *){};
  obs_register_source(&sourceInfo);
  auto *source=obs_source_create("monitor_capture","Test display",nullptr,nullptr);checkState(source!=nullptr,"capture fixture");obs_source_inc_showing(source);
  checkState(!dock.showProtected(dock.badge_) && dock.badge_->isHidden(),
             "private panels stay hidden while Automatic Display Capture is showing");
  auto *captureSettings=obs_source_get_settings(source);
  checkState(obs_data_get_int(captureSettings,"method")==0 && obs_source_showing(source),
             "pausing the overlay preserves Display Capture settings and visibility");
  obs_data_release(captureSettings);
  obs_source_dec_showing(source);
  checkState(dock.overlayBlockReason().isEmpty(),"inactive Display Capture does not block private panels");
  obs_source_release(source);
  dock.settings_.setValue("customPosition",true);dock.settings_.setValue("positionX",111);dock.settings_.setValue("positionY",222);dock.savePreset("Test position");
  dock.defaultPosition();checkState(!dock.settings_.value("customPosition").toBool(),"Default restores chosen corner");
  checkState(dock.loadPreset("Test position") && dock.settings_.value("positionX").toInt()==111,"preset restores custom position");
  dock.setEditMode(false);checkState(dock.badge_->windowFlags().testFlag(Qt::WindowTransparentForInput),"closed appearance returns click-through");
  dock.activateAction(0);checkState(dock.panelMode()==1,"Show Panel is persistent");
  dock.notify("Network issue","Connection interrupted",true);dock.activateAction(1);checkState(dock.panelMode()==0 && dock.alertActive_,"alerts override Hide Panel");
  dock.activateAction(2);checkState(dock.panelMode()==2 && !dock.alertActive_ && dock.badge_->isHidden(),"Disable Panel clears and hides alerts");
  dock.notify("Disabled alert","Must not show");checkState(dock.alerts_.isEmpty(),"disabled panel suppresses alerts");
  dock.settings_.setValue("showThumbnail",false);
  dock.activateAction(3);checkState(dock.settings_.value("showThumbnail").toBool(),"thumbnail hotkey toggles preference");dock.activateAction(3);
  dock.activateAction(4);checkState(!dock.metricsVisible_,"stats hotkey temporarily hides metrics");dock.activateAction(4);
  dock.activateAction(5);checkState(dock.settings_.value("showInCaptures").toBool(),"capture visibility hotkey toggles preference");dock.activateAction(5);
  auto *corners=dock.findChild<QPushButton*>("cycleDefaultPositions");
  const int oldCorner=dock.settings_.value("corner",1).toInt();
  for(int step=1;step<=4;++step){
   corners->click();
   checkState(dock.settings_.value("corner").toInt()==(oldCorner+step)%4 && !dock.settings_.value("customPosition").toBool(),"dock cycles all default positions and wraps");
  }
  dock.settings_.setValue("customPosition",true);dock.settings_.setValue("positionX",333);dock.savePreset("Second position");
  auto *presets=dock.findChild<QPushButton*>("cyclePositionPresets");
  checkState(presets->isEnabled(),"saving a preset enables dock cycling");
  presets->click();
  checkState(dock.settings_.value("positionX").toInt()==333,"dock cycles to the next saved position");
  presets->click();
  checkState(dock.settings_.value("positionX").toInt()==111,"dock wraps to the first saved position");
  dock.removePreset("Test position");presets->click();
  checkState(dock.settings_.value("positionX").toInt()==333,"dock cycles remaining presets after a deletion");
  dock.removePreset("Second position");
  checkState(!presets->isEnabled(),"dock preset button disables when no saved positions remain");
  auto *panels=dock.dockButtons_["panelControls"]->menu();
  const auto panelActions=panels->actions();
  checkState(panelActions.size()==4,"dock exposes the four panel visibility controls");
  const auto panelPreferences=dock.settings_.allKeys();
  QMap<QString,QVariant> savedPreferences;
  for(const auto &key:{"statsDisplay","iconVisibility","graphVisibility","textStats","graph/cpu"})
   if(panelPreferences.contains(key))savedPreferences.insert(key,dock.settings_.value(key));
  dock.setDisplayMode(0);
  dock.setContentPreference("textStats",true);
  dock.settings_.setValue("graph/cpu",LookoutDock::GraphMini);
  panels->aboutToShow();
  checkState(panelActions[1]->isChecked(),"dock reads the current text stats preference");
  panelActions[1]->trigger();
  checkState(!dock.textStatsEnabled() && !dock.dockButtons_["toggleTextStats"]->isChecked(),
             "the menu and standalone stats button share the saved preference");
  for(int index:{2,3}){
   auto *submenu=panelActions[index]->menu();
   for(auto *item:submenu->actions()){
    item->trigger();
    const auto current=index==2?dock.iconVisibility():dock.graphVisibility();
    checkState(current==item->data().toInt() && dock.panelMode()==2 && !dock.thumbnailEnabled(),
               "dock changes the selected visibility without affecting overlay mode or thumbnail");
   }
  }
  checkState(dock.graphMode("cpu")==LookoutDock::GraphMini,"global graph visibility preserves per-metric detail");
  for(const auto &key:{"statsDisplay","iconVisibility","graphVisibility","textStats","graph/cpu"}){
   if(savedPreferences.contains(key))dock.settings_.setValue(key,savedPreferences.value(key));
   else dock.settings_.remove(key);
  }
  dock.settings_.setValue("showThumbnail",true);dock.metricsVisible_=false;dock.settings_.setValue("showAlertIcon",true);dock.information_->hide();dock.preview_->setVisible(true);dock.previewCard_->show();dock.alertActive_=true;dock.lastAlertTitle_="Storage running low";dock.alerts_.insert(dock.lastAlertTitle_,{"Low space",false});dock.place(dock.badge_,"");
  checkState(dock.badge_->width()==dock.preview_->width()+32 && dock.badge_->height()==dock.preview_->height()+32,"thumbnail card has uniform inner and outer padding");
  checkState(!dock.alertIcon_->isHidden() && dock.alertIcon_->property("alertRole").toString()=="storage","offending alert icon overlays thumbnail");
  dock.settings_.setValue("showAlertIcon",false);dock.updateAlertIcon();checkState(dock.alertIcon_->isHidden(),"alert icon option can be disabled");
  dock.settings_.setValue("showThumbnail",false);dock.metricsVisible_=true;dock.settings_.setValue("showAlertIcon",true);dock.preview_->hide();dock.previewCard_->hide();dock.dismissAlert();dock.activateAction(1);
  checkState(!dock.findChild<QCheckBox*>("enabled"),"ambiguous Alerts panel toggle removed");
  auto *releases=dock.findChild<QLabel*>("githubReleases");
  checkState(releases && releases->openExternalLinks() &&
             releases->text().contains("https://github.com/technicallyalex/lookout/releases"),
             "About links to the official release page");
  dock.dismissAlert();
  dock.notify("Storage running low","1 GiB available",false,true);
  checkState(dock.alertActive_ && !dock.dismiss_.isActive(),"ongoing alert has no expiry timer");
  dock.sampleNetwork(100,0,false,false,true);
  dock.sampleNetwork(200,10,false,true,true);
  checkState(dock.alerts_.contains("Stream quality degraded"),"network loss notification");
  dock.dismissAlert();
  dock.sampleNetwork(300,15,false,true,true);
  dock.dismissedAlerts_["Stream quality degraded"].reminder.setRemainingTime(0);
  dock.restoreDismissedAlerts();
  checkState(dock.alerts_.value("Stream quality degraded").text.contains("5.0%"),"reminders use current frame loss");
  dock.notify("Storage running low","Low space",false,true);
  dock.sampleNetwork(300,15,true,true,true);
  checkState(dock.alerts_.contains("Stream disconnected"),"reconnect notification");
  checkState(dock.alerts_.contains("Storage running low"),"simultaneous alerts retained");
  dock.sampleNetwork(400,15,false,true,true);
  checkState(dock.alerts_.contains("Stream reconnected") && !dock.alerts_.contains("Stream disconnected") &&
             !dock.alerts_.contains("Stream quality degraded"),"network recovery replaces stale alerts with a short notice");
  dock.activateAction(0);
  dock.dismissAlert();checkState(!dock.alertActive_ && dock.alerts_.isEmpty(),"dismiss clears alerts");
  checkState(dock.stats_->isVisibleTo(dock.information_) && dock.badgeText_->isHidden(),"persistent mode returns to compact status rows");
  dock.activateAction(1);

  dock.notify("Test","Timed notification");checkState(dock.dismiss_.isActive(),"timed alerts expire");dock.dismissAlert();
  checkState(dock.badge_->isHidden(),"nonpersistent panel hides after dismiss");
  checkState(dock.findChild<QPushButton*>("previewWarningColor") && dock.findChild<QPushButton*>("previewCriticalColor"),"separate alert color preview controls");
  const int alertsBefore=dock.alerts_.size();QStringList styles;for(int i=0;i<6;++i)styles<<dock.statValues_[i]->styleSheet();
  dock.previewAlertColor(0);checkState(dock.alertPreviewRisk_==0 && dock.alertPreviewMetric_>=0 && dock.alertPreviewMetric_<6,"warning preview targets disk space");
  dock.applyMetricColors();checkState(dock.statValues_[dock.alertPreviewMetric_]->styleSheet().contains(dock.warningColor(0).name()),"stat uses the warning text color");
  dock.previewAlertColor(1);dock.applyMetricColors();checkState(dock.statValues_[dock.alertPreviewMetric_]->styleSheet().contains(dock.warningColor(1).name()),"stat uses the critical text color");
  checkState(dock.alertPreviewUntil_>dock.alertPreviewClock_.elapsed() && dock.alerts_.size()==alertsBefore,"preview does not generate alerts");
  dock.alertPreviewUntil_=dock.alertPreviewClock_.elapsed()-1;dock.expireAlertPreview();for(int i=0;i<6;++i)checkState(dock.statValues_[i]->styleSheet()==styles[i],"preview restores real stat colors");
  checkState(dock.alertPreviewMetric_==-1 && !dock.alertPreviewTimer_.isActive(),"preview cleanup stops animation");
  dock.previewAlertColor(0);dock.activateAction(1);checkState(dock.alertPreviewUntil_==0 && dock.panelMode()==0,"Hide Panel cancels an explicit preview");
  dock.dismissAlert();dock.notify("Session update","Recording started");checkState(!dock.alertActive_ && dock.badgeText_->isHidden(),"lifecycle events show stats without redundant callouts");
  for(int i=0;i<8;++i){auto *button=dock.findChild<QPushButton*>(QString("previewAlert%1").arg(i));checkState(button!=nullptr,"specific alert preview available");button->click();checkState(dock.alerts_.isEmpty() && !dock.previewAlertTitle_.isEmpty() && dock.badgeText_->text().contains("Preview"),"simulations are visually identified and leave real alerts untouched");checkState(dock.alertPreviewMetric_==(i==6?-1:i<2 || i==5?1:i==2?3:5),"preview highlights the offending stat");}
  dock.findChild<QPushButton*>("stopAlertPreview")->click();checkState(dock.previewAlertTitle_.isEmpty() && dock.badgeText_->isHidden(),"stop preview restores real panel");
  checkState(dock.findChild<QComboBox*>("graphDisplay")==nullptr,"duplicate stats display selector removed");
  dock.place(dock.badge_,"");QApplication::processEvents();
  const auto originalPalette=dock.badge_->palette();QPalette transparent=originalPalette;transparent.setColor(QPalette::Window,QColor(15,15,15,0));dock.badge_->setPalette(transparent);
  QImage surface(dock.badge_->size(),QImage::Format_ARGB32_Premultiplied);surface.fill(Qt::transparent);dock.badge_->render(&surface,QPoint(),QRegion(dock.badge_->rect()),QWidget::DrawWindowBackground|QWidget::DrawChildren|QWidget::IgnoreMask);const QPoint surfacePoint=dock.stats_->mapTo(dock.badge_,QPoint(dock.stats_->width()/2,dock.stats_->height()-4));checkState(surface.pixelColor(surfacePoint).alpha()==255,"card background remains opaque during repaint");checkState(surface.pixelColor(2,2).alpha()==0,"there is no global panel background");dock.badge_->setPalette(originalPalette);
  dock.place(dock.badge_,"");
  auto *opacity=dock.findChild<QSpinBox*>("backgroundOpacity");checkState(opacity!=nullptr,"panel opacity control available");opacity->setValue(40);dock.applyPanelAppearance();
  QImage translucent(dock.badge_->size(),QImage::Format_ARGB32_Premultiplied);translucent.fill(Qt::transparent);dock.badge_->render(&translucent,QPoint(),QRegion(dock.badge_->rect()),QWidget::DrawWindowBackground|QWidget::DrawChildren|QWidget::IgnoreMask);
  const QPoint opacityPoint=dock.stats_->mapTo(dock.badge_,QPoint(dock.stats_->width()/2,dock.stats_->height()-4));const int alpha=translucent.pixelColor(opacityPoint).alpha();checkState(alpha>=100 && alpha<=104 && dock.badge_->windowOpacity()==1.0,"opacity affects background without fading foreground");opacity->setValue(100);dock.applyPanelAppearance();
  checkState(!dock.findChild<QSpinBox*>("blurAmount"),"background blur control is removed");
  bool antialiased=false;
  for(int y=0;y<8;++y)for(int x=0;x<8;++x){
   const auto cornerAlpha=surface.pixelColor(dock.stats_->mapTo(dock.badge_,QPoint(x,y))).alpha();
   antialiased|=cornerAlpha>0 && cornerAlpha<255;
  }
  checkState(antialiased,"rounded card edges retain fractional alpha");
  format(dock,1);
  for(const auto *metric:{"storage","encoder","network"})dock.settings_.setValue(QString("iconVisible/")+metric,true);
  dock.refreshPanel();
  dock.previewAlert(2);
  checkState(dock.statValues_[3]->styleSheet().contains(dock.warningColor(1).name()),"encoder preview colors the affected reading");
  dock.setEditMode(true);
  auto *independent=dock.findChild<QCheckBox*>("independentCards");checkState(independent!=nullptr,"independent card editing option");independent->setChecked(true);checkState(dock.independentLayout_ && dock.stats_->parentWidget()==dock.information_ && !dock.information_->layout()->isEnabled() && dock.graphViews_[1]->samples().size()==dock.graphs_->samples().size(),"independent cards keep their parent and graph views share history");
  QWidget *dragTarget=dock.statNames_[1];const QPointF local=dragTarget->rect().center(),global=dragTarget->mapToGlobal(local.toPoint());QMouseEvent dragPress(QEvent::MouseButtonPress,local,global,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(dragTarget,&dragPress);QMouseEvent dragMove(QEvent::MouseMove,local+QPointF(18,24),global+QPointF(18,24),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(dragTarget,&dragMove);QMouseEvent dragRelease(QEvent::MouseButtonRelease,local+QPointF(18,24),global+QPointF(18,24),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);QApplication::sendEvent(dragTarget,&dragRelease);checkState(dock.settings_.value("cardPositions").toMap().contains("stats") && !dock.dragging_,"dragging a stat label persists its independent card position");
  auto positions=dock.settings_.value("cardPositions").toMap();positions["stats"]=QPointF(.2,.3);dock.settings_.setValue("cardPositions",positions);dock.place(dock.badge_,"");checkState(dock.cardGeometry_.contains("stats") && dock.cardGeometry_.contains("encoder"),"independent card geometry stays addressable");independent->setChecked(false);checkState(dock.information_->layout()->isEnabled() && dock.graphViews_[1]->isHidden(),"grouped layout resumes automatic placement");dock.findChild<QPushButton*>("stopAlertPreview")->click();format(dock,0);
  checkState(dock.dockOrder_==dock.defaultDockOrder() &&
   dock.findChild<QPushButton*>("panelControls")->menu(),
   "the default dock is compact and the optional Panels menu remains available");
  checkState(!dock.dialog_->findChild<QComboBox*>("statsDisplay") && dock.dialog_->findChild<QGroupBox*>("metrics"),"Metrics and Graphs replace the old display-specific controls");dock.settings_.setValue("panelMode",0);format(dock,5);checkState(dock.panelMode()==0,"presentation does not override panel visibility");dock.settings_.setValue("panelMode",1);format(dock,0);
  checkState(!dock.dialog_->findChild<QComboBox*>("animationStyle") && !dock.dialog_->findChild<QPushButton*>("previewMotion"),"transition settings removed");
  dock.settings_.setValue("showBitrate",false);dock.refreshPanel();checkState(dock.statNames_[LookoutDock::BitrateStat]->isHidden(),"bitrate reading has its own toggle");dock.settings_.setValue("showBitrate",true);dock.refreshPanel();
  dock.settings_.setValue("showInCaptures",true);dock.dismissAlert();dock.settings_.setValue("panelMode",1);dock.refreshPanel();dock.badge_->show();dock.transformTimer_.stop();dock.activateAction(1);checkState(!dock.badge_->isVisible(),"Hide is immediate while settings is open");dock.activateAction(0);checkState(!dock.editHidden_ && dock.panelMode()==1,"Show clears edit hiding");
  qaSettings(dock);universalMetrics(dock);styleMatrix(dock);
  const auto geometry=dock.badge_->geometry();const auto mask=dock.badge_->mask();for(int i=0;i<5;++i)dock.place(dock.badge_,"");checkState(dock.badge_->geometry()==geometry && dock.badge_->mask()==mask,"unchanged refresh preserves geometry and rounding");
 }
 static void dockChromeSnapshots(LookoutDock &dock,const QString &directory){
  if(directory.isEmpty())return;
  dock.prepareDockChrome();
  dock.show();
  auto capture=[&](const char *file,int width,bool labels,const QString &status,const QString &reason){
   dock.setDockLabels(labels);
   dock.resize(width,dock.minimumHeight());
   dock.setDockStatus(status,reason);
   dock.layoutDockActions();
   dock.resize(width,dock.minimumHeight());
   QApplication::processEvents();
   const QRect bounds=dock.rect();
   const QRect statusRect=dock.dockStatus_->geometry();
   checkState(bounds.contains(statusRect),"dock status stays inside its surface");
   checkState(statusRect.center().x()==bounds.center().x() &&
    dock.dockStatus_->alignment().testFlag(Qt::AlignHCenter),"dock status is centered above the controls");
   for(const auto &id:dock.dockOrder_){
    const auto rect=dock.dockButtons_.value(id)->geometry();
    checkState(bounds.contains(rect) && !rect.intersects(statusRect),"dock controls stay inside their surface and clear the status");
   }
   checkState(dock.grab().save(directory+"/"+file),"capture the production dock without desktop interaction");
  };
  const bool previousLabels=dock.dockShowsLabels();
  capture("native-dock-wide.png",410,false,"Showing",{});
  capture("native-dock-narrow.png",86,false,"Paused","Panels paused during exclusive fullscreen");
  capture("native-dock-labels.png",440,true,"Showing",{});
  dock.setDockLabels(previousLabels);
 }
 static void capturePanel(LookoutDock &dock,const QString &path){
  dock.setEditMode(false);dock.settings_.setValue("panelWidth",520);dock.settings_.setValue("thumbnailPosition",1);dock.settings_.setValue("showThumbnail",false);dock.metricsVisible_=true;dock.settings_.setValue("panelMode",1);dock.dismissAlert();
  format(dock,0);dock.refreshPanel();QApplication::processEvents();checkState(dock.badge_->grab().save(path),"notification layout screenshot");
  format(dock,1);
  for(const auto &theme:LookoutVisuals::themeIds())for(int mode:{1,2}){
   dock.settings_.setValue("panelDesign",theme);dock.settings_.setValue("logoTheme",mode);
   dock.refreshPanel();QApplication::processEvents();dock.place(dock.badge_,"");
   checkState(dock.graphs_->mapTo(dock.badge_,dock.graphs_->rect().bottomRight()).y()<dock.badge_->height(),"all graph cards fit inside the panel");
   checkState(dock.badge_->grab().save(path+"."+theme+(mode==1?"-light.png":"-dark.png")),"whole panel theme screenshot");
  }
  dock.badge_->hide();dock.settings_.setValue("panelWidth",480);dock.settings_.setValue("thumbnailPosition",3);
 }
 static void checkState(bool value,const char *message){if(!value){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}}
};
namespace {
obs_frontend_event_cb cb=nullptr; void *context=nullptr;
bool ready=false, streaming=false;
int reads=0, outputReads=0;
config_t *profile=nullptr;
void check(bool value,const char *message){if(!value){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}}
void read(){check(ready,"frontend read outside initialized lifetime");++reads;}
}
extern "C" {
config_t *obs_frontend_get_profile_config(){read();return profile;}
bool obs_frontend_is_theme_dark(){return true;}
bool obs_frontend_recording_active(){read();return false;}
bool obs_frontend_streaming_active(){read();return streaming;}
bool obs_frontend_replay_buffer_active(){read();return replayTesting;}
obs_output_t *obs_frontend_get_replay_buffer_output(){read();return obs_output_get_ref(replayTestOutput);}
bool obs_frontend_virtualcam_active(){read();return false;}
void *obs_frontend_get_main_window(){return nullptr;}
obs_output_t *obs_frontend_get_recording_output(){read();++outputReads;return nullptr;}
obs_output_t *obs_frontend_get_streaming_output(){read();check(streaming,"idle streaming output must not be requested");++outputReads;return nullptr;}
void obs_frontend_recording_start(){} void obs_frontend_recording_stop(){}
void obs_frontend_streaming_start(){} void obs_frontend_streaming_stop(){}
void obs_frontend_start_virtualcam(){} void obs_frontend_stop_virtualcam(){}
void obs_frontend_add_event_callback(obs_frontend_event_cb f,void *p){cb=f;context=p;}
void obs_frontend_remove_event_callback(obs_frontend_event_cb f,void *p){check(cb==f&&p==context,"callback removed");cb=nullptr;context=nullptr;}
}
int main(int argc,char **argv){
 QApplication app(argc,argv);QTemporaryDir temp;check(temp.isValid(),"temporary folder");
 check(obs_startup("en-US",temp.path().toUtf8().constData(),nullptr),"libobs startup");
 {
  const auto current=temp.filePath("lookout/lookout.ini");
  const auto previous=LookoutMigration::previousSettingsPath(current);
  check(QDir().mkpath(QFileInfo(current).absolutePath()),"create new settings directory");
  QSettings old(previous,QSettings::IniFormat);
  old.setValue("backgroundOpacity",37);
  old.setValue("blurAmount",58);
  old.setValue("logoTheme",1);
  old.setValue("Sentinel.Preview",QByteArray("{\"bindings\":[]}"));
  old.sync();
  check(LookoutMigration::importSettings(current),"import the previous settings file");
  QSettings migrated(current,QSettings::IniFormat);
  const char *keys[]={"Lookout.Preview"};
  LookoutMigration::migrateShortcuts(migrated,keys,1);
  check(migrated.value("backgroundOpacity").toInt()==37 && migrated.value("blurAmount").toInt()==58 &&
        migrated.value("logoTheme").toInt()==1 && migrated.value("Lookout.Preview")==old.value("Sentinel.Preview") &&
        !migrated.contains("Sentinel.Preview"),"upgrade preserves appearance and transfers shortcut bindings");
  migrated.setValue("backgroundOpacity",62);migrated.sync();
  check(LookoutMigration::importSettings(current) && migrated.value("backgroundOpacity").toInt()==62 &&
        old.value("backgroundOpacity").toInt()==37,"repeat startup preserves the current and legacy settings");
 }
 const bool gpu=!qEnvironmentVariableIsEmpty("LOOKOUT_GPU_CAPTURE");
 if(gpu){obs_add_data_path(obsTestPath("data").toUtf8().constData());const auto graphics=obsTestPath("bin/64bit/libobs-d3d11").toUtf8();obs_video_info video{};video.graphics_module=graphics.constData();video.fps_num=qEnvironmentVariableIsEmpty("LOOKOUT_QUICK_QA")?30:60;video.fps_den=1;video.base_width=video.output_width=1280;video.base_height=video.output_height=720;video.output_format=VIDEO_FORMAT_BGRA;video.colorspace=VIDEO_CS_709;video.range=VIDEO_RANGE_FULL;video.scale_type=OBS_SCALE_BILINEAR;check(obs_reset_video(&video)==OBS_VIDEO_SUCCESS,"initialize real D3D11 test output");obs_add_main_render_callback(qaDraw,nullptr);}
 check(config_open(&profile,temp.filePath("profile.ini").toUtf8().constData(),CONFIG_OPEN_ALWAYS)==CONFIG_SUCCESS,"profile");
 config_set_string(profile,"SimpleOutput","FilePath",temp.path().toUtf8().constData());
 const auto coreKey=obs_hotkey_register_frontend("OBSBasic.StartRecording","Test native recording",[](void *,obs_hotkey_id,obs_hotkey_t *,bool){},nullptr);
 {
  LookoutDock dock(temp.filePath("lookout.ini"));check(cb!=nullptr,"callback registered");
  check(dock.findChildren<QLabel*>().isEmpty(),"dock has no repeated heading or status rows");
  check(!dock.isEnabled() && !LookoutTestAccess::sampling(dock),"controls and sampler disabled during startup");
  QApplication::processEvents();check(reads==0,"no premature timer reads");
  ready=true;cb(OBS_FRONTEND_EVENT_FINISHED_LOADING,context);
  check(dock.isEnabled() && LookoutTestAccess::sampling(dock) && reads>0,"sampling starts after OBS is ready");check(outputReads==0,"idle output not accessed");
  check(dock.findChildren<QSpinBox*>().isEmpty(),"dock has no inline settings");
  dock.openSettings();
  auto *corner=dock.findChild<QComboBox*>("Corner");
  auto *x=dock.findChild<QSpinBox*>("offsetX");
  auto *width=dock.findChild<QSpinBox*>("panelWidth");
  check(corner && x && width,"placement controls in dock");
  corner->setCurrentIndex(2);x->setValue(48);width->setValue(480);
  QSettings saved(temp.filePath("lookout.ini"),QSettings::IniFormat);
  check(saved.value("corner").toInt()==2,"combined panel position saved");
  check(saved.value("offsetX").toInt()==48 && saved.value("panelWidth").toInt()==480,"inset and size saved immediately");
  if(!qEnvironmentVariableIsEmpty("LOOKOUT_SCREENSHOT")){
   dock.resize(300,330);dock.show();QApplication::processEvents();
   check(dock.grab().save(qEnvironmentVariable("LOOKOUT_SCREENSHOT")),"dock screenshot");
   auto *dialog=dock.findChild<QDialog*>();check(dialog!=nullptr,"dedicated settings window");dialog->resize(980,720);QApplication::processEvents();
   check(dialog->findChild<QTabWidget*>()->count()==4,"settings consolidate graphs under Appearance");
   check(dialog->grab().save(qEnvironmentVariable("LOOKOUT_SCREENSHOT")+".settings.png"),"settings screenshot");dock.hide();
  }
  LookoutTestAccess::exercise(dock);
  LookoutTestAccess::iconMode(dock);
  LookoutTestAccess::alertPresentation(dock);
  LookoutTestAccess::panelSorting(dock);
  LookoutTestAccess::audioLevels(dock);
  LookoutTestAccess::hoverModes(dock);
  LookoutTestAccess::panelWarning(dock);
  LookoutTestAccess::dockChromeSnapshots(dock,qEnvironmentVariable("LOOKOUT_QA_SNAPSHOTS"));
  if(gpu && !qEnvironmentVariableIsEmpty("LOOKOUT_REPLAY_QA"))LookoutTestAccess::realReplay(dock);
  if(gpu && qEnvironmentVariableIsEmpty("LOOKOUT_QUICK_QA"))LookoutTestAccess::nativePanels(dock,qEnvironmentVariable("LOOKOUT_GPU_CAPTURE"));
  if(gpu)LookoutTestAccess::quickMigration(dock);
  if(!qEnvironmentVariableIsEmpty("LOOKOUT_SCREENSHOT"))LookoutTestAccess::capturePanel(dock,qEnvironmentVariable("LOOKOUT_SCREENSHOT")+".panel.png");
  streaming=true;cb(OBS_FRONTEND_EVENT_STREAMING_STARTED,context);QApplication::processEvents();check(outputReads>0,"active output sampled");
  ready=false;cb(OBS_FRONTEND_EVENT_SCRIPTING_SHUTDOWN,context);const int before=reads;
  check(!dock.isEnabled() && !LookoutTestAccess::sampling(dock),"controls and sampler disabled during shutdown");
  QApplication::processEvents();check(reads==before,"no timer access during teardown");
  cb(OBS_FRONTEND_EVENT_EXIT,context);
 }
 check(cb==nullptr,"unregistered callback");
 {
  LookoutDock startup(temp.filePath("renderer-gate.ini"));
  ready=true;
  LookoutTestAccess::rendererStartupGate(startup,temp.filePath("missing-lookout-ui.exe"));
  ready=false;
 }
 {
  QSettings legacy(temp.filePath("legacy-metrics.ini"),QSettings::IniFormat);
  legacy.setValue("statsDisplay",6);
  legacy.setValue("iconVisible/network",false);
  legacy.setValue("dockButtons",QStringList{"lookoutSettings","displayMode","toggleMetrics"});
  legacy.sync();
  LookoutDock migrated(legacy.fileName());
  legacy.sync();
  check(legacy.value("statsDisplay").toInt()==0 && legacy.value("graph/storage").toInt()==1 &&
        legacy.value("graph/bitrate").toInt()==1 && legacy.value("graph/replay").toInt()==1 &&
        legacy.value("graph/network",0).toInt()==0,"existing mini chart preferences migrate to Custom");
  check(legacy.value("dockButtons").toStringList()==QStringList{"lookoutSettings","panelControls","toggleTextStats"},
        "updated dock controls retain their saved slots");
 }
 for(const bool enabled:{false,true}){
  QSettings legacy(temp.filePath(enabled?"blur-on.ini":"blur-off.ini"),QSettings::IniFormat);
  legacy.setValue("backgroundBlur",enabled);legacy.setValue("blurAmount",30);
  legacy.setValue("glowEnabled",enabled);legacy.setValue("glowIntensity",80);
  legacy.sync();
  LookoutDock migrated(legacy.fileName());
  legacy.sync();
  check(!legacy.contains("backgroundBlur") && !legacy.contains("blurAmount"),
        "obsolete backdrop settings are discarded");
  check(!legacy.contains("glowEnabled") && !legacy.contains("glowIntensity"),
        "obsolete alert glow settings are discarded");
 }
 {
  LookoutDock reopened(temp.filePath("lookout.ini"));reopened.openSettings();
  check(reopened.findChild<QComboBox*>("thumbnailPosition")->currentIndex()==3,"thumbnail placement restored");
  check(reopened.findChild<QComboBox*>("Corner")->currentIndex()==2,"notification placement restored");
  check(reopened.findChild<QSpinBox*>("panelWidth")->value()==480,"thumbnail width restored");
 }
 if(gpu)obs_remove_main_render_callback(qaDraw,nullptr);obs_hotkey_unregister(coreKey);config_close(profile);obs_shutdown();std::puts("PASS: startup, idle, active output, shutdown and cleanup");
}
