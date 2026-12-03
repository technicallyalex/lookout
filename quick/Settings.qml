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
    enum Page { OverlayPage, PanelsPage, PlacementPage, AlertsPage, ShortcutsPage, DockPage, AboutPage }
    property int page: Settings.OverlayPage
    readonly property bool widePage: page === Settings.OverlayPage || page === Settings.PanelsPage ||
                                     page === Settings.PlacementPage || page === Settings.AlertsPage
    readonly property int sectionSplit: page === Settings.OverlayPage ? 1 : page === Settings.PanelsPage ? 3 : 2
    readonly property int columnCount: page === Settings.PanelsPage && width >= 1280 ? 3 :
                                       widePage && width >= 960 ? 2 : 1
    readonly property var sections: groups()
    implicitWidth: 1440
    implicitHeight: Math.ceil(Math.max(sidebar.implicitHeight + 24, heading.implicitHeight + 34 + pageBody.implicitHeight))
    readonly property var navigation: ["Overlay", "Panels", "Placement", "Alerts", "Shortcuts", "Dock", "About"]
    readonly property var visibilityOptions: ["On", "Active", "Off"]
    palette.window: pageColor
    palette.base: pageColor
    palette.button: surface
    palette.windowText: ink
    palette.buttonText: ink
    palette.text: ink
    palette.highlight: theme.accent || "#528be5"
    palette.highlightedText: "white"
    background: Rectangle { color: root.pageColor }
    Accessible.name: "lookout settings"

    function toggle(key,label,note,disabled) { return {kind:"toggle",key:key,label:label,note:note,disabled:disabled}; }
    function metric(key,label,icon) { return {kind:"toggle",key:key,label:label,icon:icon}; }
    function statLabel(id) { return (state.statLabels || {})[id] || ""; }
    function stat(id,icon,key) { return metric(key || "iconVisible/"+id,statLabel(id) + " icon",icon || id); }
    function alert(id,label,note) {
        return {kind:"preview",key:"alert"+id,label:label,note:note,value:id};
    }
    function choice(key,label,options,ids,disabled) { return {kind:"choice",key:key,label:label,options:options,ids:ids,disabled:disabled}; }
    function graph(id) {
        const field=choice("graph/"+id,statLabel(id) + " graph",["Off","Mini","Full"]);
        field.icon=id === "bitrate" ? "graphs" : id;
        return field;
    }
    function number(key,label,min,max,factor,disabled) { return {kind:"number",key:key,label:label,min:min,max:max,factor:factor,disabled:disabled}; }
    function action(key,label,button,value,disabled) { return {kind:"action",key:key,label:label,button:button,value:value,disabled:disabled}; }
    function group(title,fields) { return {title:title,fields:fields}; }
    function columnSections(column) {
        if (columnCount === 1)
            return sections;
        if (columnCount === 3)
            return sections.slice(column * 2, column * 2 + 2);
        return column === 0 ? sections.slice(0, sectionSplit) : sections.slice(sectionSplit);
    }
    function groups() {
        const v=values;
        switch(page) {
        case Settings.OverlayPage: return [
            group("Visibility", [
                choice("panelMode","Show panels",["Only for alerts","Always","Off"]),
                toggle("hideOnHover","Fade hovered panel",
                    "Desktop only. Keeps panels visible in fullscreen apps, with a hidden cursor, or while editing placement."),
                toggle("showInCaptures","Include in recordings and streams",state.captureStatus || "Private by default")]),
            group("Transitions", [
                Object.assign(choice("panelTransition","Show and hide",["Instant","Fade","Flash","Slide","Blur","Fall"],
                       ["instant","fade","flash","slide","blur","fall"],state.transitionPreview),
                       {transitionPreview:true})])];
        case Settings.PanelsPage: return [
            group("Thumbnail", [
                toggle("thumbnail","Show thumbnail"),
                choice("thumbnailPosition","Thumbnail placement",
                       ["Above metrics","Below metrics","Left of metrics","Right of metrics"].concat(
                           state.panelOrderCustomized ? ["In panel order"] : []),
                       null,v.independentCards && !v.iconStrip),
                {kind:"toggle",key:"showAlertIcon",label:"Show alert symbol on thumbnail",
                 disabled:!v.thumbnail,thumbnailPreview:true}]),
            group("Stats and icons", [
                toggle("textStats","Show text stats"),
                Object.assign(choice("iconVisibility","Icons",visibilityOptions),
                    {note:"Active shows icons for running OBS outputs and their related metrics."}),
                stat("recording"),stat("streaming"),stat("camera","virtual-camera")]),
            group("Panel appearance", [
                choice("panelDesign","Colors",["Follow OBS","Violet","lookout","Teal","Amber"],["obs","layered","minimal","studio","signal"]),
                {kind:"choice",key:"logoTheme",label:"Appearance",options:["System","Light","Dark"],
                 disabled:v.panelDesign === "obs",
                 note:v.panelDesign === "obs" ? "Following OBS (" + (state.dark ? "Dark" : "Light") +
                     "). Choose another Colors preset to change appearance." : ""},
                number("backgroundOpacity","Card opacity (%)",0,100),
                number("blurAmount","Blur amount (%)",0,100)]),
            group("Graphs", [
                Object.assign(choice("graphVisibility","Show graphs",visibilityOptions),
                    {note:"Active shows selected graphs while their related OBS output is running."}),
                choice("chartLines","Chart line design",["Line","Filled area","Stepped","Line with grid"],["line","area","stepped","grid"]),
                choice("chartDetail","Chart detail",["Full info","Minimal"])]),
            group("Metric icons and graphs", [
                stat("replay"),graph("replay"),
                stat("storage"),graph("storage"),
                stat("encoder"),graph("encoder"),
                stat("network"),graph("network"),
                stat("bitrate","graphs","showBitrate"),graph("bitrate"),
                stat("cpu"),graph("cpu"),
                stat("memory"),graph("memory"),
                stat("disk-time"),graph("disk-time")]),
            group("History", [
                choice("graphWindow","Chart time range",["30 seconds","1 minute","5 minutes","15 minutes"],[30,60,300,900]),
                action("clearHistory","Discard samples collected this session","Clear history")]),
            {title:"",fields:[],panelOrder:true}];
        case Settings.PlacementPage: return [
                group("Position", [
                    {kind:"toggle",key:"edit",stateKey:"editing",label:"Edit panel placement",
                     note:state.editing ? "Drag a card to move it or pull its corner grip to resize it." : "" },
                    choice("monitor","Display",state.monitors || []),
                    choice("corner","Anchor corner",["Top left","Top right","Bottom left","Bottom right"]),
                    toggle("independentCards","Move cards individually","",v.iconStrip),
                    {kind:"command",key:"resetPosition",label:"Reset position",alignRight:true}]),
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
                toggle("snapCards","Snap to other cards"),toggle("snapScreen","Snap to display edges")])];
        case Settings.AlertsPage: return [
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
                {kind:"note",note:"Problem alerts clear when the issue resolves. Reconnection and output notices disappear automatically."},
                {kind:"command",key:"dismiss",label:"Dismiss alerts",alignRight:true,disabled:!state.hasAlerts},
                {kind:"command",key:"stopPreview",label:"Stop preview",alignRight:true,disabled:!state.hasPreview}]),
            group("Glow Settings",[
                toggle("glowEnabled","Pulse around the affected card"),
                {kind:"color",key:"glowWarningColor",label:"Low-storage warning color"},
                {kind:"color",key:"glowCriticalColor",label:"Critical alert color"},
                number("glowIntensity","Intensity (%)",0,200),number("glowSpread","Spread (px)",4,64),
                number("glowSpeed","Pulse speed (×)",0.25,2,100),
                {kind:"glowPreview",key:"previewGlow",label:"Preview glow"}])];
        case Settings.ShortcutsPage: return [group("OBS global shortcuts",
            ["Show panels","Hide panels until an alert","Disable panels and alerts","Toggle thumbnail",
             "Toggle Stats","Toggle capture visibility","Cycle anchor corners","Cycle saved positions"]
            .map((label,index) => ({kind:"shortcut",label:label,index:index})))];
        default: return [];
        }
    }

    contentItem: RowLayout {
        spacing: 0
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: root.width < 650 ? 154 : 184
            color: root.surface
            ColumnLayout {
                id: sidebar
                anchors.fill: parent
                anchors.margins: 12
                spacing: 5
                ColumnLayout {
                    Layout.bottomMargin: 14
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 2
                    BrandMark {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: root.width < 650 ? 74 : 82
                        Layout.preferredHeight: Layout.preferredWidth
                        night: !!root.state.logoDark
                        play: !!root.state.version && root.Window.window !== null && root.Window.window.visible
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: "lookout"
                        font.family: "Georgia"
                        font.pixelSize: root.width < 650 ? 34 : 38
                        color: root.state.dark ? "#fff0cf" : "#102e55"
                    }
                }
                Repeater {
                    model: root.navigation
                    delegate: Button {
                        id: destination
                        required property int index
                        required property string modelData
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.preferredHeight: 36
                        text: modelData
                        highlighted: root.page === index
                        background: Rectangle {
                            radius: 6
                            color: destination.highlighted ? root.palette.highlight :
                                destination.hovered ? root.pageColor : "transparent"
                            border.width: destination.visualFocus ? 1 : 0
                            border.color: root.palette.highlight
                        }
                        contentItem: Label {
                            text: destination.text
                            color: destination.highlighted ? root.palette.highlightedText : root.ink
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                            font.weight: destination.highlighted ? Font.DemiBold : Font.Normal
                        }
                        onClicked: { controller.captureShortcut(-1); root.page=index; scroll.contentItem.contentY=0; }
                    }
                }
                Item { Layout.fillHeight: true }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0
            Label {
                id: heading
                Layout.topMargin: 20
                Layout.leftMargin: 22
                Layout.bottomMargin: 14
                text: root.navigation[root.page]
                font.pixelSize: 24
                font.bold: true
            }
            ScrollView {
                id: scroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: availableWidth
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                ColumnLayout {
                    id: pageBody
                    width: Math.max(1, scroll.availableWidth - 44)
                    x: 22
                    spacing: 12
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
                                Layout.preferredWidth: 1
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
                                                    values: root.values
                                                    state: root.state
                                                    api: root.controller
                                                }
                                            }
                                        }
                                        Loader {
                                            id: panelOrderEditor
                                            active: !!sectionCard.section.panelOrder
                                            width: parent.width
                                            sourceComponent: DockSettings {
                                                panelEditor: true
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
                    RowLayout {
                        visible: root.page === Settings.PlacementPage
                        Layout.fillWidth: true
                        ComboBox { id: presets; Layout.fillWidth: true; model: root.state.presets || []; Accessible.name: "Saved positions" }
                        Button { text: "Load"; enabled: presets.currentIndex>=0; onClicked: controller.setting("loadPreset",presets.currentText) }
                        Button { text: "Remove"; enabled: presets.currentIndex>=0; onClicked: controller.setting("removePreset",presets.currentText) }
                    }
                    RowLayout {
                        visible: root.page === Settings.PlacementPage
                        Layout.fillWidth: true
                        TextField { id: presetName; Layout.fillWidth: true; placeholderText: "Position preset name"; maximumLength: 64 }
                        Button { text: "Save position"; enabled: presetName.text.trim().length>0; onClicked: { controller.setting("savePreset",presetName.text); presetName.clear(); } }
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
                        }
                    }
                    Item { Layout.preferredHeight: 16 }
                }
            }
        }
    }
}
