import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Chrome.js" as Chrome
import "SettingsIcons.js" as Icons

Control {
    id: root
    required property var controller
    readonly property var state: controller.settings
    readonly property var values: state.values || ({})
    readonly property var chrome: Chrome.colors(!!state.dark, state.panelPalette)
    readonly property color ink: chrome.text
    readonly property color muted: chrome.muted
    readonly property color edge: chrome.rule
    readonly property color pageColor: chrome.window
    readonly property bool darkAppearance: chrome.dark
    readonly property color surface: chrome.surface
    readonly property color accent: chrome.accent
    enum Page { OverlayPage, PanelsPage, PlacementPage, AlertsPage, ShortcutsPage, DockPage, AboutPage }
    property int page: Settings.PanelsPage
    property int panelTab: 2
    property bool alertColorsOpen: false
    property bool panelOrderOpen: false
    readonly property bool compact: width < 760
    readonly property bool focusedPanels: page === Settings.PanelsPage
    readonly property bool fullView: (values.panelPresentation || "full") === "full"
    readonly property bool iconView: values.panelPresentation === "icons"
    readonly property bool widePage: page === Settings.OverlayPage || page === Settings.PanelsPage ||
                                     page === Settings.PlacementPage || page === Settings.AlertsPage
    readonly property int columnCount: page === Settings.PanelsPage ?
                                       (width >= 970 ? 2 : 1) :
                                       widePage && width >= 960 ? 2 : 1
    readonly property var sections: groups()
    implicitWidth: 1128
    implicitHeight: Math.ceil(43 + (compact ? 48 : 0) + 30 + pageBody.implicitHeight)
    readonly property var navigation: ["Overlay", "Panels", "Placement", "Alerts", "Shortcuts", "Dock", "About"]
    readonly property var panelTabs: [
        {label:"View", tab:2},
        {label:"Metrics", tab:0},
        {label:"Sources", tab:1}
    ]
    readonly property var destinations: [
        {label:"Panels", pages:[Settings.PanelsPage]},
        {label:"Overlay", pages:[Settings.OverlayPage, Settings.PlacementPage],
            tabs:[{label:"Visibility", page:Settings.OverlayPage}, {label:"Placement", page:Settings.PlacementPage}]},
        {label:"Alerts", pages:[Settings.AlertsPage]},
        {label:"Controls", pages:[Settings.DockPage, Settings.ShortcutsPage],
            tabs:[{label:"Dock buttons", page:Settings.DockPage}, {label:"Keyboard shortcuts", page:Settings.ShortcutsPage}]},
        {label:"About", pages:[Settings.AboutPage]}
    ]
    readonly property var destination: destinations.find(item => item.pages.includes(page)) || destinations[0]
    readonly property var pageTabs: focusedPanels ? panelTabs : destination.tabs || []
    readonly property var visibilityOptions: ["On", "Active", "Off"]
    palette.window: pageColor
    palette.base: chrome.control
    palette.alternateBase: chrome.bottom
    palette.button: chrome.control
    palette.windowText: ink
    palette.buttonText: ink
    palette.brightText: ink
    palette.text: ink
    palette.highlight: accent
    palette.highlightedText: chrome.primaryText
    palette.mid: edge
    font.family: "Segoe UI"
    font.pixelSize: 13
    background: Rectangle { color: root.pageColor }
    Accessible.name: "lookout settings"

    function openPage(index) {
        controller.captureShortcut(-1);
        root.page = index;
        scroll.contentItem.contentY = 0;
    }
    function openPanelTab(index) {
        panelTab = index;
        scroll.contentItem.contentY = 0;
    }
    function toggle(key,label,note,disabled) { return {kind:"toggle",key:key,label:label,note:note,disabled:disabled}; }
    function statLabel(id) { return (state.statLabels || {})[id] || ""; }
    function metricRow(id, label, icon, graph) {
        return {kind:"metricRow", key:"metric/"+id, label:label, icon:icon || id,
                toggleKey:id === "bitrate" ? "showBitrate" : "iconVisible/"+id,
                toggleDisabled:!fullView && id !== "recording" && id !== "storage",
                graphKey:graph ? "graph/"+id : "", graphDisabled:!fullView};
    }
    function alert(id,label,note) {
        return {kind:"preview",key:"alert"+id,label:label,note:note,value:id};
    }
    function choice(key,label,options,ids,disabled) { return {kind:"choice",key:key,label:label,options:options,ids:ids,disabled:disabled}; }
    function choiceStrip(key,label,options,ids,disabled,stacked) {
        return Object.assign(choice(key,label,options,ids,disabled),{segmented:true,stackChoices:stacked});
    }
    function number(key,label,min,max,factor,disabled) { return {kind:"number",key:key,label:label,min:min,max:max,factor:factor,disabled:disabled}; }
    function action(key,label,button,value,disabled) { return {kind:"action",key:key,label:label,button:button,value:value,disabled:disabled}; }
    function group(title,fields) { return {title:title,fields:fields}; }
    function disclosure(key, label, fields) {
        return group("", [{kind:"link", key:key, label:(root[key] ? "Hide " : "Show ") + label,
            activate:() => root[key] = !root[key]}].concat(root[key] ? fields : []));
    }
    function columnSections(column) {
        if (page === Settings.PanelsPage) {
            if (sections[0]?.title !== "Metrics")
                return [];
            if (panelTab === 0) {
                const rows = sections[0].fields;
                const visibility = group("Visibility", rows.slice(0, 4));
                const metrics = group("Individual metrics", rows.slice(4));
                return columnCount === 1 ? [visibility, sections[3], metrics] :
                    (column === 0 ? [visibility, sections[3]] : [metrics]);
            }
            if (panelTab === 2) {
                const preview = {title:"", fields:[], preview:true};
                return columnCount === 1 ? [sections[2], preview] : (column === 0 ? [sections[2]] : [preview]);
            }
            return columnCount === 1 ? [sections[1], sections[4]] : [sections[column === 0 ? 1 : 4]];
        }
        if (columnCount === 1) return sections;
        if (page === Settings.AlertsPage)
            return column === 0 ? sections.slice(0,1) : sections.slice(1);
        return column === 0 ? sections.slice(0,2) : sections.slice(2);
    }
    function groups() {
        const v=values;
        switch(page) {
        case Settings.OverlayPage: return [
            group("Visibility", [
                Object.assign(choiceStrip("panelMode","Panel visibility",["Alerts only","Always","Off"],null,false,true),
                    {note:"Off also turns off alerts."}),
                Object.assign(choiceStrip("hoverHideMode","Hide on hover",["Off","Hovered panel","All panels"],
                    ["off","panel","all"],false,true),{note:"Panels stay visible while editing placement."}),
                toggle("hoverHiddenPointer","Use hidden Windows pointer",
                    "For games that draw their own cursor. Hover also works during play if the hidden pointer moves.",
                    v.hoverHideMode === "off")]),
            group("Capture privacy",[
                toggle("showInCaptures","Include in recordings and streams"),
                {kind:"status",label:state.captureStatus || "Private by default"},
                {kind:"link",key:"hiddenPanelsHelp",label:"Troubleshoot hidden panels",activate:() => root.openPage(Settings.AboutPage)}]),
            group("Transitions", [
                Object.assign(choiceStrip("panelTransition","Show and hide",["Instant","Fade","Flash","Slide","Blur","Fall"],
                       ["instant","fade","flash","slide","blur","fall"],state.transitionPreview,true),
                       {columns:3, transitionPreview:true})])];
        case Settings.PanelsPage: return [
            group("Metrics", [
                toggle("textStats","Show text stats","",!fullView),
                Object.assign(choice("iconVisibility","Icons",visibilityOptions,null,!fullView),
                    {segmented:true, note:"Active follows running OBS outputs."}),
                Object.assign(choice("graphVisibility","Show graphs",visibilityOptions,null,!fullView),
                    {segmented:true, note:"Active follows related OBS outputs."}),
                {kind:"note",key:"metricsPaused",hidden:fullView && v.iconVisibility !== 2 && v.graphVisibility !== 2,
                 note:!fullView ? "Separate text stats, icon lists, and charts are available in Full view." :
                     (v.iconVisibility === 2 && v.graphVisibility === 2 ? "Icons and graphs paused" :
                     v.iconVisibility === 2 ? "Icons paused" : "Graphs paused") + " · Individual selections are saved."},
                {kind:"metricHeader",key:"metricHeader"},
                metricRow("recording",statLabel("recording") || "Recording"),
                metricRow("streaming",statLabel("streaming") || "Stream"),
                metricRow("camera",statLabel("camera") || "Virtual Camera","virtual-camera"),
                metricRow("replay",statLabel("replay") || "Replay Buffer",null,true),
                metricRow("storage","Disk space",null,true),
                metricRow("encoder","Skipped frames",null,true),
                metricRow("network","Dropped frames",null,true),
                metricRow("bitrate","Bitrate","graphs",true),
                metricRow("cpu","CPU usage",null,true),
                metricRow("memory","Memory usage",null,true),
                metricRow("disk-time","Disk full in",null,true)]),
            group("Thumbnail", [
                Object.assign(choiceStrip("thumbnailPosition","Position relative to metrics",
                       ["Above","Below","Left","Right"].concat(state.panelOrderCustomized ? ["Panel order"] : []),
                       null,iconView || (v.independentCards && !v.iconStrip),true),
                       {columns:state.panelOrderCustomized ? 3 : 4}),
                {kind:"toggle",key:"showAlertIcon",label:"Show alert symbol on thumbnail",
                 disabled:iconView || !v.thumbnail,thumbnailPreview:true,previewDisabled:iconView}]),
            group("Panel view", [
                {kind:"choice",key:"panelPresentation",label:"Panel detail",
                 options:["Full","Minimal","Icons"],ids:["full","minimal","icons"],
                 segmented:true, note:"Full shows your selected panels. Minimal shows key readings. Icons shows indicators."},
                toggle("thumbnail","Show thumbnail",iconView ?
                    "Your thumbnail will return when you switch to Full or Minimal." : "",iconView),
                choice("panelDesign","Panel theme",state.themeNames || ["Follow OBS"],state.themeIds || ["obs"]),
                Object.assign(choiceStrip("logoTheme","Appearance",["System","Light","Dark"],null,v.panelDesign === "obs"),
                    {resolvedIndex:v.panelDesign === "obs" ? (state.dark ? 2 : 1) : undefined,
                     note:v.panelDesign === "obs" ? "Following OBS (" + (state.dark ? "Dark" : "Light") + ")." : ""}),
                number("backgroundOpacity","Card opacity (%)",0,100)]),
            group("Chart settings", [
                Object.assign(choiceStrip("chartLines","Chart style",state.chartStyleNames || ["Filled area"],state.chartStyleIds || ["area"],!fullView),
                    {choiceWidth:260, note:v.chartLines === "columns" ? "Shows the highest reading in each interval." :
                        v.chartLines === "dots" ? "Shows readings without connecting them." : ""}),
                Object.assign(choiceStrip("chartDetail","Chart labels",["Axes and time","Time only"],null,!fullView),
                    {choiceWidth:224}),
                Object.assign(choiceStrip("graphWindow","Chart time range",["30 sec","1 min","5 min","15 min"],[30,60,300,900],!fullView),
                    {choiceWidth:224}),
                action("clearHistory","Chart samples from this session","Clear history",undefined,!fullView)]),
            group("Volume levels", [
                toggle("audioLevels","Show volume levels"),
                toggle("audioDbScale","Show color-coded dB scale","",!fullView),
                {kind:"note",note:(state.audioSources || []).length ?
                    "Choose the OBS audio sources to show." : "No OBS audio sources are available."}
            ].concat((state.audioSources || []).map(source => toggle("audioSource/"+source.id,source.name))))];
        case Settings.PlacementPage: return [
                group("Position", [
                    {kind:"status",key:"placementEditing",label:"Editing panel placement",hidden:!state.editing,
                     note:"Drag a card to move it, or pull its corner grip to resize it."},
                    {kind:"command",key:"edit",label:state.editing ? "Done editing" : "Edit panel placement",
                     value:!state.editing,primary:true},
                    choice("monitor","Display",state.monitors || []),
                    choiceStrip("corner","Anchor corner",["Top left","Top right","Bottom left","Bottom right"],null,false,true),
                    toggle("independentCards","Move cards individually","",v.iconStrip),
                    action("resetPosition","Returns cards to the selected anchor.","Reset to anchor")]),
                group("Scale",[
                    {kind:"sizes",key:"panelScale",options:["Small","Normal","Large","Extra large","Custom"]},
                    Object.assign(number("customSizePercent","Custom scale (%)",45,300),
                        {dimWhenUnfocused:v.panelScale !== 4})]),
                group("Precision placement",[
                number("offsetX","Horizontal inset (px)",0,10000),number("offsetY","Vertical inset (px)",0,10000),
                number("panelWidth","Metrics column width (px)",128,960),
                Object.assign(number("thumbnailWidth","Thumbnail width (px)",80,800),
                    {note:"Used when shown alone, with icons only, or with independent cards."}),
                number("cardSpacing","Card spacing (px)",0,64),number("snapDistance","Snap distance (px)",0,64),
                toggle("snapCards","Snap to other cards"),toggle("snapScreen","Snap to display edges")]),
                {title:"Saved layouts",fields:[],presets:true},
                Object.assign(disclosure("panelOrderOpen","panel order",[]),{panelOrder:root.panelOrderOpen})];
        case Settings.AlertsPage: return [
            group("Recording drive",[
                {kind:"status",key:"alertsPaused",label:"Alerts are off",hidden:v.panelMode !== 2,
                    note:"Your choices are saved. Set Panel visibility to Alerts only or Always to resume alerts."},
                {kind:"link",key:"resumeAlerts",label:"Open panel visibility",hidden:v.panelMode !== 2,
                    activate:() => root.openPage(Settings.OverlayPage)},
                toggle("storage","Storage alerts","Monitors the drive OBS uses for recordings and warns if it becomes unavailable."),
                number("storageWarningPercent","Warn at free space (%)",1,99,1,!v.storage),
                alert(0,"Low free space","Free space is at or below your warning level."),
                alert(5,"Disk full","No space is available to OBS."),
                {kind:"note",note:"Previews last 10 seconds, even when alerts are off."}]),
            group("Automatic alerts",[
                Object.assign(toggle("encoder","Encoding lag","Warns if OBS skips at least 2% of frames in the last sample."),
                    {value:2,alertPreview:true}),
                Object.assign(toggle("network","Stream connection","Reports disconnects, reconnections, stream errors, and frame loss of 2% or more in the last sample."),
                    {value:4,alertPreview:true}),
                toggle("lifecycle","Reveal panels on start or stop",
                    "Applies to recording, streaming, virtual camera, and replay buffer."),
                {kind:"note",note:"Alerts clear when the problem ends. Dismissed alerts return after 1 minute if the problem continues. New problems appear immediately."},
                {kind:"note",note:"Reconnection, stream error and output notices last 6 seconds."}]),
            disclosure("alertColorsOpen","alert colors",[
                {kind:"color",key:"alertWarningColor",label:"Warning color"},
                {kind:"color",key:"alertCriticalColor",label:"Critical alert color"},
                {kind:"alertColorPreview",key:"previewAlertColor",label:"Preview alert colors"},
                {kind:"command",key:"resetAlertColors",label:"Use theme colors"}]),
            group("", [
                {kind:"previewActions",key:"previewActions",hidden:!state.hasPreview && !state.hasAlerts}
            ])];
        case Settings.ShortcutsPage: return [group("OBS global shortcuts",
            [{kind:"note",note:"Changes apply immediately. Shortcuts work while OBS is in the background."},
             {kind:"status",key:"shortcutStatus",label:state.shortcutError || "Listening for a shortcut",
              note:controller.shortcutIndex >= 0 ? "Press a key combination, or press Esc to cancel." : "",
              hidden:controller.shortcutIndex < 0 && !state.shortcutError}].concat(
            (state.shortcutLabels || [])
            .map((label,index) => ({kind:"shortcut",label:label,index:index}))))];
        default: return [];
        }
    }

    contentItem: GridLayout {
        columns: root.compact ? 1 : 2
        rowSpacing: 0
        columnSpacing: 0
        Rectangle {
            Layout.fillWidth: true
            Layout.columnSpan: root.compact ? 1 : 2
            Layout.preferredHeight: 43
            color: root.pageColor
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 15
                anchors.rightMargin: 15
                spacing: 8
                Label {
                    text: "lookout settings"
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                }
            }
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: root.edge }
        }
        Rectangle {
            Layout.fillWidth: root.compact
            Layout.fillHeight: !root.compact
            Layout.preferredWidth: root.compact ? 0 : 178
            Layout.preferredHeight: root.compact ? 48 : 0
            color: root.chrome.header
            Rectangle {
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                width: root.compact ? parent.width : 1
                height: root.compact ? 1 : parent.height
                color: root.edge
            }
            GridLayout {
                objectName: root.compact ? "compactNavigation" : "sidebarNavigation"
                columns: root.compact ? root.destinations.length : 1
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: root.compact ? 6 : 12
                rowSpacing: 5
                columnSpacing: 2
                Repeater {
                    model: root.destinations
                    delegate: ChromeButton {
                        id: destination
                        required property var modelData
                        objectName: "settingsNav_" + modelData.label
                        Layout.preferredHeight: 35
                        Layout.minimumWidth: 0
                        Layout.fillWidth: true
                        leftPadding: root.compact ? 3 : 13
                        rightPadding: leftPadding
                        text: modelData.label
                        Accessible.name: text
                        Accessible.selected: highlighted
                        highlighted: modelData.pages.includes(root.page)
                        background: Rectangle {
                            radius: 6
                            color: destination.highlighted ? root.chrome.selected :
                                destination.hovered ? root.chrome.surface : "transparent"
                            border.width: destination.visualFocus ? 2 : 0
                            border.color: root.chrome.focus
                        }
                        contentItem: RowLayout {
                            spacing: root.compact ? 4 : 7
                            Glyph {
                                role: Icons.pages[destination.modelData.pages[0]]
                                ink: destination.highlighted ? root.accent : root.muted
                                dark: root.chrome.dark
                                Layout.preferredWidth: root.compact ? 13 : 16
                                Layout.preferredHeight: Layout.preferredWidth
                            }
                            Text {
                                text: destination.text
                                color: destination.highlighted ? root.ink : root.muted
                                Layout.fillWidth: true
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                                font.family: "Segoe UI"
                                font.pixelSize: root.compact ? 12 : 13
                                font.weight: destination.highlighted ? Font.DemiBold : Font.Normal
                            }
                        }
                        onClicked: root.openPage(modelData.pages[0])
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: root.compact ? 18 : 30
                Layout.rightMargin: Layout.leftMargin
                Layout.topMargin: 21
                Layout.bottomMargin: 8
                text: root.destination.label
                font.pixelSize: 25
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
            }
            Flow {
                visible: root.pageTabs.length > 0
                objectName: "panelSectionTabs"
                Layout.fillWidth: true
                Layout.leftMargin: root.compact ? 18 : 30
                Layout.rightMargin: Layout.leftMargin
                spacing: 8
                Repeater {
                    model: root.pageTabs
                    delegate: ChromeButton {
                        required property var modelData
                        objectName: modelData.tab === undefined ? "settingsTab_" + modelData.page : "panelSection_" + modelData.tab
                        text: modelData.label
                        flat: true
                        highlighted: modelData.tab === undefined ? root.page === modelData.page : root.panelTab === modelData.tab
                        Accessible.selected: highlighted
                        background: Rectangle {
                            radius: 5
                            color: parent.hovered ? root.chrome.hover : "transparent"
                            border.width: parent.visualFocus ? 2 : 0
                            border.color: root.chrome.focus
                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: 2
                                radius: 1
                                color: root.accent
                                visible: parent.parent.highlighted
                            }
                        }
                        onClicked: modelData.tab === undefined ? root.openPage(modelData.page) : root.openPanelTab(modelData.tab)
                    }
                }
            }
            Rectangle {
                visible: root.pageTabs.length > 0
                Layout.fillWidth: true
                Layout.leftMargin: root.compact ? 18 : 30
                Layout.rightMargin: Layout.leftMargin
                Layout.preferredHeight: 1
                color: root.edge
            }
            ScrollView {
                id: scroll
                objectName: "settingsScroll"
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: availableWidth
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                ColumnLayout {
                    id: pageBody
                    width: Math.max(1, Math.min(scroll.availableWidth - x * 2, root.page === Settings.ShortcutsPage ? 850 : Infinity))
                    x: root.compact ? 18 : 30
                    spacing: 14
                    Item { Layout.preferredHeight: 6 }
                    RowLayout {
                        visible: root.sections.length > 0
                        Layout.fillWidth: true
                        spacing: root.compact ? 16 : 28
                        Repeater {
                            id: groupColumns
                            model: root.columnCount
                            delegate: ColumnLayout {
                                id: groupColumn
                                required property int index
                                property alias items: sectionsList
                                readonly property var groups: root.columnSections(index)
                                Layout.fillWidth: true
                                Layout.preferredWidth: root.focusedPanels ? (root.panelTab === 2 ? (index === 0 ? 1.4 : 1) :
                                    root.panelTab === 0 ? (index === 0 ? 1 : 1.35) : 1) : 1
                                Layout.alignment: Qt.AlignTop
                                spacing: 22
                                Repeater {
                                    id: sectionsList
                                    // Keep focused editors alive while settings values change.
                                    model: groupColumn.groups.length
                                    delegate: Rectangle {
                                        id: sectionCard
                                        required property int index
                                        readonly property var section: groupColumn.groups[index] || {title:"",fields:[]}
                                        Layout.fillWidth: true
                                        implicitHeight: section.preview ? appearancePreview.implicitHeight :
                                            rows.implicitHeight + (section.panelOrder ? panelOrderEditor.implicitHeight + 8 : 0)
                                        color: "transparent"
                                        ColumnLayout {
                                            id: rows
                                            visible: !sectionCard.section.preview
                                            width: parent.width
                                            height: implicitHeight
                                            spacing: 0
                                            RowLayout {
                                                visible: !!sectionCard.section.title
                                                Layout.bottomMargin: 5
                                                spacing: 7
                                                Glyph {
                                                    role: Icons.sections[sectionCard.section.title] || ""
                                                    Layout.preferredWidth: 16
                                                    Layout.preferredHeight: 16
                                                    dark: root.chrome.dark
                                                    ink: root.accent
                                                }
                                                Label {
                                                    text: sectionCard.section.title
                                                    font.pixelSize: 17
                                                    font.weight: Font.DemiBold
                                                    Accessible.role: Accessible.Heading
                                                }
                                            }
                                            Rectangle {
                                                Layout.fillWidth: true
                                                Layout.preferredHeight: 1
                                                color: root.edge
                                                visible: !!sectionCard.section.title
                                            }
                                            Repeater {
                                                model: sectionCard.section.fields.length
                                                delegate: SettingsField {
                                                    required property int index
                                                    Layout.fillWidth: true
                                                    spec: sectionCard.section.fields[index] || {kind:"note"}
                                                    objectName: "setting_" + (spec.key || spec.index)
                                                    visible: !spec.hidden
                                                    values: root.values
                                                    state: root.state
                                                    api: root.controller
                                                }
                                            }
                                            Loader {
                                                active: !!sectionCard.section.presets
                                                visible: active
                                                Layout.fillWidth: true
                                                sourceComponent: ColumnLayout {
                                                    RowLayout {
                                                        Layout.fillWidth: true
                                                        ChromeCombo {
                                                            id: savedLayout
                                                            Layout.fillWidth: true
                                                            model: root.state.presets || []
                                                            Accessible.name: "Saved layouts"
                                                        }
                                                        ChromeButton {
                                                            text: "Load"
                                                            glyph: "update"
                                                            enabled: savedLayout.currentIndex >= 0
                                                            onClicked: controller.setting("loadPreset", savedLayout.currentText)
                                                        }
                                                        ChromeButton {
                                                            text: "Delete"
                                                            glyph: "trash"
                                                            enabled: savedLayout.currentIndex >= 0
                                                            onClicked: {
                                                                confirmDelete.preset = savedLayout.currentText;
                                                                confirmDelete.open();
                                                            }
                                                        }
                                                    }
                                                    RowLayout {
                                                        Layout.fillWidth: true
                                                        ChromeInput {
                                                            id: presetName
                                                            Layout.fillWidth: true
                                                            placeholderText: "Layout name"
                                                            Accessible.name: "New layout name"
                                                            maximumLength: 64
                                                            readonly property bool duplicate: (root.state.presets || []).includes(text.trim())
                                                        }
                                                        ChromeButton {
                                                            text: "Save layout"
                                                            glyph: "plus"
                                                            primary: true
                                                            enabled: presetName.text.trim().length > 0 && !presetName.duplicate
                                                            onClicked: {
                                                                controller.setting("savePreset",presetName.text.trim());
                                                                presetName.clear();
                                                            }
                                                        }
                                                    }
                                                    Label {
                                                        Layout.fillWidth: true
                                                        color: root.muted
                                                        wrapMode: Text.WordWrap
                                                        text: presetName.duplicate ? "A layout with this name already exists." :
                                                            "Saved layouts include panel order, positions, and scale."
                                                    }
                                                    Dialog {
                                                        id: confirmDelete
                                                        property string preset
                                                        title: "Delete saved layout?"
                                                        modal: true
                                                        width: 320
                                                        padding: 14
                                                        background: Rectangle {
                                                            color: root.pageColor
                                                            border.color: root.chrome.edge
                                                            radius: 8
                                                        }
                                                        header: Label {
                                                            text: confirmDelete.title
                                                            padding: 14
                                                            font.pixelSize: 15
                                                            font.weight: Font.DemiBold
                                                        }
                                                        contentItem: Label {
                                                            text: "Delete “" + confirmDelete.preset + "”?"
                                                            wrapMode: Text.Wrap
                                                        }
                                                        footer: DialogButtonBox {
                                                            background: null
                                                            padding: 12
                                                            ChromeButton {
                                                                text: "Cancel"
                                                                glyph: "stop"
                                                                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                                                            }
                                                            ChromeButton {
                                                                text: "Delete"
                                                                glyph: "trash"
                                                                destructive: true
                                                                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                                                            }
                                                        }
                                                        onAccepted: controller.setting("removePreset", preset)
                                                    }
                                                }
                                            }
                                        }
                                        Loader {
                                            id: appearancePreview
                                            active: !!sectionCard.section.preview
                                            width: parent.width
                                            sourceComponent: PanelSettingsPreview {
                                                values: root.values
                                                maximumCardWidth: root.compact && root.values.thumbnail ? 250 : 318
                                                panelPalette: root.state.panelPalette || ({})
                                                chrome: root.chrome
                                                dark: root.chrome.dark
                                            }
                                        }
                                        Loader {
                                            id: panelOrderEditor
                                            y: rows.height + 8
                                            active: !!sectionCard.section.panelOrder
                                            width: parent.width
                                            sourceComponent: DockSettings {
                                                panelEditor: true
                                                canUndo: !!root.state.canUndoPanelOrder
                                                controller: root.controller
                                                options: root.state.panelOptions || []
                                                order: root.state.panelOrder || []
                                                showLabels: false
                                                surface: root.surface
                                                edge: root.edge
                                                ink: root.ink
                                                chrome: root.chrome
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    Loader {
                        active: root.page === Settings.DockPage
                        visible: active
                        Layout.fillWidth: true
                        sourceComponent: DockSettings {
                            controller: root.controller
                            options: root.state.dockOptions || []
                            order: root.state.dockOrder || []
                            buttonOrder: root.state.dockButtonOrder || order
                            showLabels: !!root.state.dockLabels
                            wide: root.width >= 960
                            surface: root.surface
                            edge: root.edge
                            ink: root.ink
                            chrome: root.chrome
                        }
                    }
                    Loader {
                        active: root.page === Settings.AboutPage
                        visible: active
                        Layout.fillWidth: true
                        sourceComponent: UpdateSettings {
                            updater: root.controller.updater
                            currentVersion: root.state.version || ""
                            currentNotes: root.controller.releaseNotes
                            nightBrand: !!root.state.logoDark
                            twoColumns: root.width >= 960
                        }
                    }
                    Item { Layout.preferredHeight: 16 }
                }
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.columnSpan: root.compact ? 1 : 2
            Layout.preferredHeight: 30
            color: root.pageColor
            Rectangle { width: parent.width; height: 1; color: root.edge }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 15
                anchors.rightMargin: 15
                visible: !!root.state.overlayStatus
                spacing: 6
                Glyph {
                    role: "info"
                    ink: root.muted
                    dark: root.chrome.dark
                    Layout.preferredWidth: 13
                    Layout.preferredHeight: 13
                }
                Label {
                    Layout.fillWidth: true
                    text: root.state.overlayStatus || ""
                    color: root.muted
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
            }
        }
    }
}
