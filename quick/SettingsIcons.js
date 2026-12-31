.pragma library

const pages = ["show", "layout", "anchor", "alerts", "hotkeys", "dock", "about"]
const sections = {
    "Visibility":"show", "Capture privacy":"lock", "Transitions":"motion",
    "Metrics":"stats", "Individual metrics":"stats", "Thumbnail":"thumbnail", "Panel view":"palette",
    "Chart settings":"graphs", "Volume levels":"audio-levels", "Panel order":"layout",
    "Position":"anchor", "Scale":"resize", "Precision placement":"sliders", "Saved layouts":"save",
    "Alert preview":"play", "Recording drive":"storage", "Automatic alerts":"alerts",
    "Alert colors":"palette", "OBS global shortcuts":"hotkeys"
}
const fields = {
    panelMode:"show", hoverHideMode:"hide", hoverHiddenPointer:"hide", showInCaptures:"capture", hiddenPanelsHelp:"about",
    panelTransition:"motion", textStats:"stats", iconVisibility:"layout", graphVisibility:"graphs",
    metricsPaused:"info", thumbnail:"thumbnail", thumbnailPosition:"anchor", showAlertIcon:"alerts",
    panelPresentation:"layout", panelDesign:"palette", logoTheme:"contrast", backgroundOpacity:"opacity",
    chartLines:"graphs", chartDetail:"stats", graphWindow:"clock", clearHistory:"trash",
    audioLevels:"audio-levels", audioDbScale:"ruler", placementEditing:"anchor", edit:"move",
    monitor:"display", corner:"anchor", independentCards:"layout", resetPosition:"reset-position",
    panelScale:"resize", customSizePercent:"ruler", offsetX:"width", offsetY:"height", panelWidth:"width",
    thumbnailWidth:"width", cardSpacing:"spacing", snapDistance:"ruler", snapCards:"magnet", snapScreen:"display",
    previewStatus:"play", storage:"storage", storageWarningPercent:"warning",
    alertsPaused:"info", resumeAlerts:"show", alert0:"warning", alert5:"critical", encoder:"encoder", network:"network", lifecycle:"power",
    alertWarningColor:"warning", alertCriticalColor:"critical", previewAlertColor:"palette",
    resetAlertColors:"undo", shortcutStatus:"hotkeys",
    alertColorsOpen:"palette", panelOrderOpen:"layout"
}

function shortcut(label) {
    const text = (label || "").toLowerCase()
    if (text.includes("dismiss")) return "dismiss-alerts"
    if (text.includes("recordings") || text.includes("capture")) return "capture"
    if (text.includes("corner") || text.includes("position")) return "anchor"
    if (text.includes("layout")) return "layout"
    if (text.includes("thumbnail")) return "thumbnail"
    if (text.includes("volume")) return "audio-levels"
    if (text.includes("graph")) return "graphs"
    if (text.includes("icon")) return "layout"
    if (text.includes("stat") || text.includes("metric")) return "stats"
    if (text.includes("setting")) return "settings"
    if (text.includes("disable")) return "power"
    if (text.includes("hide")) return "hide"
    if (text.includes("show")) return "show"
    if (text.includes("placement")) return "move"
    if (text.includes("panel")) return "layout"
    return "hotkeys"
}

function field(spec) {
    if (spec.icon) return spec.icon
    if (spec.kind === "shortcut") return shortcut(spec.label)
    if (spec.key && spec.key.startsWith("audioSource/"))
        return /\bmic(?:rophone)?\b/i.test(spec.label || "") ? "microphone" : "audio-levels"
    return fields[spec.key] || (spec.kind === "status" ? "info" : "")
}
