import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Control {
    id: root
    required property var controller
    readonly property var state: controller.settings
    readonly property var values: state.values || ({})
    readonly property var theme: state.palette || ({})
    readonly property color ink: state.dark ? "#f1f3f7" : "#20242a"
    readonly property color muted: state.dark ? "#b0b8c6" : "#515a67"
    readonly property color edge: state.dark ? "#474f5b" : "#cbd1da"
    readonly property color pageColor: theme.background || "#24272d"
    readonly property color surface: Qt.tint(pageColor, state.dark ? "#08ffffff" : "#08000000")
    readonly property color accent: theme.accent || "#2d63ab"
    enum Page { OverlayPage, PanelsPage, PlacementPage, AlertsPage, ShortcutsPage, DockPage, AboutPage }
    property int page: Settings.OverlayPage
    readonly property bool compact: width < 760
    readonly property bool widePage: page === Settings.OverlayPage || page === Settings.PanelsPage ||
                                     page === Settings.PlacementPage || page === Settings.AlertsPage
    readonly property int columnCount: page === Settings.PanelsPage && width >= 1280 ? 3 :
                                       widePage && width >= 960 ? 2 : 1
    readonly property var sections: groups()
    implicitWidth: 1440
    implicitHeight: Math.ceil(compact ? 58 + heading.implicitHeight + 34 + pageBody.implicitHeight :
        Math.max(sidebar.implicitHeight + 24, heading.implicitHeight + 34 + pageBody.implicitHeight))
    readonly property var navigation: ["Overlay", "Panels", "Placement", "Alerts", "Shortcuts", "Dock", "About"]
    readonly property var visibilityOptions: ["On", "Active", "Off"]
    palette.window: pageColor
    palette.base: pageColor
    palette.button: surface
    palette.windowText: ink
    palette.buttonText: ink
    palette.text: ink
    palette.highlight: accent
    palette.highlightedText: contrastInk(accent)
    background: Rectangle { color: root.pageColor }
    Accessible.name: "lookout settings"

    function contrastInk(color) {
        function linear(value) { return value <= 0.04045 ? value / 12.92 : Math.pow((value + 0.055) / 1.055, 2.4); }
        return 0.2126*linear(color.r) + 0.7152*linear(color.g) + 0.0722*linear(color.b) > 0.179 ? "#000000" : "#ffffff";
    }
    function openPage(index) {
        controller.captureShortcut(-1);
        root.page = index;
        scroll.contentItem.contentY = 0;
    }
    function toggle(key,label,note,disabled) { return {kind:"toggle",key:key,label:label,note:note,disabled:disabled}; }
    function metric(key,label,icon) { return {kind:"toggle",key:key,label:label,icon:icon}; }
    function statLabel(id) { return (state.statLabels || {})[id] || ""; }
    function metricRow(id, label, icon, graph) {
        return {kind:"metricRow", key:"metric/"+id, label:label, icon:icon || id,
                toggleKey:id === "bitrate" ? "showBitrate" : "iconVisible/"+id,
                graphKey:graph ? "graph/"+id : ""};
    }
    function alert(id,label,note) {
        return {kind:"preview",key:"alert"+id,label:label,note:note,value:id};
    }
    function choice(key,label,options,ids,disabled) { return {kind:"choice",key:key,label:label,options:options,ids:ids,disabled:disabled}; }
    function number(key,label,min,max,factor,disabled) { return {kind:"number",key:key,label:label,min:min,max:max,factor:factor,disabled:disabled}; }
    function action(key,label,button,value,disabled) { return {kind:"action",key:key,label:label,button:button,value:value,disabled:disabled}; }
    function group(title,fields) { return {title:title,fields:fields}; }
    function columnSections(column) {
        if (columnCount === 1)
            return sections;
        if (page === Settings.PanelsPage) {
            if (columnCount === 3)
                return column === 0 ? sections.slice(0,1) : column === 1 ? sections.slice(1,4) : sections.slice(4);
            return column === 0 ? [sections[0],sections[4]] : sections.slice(1,4);
        }
        if (page === Settings.AlertsPage)
            return column === 0 ? sections.slice(0,3) : sections.slice(3);
        return column === 0 ? sections.slice(0,2) : sections.slice(2);
    }
    function groups() {
        const v=values;
        switch(page) {
        case Settings.OverlayPage: return [
            group("Visibility", [
                Object.assign(choice("panelMode","Show panels",["Only for alerts","Always","Off"]),
                    {note:"Off also turns off alerts."}),
                {kind:"status", label:state.overlayStatus || "Overlay status unavailable"},
                toggle("hideOnHover","Fade hovered panel",
                    "Desktop only. Fullscreen apps and placement editing keep panels visible.")]),
            group("Capture privacy",[
                toggle("showInCaptures","Include in recordings and streams"),
                {kind:"status",label:state.captureStatus || "Private by default"},
                {kind:"link",key:"hiddenPanelsHelp",label:"Troubleshoot hidden panels",activate:() => root.openPage(Settings.AboutPage)}]),
            group("Transitions", [
                Object.assign(choice("panelTransition","Show and hide",["Instant","Fade","Flash","Slide","Blur","Fall"],
                       ["instant","fade","flash","slide","blur","fall"],state.transitionPreview),
                       {transitionPreview:true})])];
        case Settings.PanelsPage: return [
            group("Metrics", [
                toggle("textStats","Show text stats"),
                Object.assign(choice("iconVisibility","Icons",visibilityOptions),
                    {note:"Active follows running OBS outputs."}),
                Object.assign(choice("graphVisibility","Show graphs",visibilityOptions),
                    {note:"Active follows related OBS outputs."}),
                {kind:"status",key:"metricsPaused",hidden:v.iconVisibility !== 2 && v.graphVisibility !== 2,
                 label:v.iconVisibility === 2 && v.graphVisibility === 2 ? "Icons and graphs paused" :
                     v.iconVisibility === 2 ? "Icons paused" : "Graphs paused",
                 note:"Individual selections are saved."},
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
                toggle("thumbnail","Show thumbnail"),
                choice("thumbnailPosition","Thumbnail placement",
                       ["Above metrics","Below metrics","Left of metrics","Right of metrics"].concat(
                           state.panelOrderCustomized ? ["In panel order"] : []),
                       null,v.independentCards && !v.iconStrip),
                {kind:"toggle",key:"showAlertIcon",label:"Show alert symbol on thumbnail",
                 disabled:!v.thumbnail,thumbnailPreview:true}]),
            group("Panel appearance", [
                choice("panelDesign","Colors",["Follow OBS","Violet","lookout","Teal","Amber"],["obs","layered","minimal","studio","signal"]),
                {kind:"choice",key:"logoTheme",label:"Theme",options:["System","Light","Dark"],
                 disabled:v.panelDesign === "obs",
                 displayText:v.panelDesign === "obs" ? ((state.dark ? "Dark" : "Light") + " (from OBS)") : undefined,
                 note:v.panelDesign === "obs" ? "Following OBS (" + (state.dark ? "Dark" : "Light") +
                     "). Choose another Colors preset to change appearance." : ""},
                number("backgroundOpacity","Card opacity (%)",0,100),
                number("blurAmount","Blur amount (%)",0,100)]),
            group("Chart appearance and history", [
                choice("chartLines","Chart line design",["Line","Filled area","Stepped","Line with grid"],["line","area","stepped","grid"]),
                choice("chartDetail","Chart detail",["Full info","Minimal"]),
                choice("graphWindow","Chart time range",["30 seconds","1 minute","5 minutes","15 minutes"],[30,60,300,900]),
                action("clearHistory","Discard samples collected this session","Clear history")]),
            {title:"",fields:[],panelOrder:true}];
        case Settings.PlacementPage: return [
                group("Position", [
                    {kind:"status",key:"placementEditing",label:"Editing panel placement",hidden:!state.editing,
                     note:"Drag a card to move it, or pull its corner grip to resize it."},
                    {kind:"command",key:"edit",label:state.editing ? "Done editing" : "Edit panel placement",
                     value:!state.editing,primary:!!state.editing},
                    choice("monitor","Display",state.monitors || []),
                    choice("corner","Anchor corner",["Top left","Top right","Bottom left","Bottom right"]),
                    toggle("independentCards","Move cards individually","",v.iconStrip),
                    action("resetPosition","Returns cards to the selected anchor.","Reset to anchor")]),
                group("Scale",[
                    {kind:"sizes",key:"panelScale",options:["Small","Normal","Large","Extra large","Custom"]},
                    Object.assign(number("customSizePercent","Custom scale (%)",45,300),
                        {dimWhenUnfocused:v.panelScale !== 4})]),
                group("Precision Placement",[
                number("offsetX","Horizontal inset (px)",0,10000),number("offsetY","Vertical inset (px)",0,10000),
                number("panelWidth","Metrics column width (px)",128,960),
                Object.assign(number("thumbnailWidth","Thumbnail width (px)",80,800),
                    {note:"Used when shown alone, with icons only, or with independent cards."}),
                number("cardSpacing","Card spacing (px)",0,64),number("snapDistance","Snap distance (px)",0,64),
                toggle("snapCards","Snap to other cards"),toggle("snapScreen","Snap to display edges")]),
                {title:"Saved layouts",fields:[],presets:true}];
        case Settings.AlertsPage: return [
            group("Alert preview",[
                {kind:"status",key:"previewStatus",label:state.hasPreview ? "Preview playing" : "No preview playing",
                 note:state.hasPreview ? (state.alertPreviewTitle || "Glow preview") + " · Live alerts are unchanged." :
                     "Use Preview beside an alert to see how it looks."},
                {kind:"previewActions",key:"previewActions"}]),
            group("Recording drive",[
                toggle("storage","Storage alerts","Monitors the drive OBS uses for recordings and warns if it becomes unavailable."),
                number("storageWarningPercent","Warn at free space (%)",1,99,1,!v.storage),
                alert(0,"Low free space","Shows when free space reaches the warning percentage."),
                alert(5,"Disk full","Shows when no space is available to OBS.")]),
            group("Automatic alerts",[
                Object.assign(toggle("encoder","Encoding lag","Warns when OBS skips frames due to encoding lag."),
                    {value:2,alertPreview:true}),
                Object.assign(toggle("network","Stream connection","Reports dropped frames, disconnects, reconnections, and stream errors."),
                    {value:4,alertPreview:true}),
                toggle("lifecycle","Reveal panels on start or stop",
                    "Applies to recording, streaming, virtual camera, and replay buffer."),
                {kind:"note",note:"Problem alerts clear when the issue resolves. Reconnection and output notices disappear automatically."}]),
            group("Glow settings",[
                toggle("glowEnabled","Pulse around the affected card",
                    v.glowEnabled ? "" : "Glow is off. Your appearance settings are saved."),
                {kind:"color",key:"glowWarningColor",label:"Low-storage warning color",disabled:!v.glowEnabled},
                {kind:"color",key:"glowCriticalColor",label:"Critical alert color",disabled:!v.glowEnabled},
                number("glowIntensity","Intensity (%)",0,200,1,!v.glowEnabled),
                number("glowSpread","Spread (px)",4,64,1,!v.glowEnabled),
                number("glowSpeed","Pulse speed (×)",0.25,2,100,!v.glowEnabled),
                {kind:"glowPreview",key:"previewGlow",label:"Preview glow"}])];
        case Settings.ShortcutsPage: return [group("OBS global shortcuts",
            [{kind:"note",note:"Changes apply immediately. Shortcuts work while OBS is in the background."},
             {kind:"status",key:"shortcutStatus",label:state.shortcutError || "Listening for a shortcut",
              note:controller.shortcutIndex >= 0 ? "Press a key combination, or press Esc to cancel." : "",
              hidden:controller.shortcutIndex < 0 && !state.shortcutError}].concat(
            ["Show panels","Hide panels until an alert","Disable panels and alerts","Toggle thumbnail",
             "Toggle text stats","Toggle capture visibility","Cycle anchor corners","Cycle saved positions"]
            .map((label,index) => ({kind:"shortcut",label:label,index:index}))))];
        default: return [];
        }
    }

    contentItem: GridLayout {
        columns: root.compact ? 1 : 2
        rowSpacing: 0
        columnSpacing: 0
        Rectangle {
            Layout.fillWidth: root.compact
            Layout.fillHeight: !root.compact
            Layout.preferredWidth: root.compact ? 0 : 176
            Layout.preferredHeight: root.compact ? sidebar.implicitHeight + 16 : -1
            color: root.surface
            GridLayout {
                id: sidebar
                anchors.fill: parent
                anchors.margins: root.compact ? 8 : 12
                columns: root.compact ? 2 : 1
                rowSpacing: 5
                columnSpacing: 8
                GridLayout {
                    columns: root.compact ? 2 : 1
                    Layout.bottomMargin: root.compact ? 0 : 14
                    Layout.alignment: root.compact ? Qt.AlignVCenter : Qt.AlignHCenter
                    rowSpacing: 2
                    columnSpacing: 4
                    BrandMark {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: root.compact ? 28 : 78
                        Layout.preferredHeight: Layout.preferredWidth
                        night: !!root.state.logoDark
                        play: !!root.state.version && root.Window.window !== null && root.Window.window.visible
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: "lookout"
                        font.family: "Georgia"
                        font.pixelSize: root.compact ? 22 : 38
                        color: root.state.dark ? "#fff0cf" : "#102e55"
                    }
                }
                GridLayout {
                    objectName: root.compact ? "compactNavigation" : "sidebarNavigation"
                    columns: root.compact ? root.navigation.length : 1
                    columnSpacing: 2
                    rowSpacing: 5
                    Layout.fillWidth: true
                    Repeater {
                    model: root.navigation
                    delegate: Button {
                        id: destination
                        required property int index
                        required property string modelData
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.preferredHeight: root.compact ? 31 : 37
                        leftPadding: root.compact ? 4 : 10
                        rightPadding: leftPadding
                        text: modelData
                        highlighted: root.page === index
                        background: Rectangle {
                            radius: 6
                            color: destination.highlighted ? root.palette.highlight :
                                destination.hovered ? root.pageColor : "transparent"
                            border.width: destination.visualFocus ? 1 : 0
                            border.color: root.palette.highlight
                        }
                        contentItem: RowLayout {
                            spacing: 8
                            Glyph {
                                visible: !root.compact
                                Layout.preferredWidth: 15
                                Layout.preferredHeight: 15
                                sourceSize: Qt.size(45, 45)
                                role: ["show","layout","reset-position","alerts","hotkeys","stats","about"][destination.index]
                                ink: destination.highlighted ? root.palette.highlightedText : root.ink
                                dark: !!root.state.dark
                            }
                            Label {
                                Layout.fillWidth: true
                                text: destination.text
                                color: destination.highlighted ? root.palette.highlightedText : root.ink
                                horizontalAlignment: root.compact ? Text.AlignHCenter : Text.AlignLeft
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                                font.pixelSize: root.compact ? 11 : 13
                                font.weight: destination.highlighted ? Font.DemiBold : Font.Normal
                            }
                        }
                        onClicked: root.openPage(index)
                    }
                    }
                }
                Item { visible: !root.compact; Layout.fillHeight: true }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0
            Label {
                id: heading
                Layout.topMargin: root.compact ? 14 : 22
                Layout.leftMargin: root.compact ? 14 : 24
                Layout.bottomMargin: root.compact ? 12 : 17
                text: root.navigation[root.page]
                font.pixelSize: 24
                font.bold: true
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
                    x: root.compact ? 14 : 24
                    spacing: 14
                    RowLayout {
                        visible: root.sections.length > 0
                        Layout.fillWidth: true
                        spacing: 12
                        Repeater {
                            model: root.columnCount
                            delegate: ColumnLayout {
                                id: groupColumn
                                required property int index
                                readonly property var groups: root.columnSections(index)
                                Layout.fillWidth: true
                                Layout.preferredWidth: root.columnCount === 3 ? [1.45,0.96,0.72][index] : 1
                                Layout.alignment: Qt.AlignTop
                                spacing: 12
                                Repeater {
                                    // Keep focused editors alive while settings values change.
                                    model: groupColumn.groups.length
                                    delegate: Rectangle {
                                        id: sectionCard
                                        required property int index
                                        readonly property var section: groupColumn.groups[index]
                                        Layout.fillWidth: true
                                        implicitHeight: section.panelOrder ? panelOrderEditor.implicitHeight : rows.implicitHeight + 28
                                        radius: 10
                                        color: section.panelOrder ? "transparent" : root.surface
                                        border.width: section.panelOrder ? 0 : 1
                                        border.color: root.edge
                                        ColumnLayout {
                                            id: rows
                                            visible: !sectionCard.section.panelOrder
                                            anchors.fill: parent
                                            anchors.margins: 14
                                            spacing: 5
                                            Label {
                                                text: sectionCard.section.title
                                                visible: text.length > 0
                                                font.bold: true
                                                Layout.bottomMargin: 4
                                            }
                                            Repeater {
                                                model: sectionCard.section.fields.length
                                                delegate: SettingsField {
                                                    required property int index
                                                    Layout.fillWidth: true
                                                    spec: sectionCard.section.fields[index]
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
                                                        ComboBox {
                                                            id: savedLayout
                                                            Layout.fillWidth: true
                                                            model: root.state.presets || []
                                                            Accessible.name: "Saved layouts"
                                                        }
                                                        Button {
                                                            text: "Load"
                                                            enabled: savedLayout.currentIndex >= 0
                                                            onClicked: controller.setting("loadPreset", savedLayout.currentText)
                                                        }
                                                        Button {
                                                            text: "Delete"
                                                            enabled: savedLayout.currentIndex >= 0
                                                            onClicked: {
                                                                confirmDelete.preset = savedLayout.currentText;
                                                                confirmDelete.open();
                                                            }
                                                        }
                                                    }
                                                    RowLayout {
                                                        Layout.fillWidth: true
                                                        TextField {
                                                            id: presetName
                                                            Layout.fillWidth: true
                                                            placeholderText: "Layout name"
                                                            Accessible.name: "New layout name"
                                                            maximumLength: 64
                                                            readonly property bool duplicate: (root.state.presets || []).includes(text.trim())
                                                        }
                                                        Button {
                                                            text: "Save as new"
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
                                                        standardButtons: Dialog.Yes | Dialog.Cancel
                                                        contentItem: Label { text: "Delete “" + confirmDelete.preset + "”?" }
                                                        onAccepted: controller.setting("removePreset", preset)
                                                    }
                                                }
                                            }
                                        }
                                        Loader {
                                            id: panelOrderEditor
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
                                                dark: !!root.state.dark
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
                            dark: !!root.state.dark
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
                            twoColumns: root.width >= 960
                        }
                    }
                    Item { Layout.preferredHeight: 16 }
                }
            }
        }
    }
}
