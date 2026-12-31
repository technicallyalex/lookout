// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QWidget>
#include <QSettings>
#include <QTimer>
#include <QLabel>
#include <QPointer>
#include <QThreadPool>
#include <obs.h>
#include <obs-frontend-api.h>
#include <obs-hotkey.h>
#include <mutex>
#include <QMap>
#include <QBoxLayout>
#include <QGridLayout>
#include <QElapsedTimer>
#include <QDeadlineTimer>
#include <QColor>
#include <QJsonArray>
#include "history-graphs.hpp"
#include "output-bitrate.hpp"
#include "bitrate-card.hpp"
#include "status-icons.hpp"
#include "replay-buffer.hpp"
#include <QVariantAnimation>
class QuickPanelBridge;
class QPushButton;
class QSystemTrayIcon;
class AudioLevels;
struct os_cpu_usage_info;

class LookoutDock final : public QWidget {
public:
 explicit LookoutDock(const QString &settings);
 ~LookoutDock() override;
 void openSettings();
 void startAfterLoading(){if(!ready_)event(OBS_FRONTEND_EVENT_FINISHED_LOADING,this);}
 void enableQuickRenderer(const QString &executable);
 QSize sizeHint() const override;
protected:
 void resizeEvent(QResizeEvent *) override;
private:
 friend struct LookoutTestAccess;
 friend class QuickPanelBridge;
 QuickPanelBridge *quick_=nullptr;
 QString pendingQuickExecutable_;
 bool quickVisible_=false;
 enum DockAction { DockShowPanels, DockHidePanels, DockDisablePanels, DockThumbnail, DockMetrics,
                   DockCapture, DockCorners, DockPresets, DockDismissAlerts, DockResetPosition,
                   DockSettings, DockPanels, DockTextStats, DockHover, DockTogglePanels,
                   DockCycleDetail, DockCycleGraphs, DockCycleIcons, DockVolume, DockEditPlacement };
 struct DockButton { const char *id,*label,*icon; DockAction action; bool defaultVisible; };
 static constexpr DockButton dockButtonOptions_[] = {
  {"togglePanels","Toggle panels","show",DockTogglePanels,true},
  {"showPanels","Show panels","show",DockShowPanels,false},
  {"hidePanels","Hide panels","hide",DockHidePanels,false},
  {"cycleDefaultPositions","Cycle anchor corners","layout",DockCorners,false},
  {"cyclePositionPresets","Cycle saved positions","replay",DockPresets,false},
  {"panelControls","Panels","stats",DockPanels,false},
  {"lookoutSettings","Settings","settings",DockSettings,true},
  {"toggleThumbnail","Show thumbnail","thumbnail",DockThumbnail,false},
  {"toggleTextStats","Show text stats","graphs",DockTextStats,false},
  {"toggleCaptureVisibility","Include in recordings and streams","capture",DockCapture,false},
  {"toggleHover","Hide on hover","hide",DockHover,false},
  {"dismissAlerts","Dismiss alerts","dismiss-alerts",DockDismissAlerts,false},
  {"resetPanelPosition","Reset panel position","reset-position",DockResetPosition,false},
  {"disablePanels","Disable panels and alerts","power",DockDisablePanels,false}
 };
 QMap<QString,QPushButton*> dockButtons_;
 QLabel *dockStatus_=nullptr;
 QStringList dockOrder_, dockButtonOrder_;
 static QStringList defaultDockOrder();
 QStringList completeDockOrder(const QStringList &order) const;
 void applyDockOrder(const QStringList &order);
 void editDockOrder(const QString &id,const QString &operation,int target=-1);
 bool dockShowsLabels() const;
 void setDockLabels(bool show);
 int preferredDockButtonWidth() const;
 void layoutDockActions();
 void prepareDockChrome();
 void setDockStatus(const QString &status,const QString &reason);
 static void event(obs_frontend_event, void *);
 static void hotkey(void *, obs_hotkey_id, obs_hotkey_t *, bool);
 void tick();
 void notify(const QString &, const QString &, bool critical = false, bool ongoing = false);
 void clearAlert(const QString &title);
 void syncActiveAlerts();
 void restoreDismissedAlerts();
 void updateStorageAlert();
 double storageWarningPercent() const;
 void place(QWidget *window, const QString &prefix);
 bool showProtected(QWidget *window);
 QString overlayBlockReason() const;
 void saveKeys();
 void refreshPanel();
 void updateIcons();
 bool darkLogo() const;
 void updateBranding(bool force=false);
 bool brandingInitialized_=false,brandingDark_=false;
 qreal brandingDpr_=0,brandingDialogDpr_=0;
 bool iconsInitialized_=false, iconsDark_=false;
 void sampleNetwork(int total, int dropped, bool reconnecting, bool sameOutput, bool active);
 void dismissAlert();
 void updateStats();
 enum class PanelPresentation { Full, Minimal, Icons };
 PanelPresentation panelPresentation() const;
 QString diskSpaceText() const;
 QJsonArray compactReadings() const;
 QLabel *compactStats_;
 qint64 recordingSeconds_=-1;
 void updateStatusIcons();
 bool metricEnabled(const QString &id) const;
 bool graphsEnabled() const;
 StatusIconsCard *activeIcons_;
 QVariantAnimation *iconPop_;
 QString iconFingerprint_;
 void applyPanelAppearance();
 void configureGraphs();
 HistoryGraphs *graphs_;
 BitrateCard *bitrates_;
 ReplayCard *replay_;
 LookoutTelemetry::ReplayTracker replayTracker_;
 obs_output_t *replayOutput_=nullptr;
 bool replayActive_=false;
 void updateReplay();
 void detachReplay();
 static void replayPacket(obs_output_t*,encoder_packet*,encoder_packet_time*,void*);
 LookoutTelemetry::BitrateSampler recordingSampler_,streamingSampler_;
 std::optional<double> recordingBitrate_,streamingBitrate_;
 void updateBitrateCard();
 bool thumbnailEnabled() const;
 bool thumbnailDisplayed() const;
 void layoutThumbnail(int cardWidth,int videoWidth);
 int groupedThumbnailWidth(QSize screen) const;
 HistoryGraphs *graphViews_[HistoryGraphs::Count]{};
 bool independentLayout_=false;
 QString dragCard_;
 QRect dragCardStart_;
 QMap<QString,QRect> cardGeometry_;
 void setIndependentLayout(bool enabled);
 void placeIndependent();
 void placeOrdered();
 QStringList panelOrder() const;
 QVariantMap panelOrderState() const;
 bool canUndoPanelOrder() const;
 void editPanelOrder(const QString &id,const QString &operation,int target=-1);
 QVariantMap panelOrderBefore_, panelOrderAfter_;
 bool separateGraphCards() const;
 QMap<QString,QWidget*> movableCards() const;
 double panelScale() const;
 int displayMode() const;
 struct DisplayModeOption { int id; const char *label; };
 static constexpr DisplayModeOption displayModes_[] = {
  {5,"Icons"}, {4,"Active icons"}, {0,"Custom"}
 };
 enum GraphMode { GraphOff, GraphMini, GraphFull };
 enum VisibilityMode { VisibilityOn, VisibilityActive, VisibilityOff };
 static constexpr const char *outputGraphIds_[] = {"bitrate","replay"};
 GraphMode graphMode(const QString &id) const;
 GraphMode visibleGraphMode(const QString &id) const;
 VisibilityMode graphVisibility() const;
 VisibilityMode iconVisibility() const;
 bool textStatsEnabled() const;
 bool metricActive(const QString &id) const;
 void setContentPreference(const QString &key, const QVariant &value);
 bool hasReading(int stat) const;
 std::optional<double> diskMinutesRemaining() const;
 void setDisplayMode(int mode);
 bool iconStripMode() const;
 void applyScalePreset(int preset);
 void applyCustomSize();
 void rememberCustomSize();
 QString hoverHideMode() const;
 bool setHoverHideMode(const QString &mode);
 QMap<QString,QRectF> visibleCardRects() const;
 void presentPanel();
 void hidePanel();
 QElapsedTimer historyClock_;
 bool encoderSampleValid_=false,networkSampleValid_=false;
 void expireAlertPreview();
 void previewAlertColor(double risk);
 void previewAlert(int type);
 void previewThumbnailAlert();
 QString previewAlertTitle_,previewAlertBody_;
 void applyMetricColors();
 int alertPreviewMetric_=-1;
 double alertPreviewRisk_=0;
 double metricRisk(int index) const;
 QColor warningColor(double risk) const;
 QTimer alertPreviewTimer_;
 QElapsedTimer alertPreviewClock_;
 qint64 alertPreviewUntil_=0;
 double encoderPercent_=0, networkPercent_=0;
 void layoutStats(int width);
 void setEditMode(bool enabled);
 void saveTransform();
 void defaultPosition();
 void syncGeometryControls();
 void savePreset(const QString &name);
 bool loadPreset(const QString &name);
 void removePreset(const QString &name);
 bool eventFilter(QObject *,QEvent *) override;
 QWidget *stats_, *performance_;
 QGridLayout *statsLayout_, *performanceLayout_;
 enum Stat { RecordingStat, StorageStat, StreamingStat, EncoderStat, CameraStat, NetworkStat,
             CpuStat, MemoryStat, DiskTimeStat, BitrateStat, ReplayStat, StatCount };
 static constexpr Stat statOrder_[StatCount]={RecordingStat,StreamingStat,StorageStat,DiskTimeStat,
  CameraStat,ReplayStat,BitrateStat,CpuStat,MemoryStat,EncoderStat,NetworkStat};
 static bool isPerformanceStat(int stat);
 unsigned laidOutStats_=~0u;
 struct StatDefinition { const char *id; LookoutStats::Label label; const char *icon; };
 static constexpr StatDefinition statDefinitions_[StatCount] = {
  {"recording",LookoutStats::recording,"recording"}, {"storage",LookoutStats::storage,"storage"},
  {"streaming",LookoutStats::streaming,"streaming"}, {"encoder",LookoutStats::encoder,"encoder"},
  {"camera",LookoutStats::camera,"virtual-camera"}, {"network",LookoutStats::network,"network"},
  {"cpu",LookoutStats::cpu,"cpu"}, {"memory",LookoutStats::memory,"memory"}, {"disk-time",LookoutStats::diskTime,"disk-time"},
  {"bitrate",LookoutStats::bitrate,"graphs"}, {"replay",LookoutStats::replay,"replay"}
 };
 QLabel *statIcons_[StatCount], *statNames_[StatCount], *statValues_[StatCount];
 os_cpu_usage_info *cpuSampler_=nullptr;
 std::optional<double> cpuUsage_;
 quint64 residentBytes_=0;
 bool recordingPaused_=false;
 LookoutTelemetry::RecordingSpaceEstimate recordingSpace_;
 QTimer transformTimer_,cardLayoutTimer_;
 bool editHidden_=false;
 bool editMode_=false, placing_=false, dragging_=false,resizing_=false,transformChanged_=false;
 double resizeScaleStart_=1;
 QSize resizePanelStart_;
 int resizeThumbnailStart_=320;
 QPoint dragOrigin_, windowOrigin_;
 QSettings settings_;
 QTimer timer_, dismiss_, thumbnailAlertPreview_;
 QWidget *badge_;

 QLabel *badgeText_, *alertIcon_;
 QString lastAlertTitle_;
 int panelMode() const;
 void activateAction(int action);
 void syncVisibilityControls();
 void updateAlertIcon();
 void resetAlertRule(const QString &key);
 QColor alertColor(const QString &title,bool critical) const;
 QString encoderText_, networkText_, captureStatus_;
 QString panelWarningReason_;
 QSystemTrayIcon *panelWarning_=nullptr;
 void setCaptureStatus(const QString &text);
 void setPanelWarning(const QString &reason);
 void setHotkeyBinding(int index,obs_key_combination_t combination);
 void refreshHotkeyEditors();
 QString hotkeyFingerprint_;
 QPointer<QDialog> dialog_;
 QWidget *preview_, *previewCard_;
 QWidget *information_;
 AudioLevels *audioLevels_;
 QBoxLayout *panelLayout_;
 bool recordingActive_=false, streamingActive_=false, cameraActive_=false;
 unsigned transitioningOutputs_=0;
 static constexpr int HotkeyCount=19;
 static QStringList shortcutLabels();
 obs_hotkey_id keys_[HotkeyCount];
 struct Key { LookoutDock *self; int action; } keyData_[HotkeyCount];
 QThreadPool pool_;
 std::mutex mutex_;
 bool checking_ = false, resultReady_ = false;
 qint64 freeBytes_ = -1, totalBytes_ = -1, resultBytes_ = -1, resultTotalBytes_ = -1;
 enum class StorageAlert { None, Low, Full, Unavailable };
 StorageAlert storageAlert_ = StorageAlert::None;
 bool encoderAlarm_ = false, storageUnavailable_ = false;
 bool ready_ = false, alertActive_ = false, sessionNotice_=false, metricsVisible_=true;
 struct Alert { QString text; bool critical; bool ongoing = true; };
 QMap<QString,Alert> alerts_;
 struct DismissedAlert { Alert alert; QDeadlineTimer reminder; };
 QMap<QString,DismissedAlert> dismissedAlerts_;
 obs_output_t *lastStream_ = nullptr;
 int networkTotal_ = 0, networkDropped_ = 0;
 bool networkAlarm_ = false, reconnectAlarm_ = false;
 obs_output_t *lastOutput_ = nullptr;
 int lastTotal_ = 0, lastSkipped_ = 0;
 int probeTicks_ = 0;
 QString storagePath_, resultPath_;
};
