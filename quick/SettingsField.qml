import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Chrome.js" as Chrome
import "SettingsIcons.js" as Icons

Control {
    id: field
    required property var spec
    required property var values
    required property var state
    required property var api
    readonly property var current: spec.stateKey ? state[spec.stateKey] : values[spec.key]
    readonly property bool metricLine: spec.kind === "metricRow" || spec.kind === "metricHeader"
    readonly property bool stackedChoice: !!spec.stackChoices
    readonly property string glyph: Icons.field(spec)
    readonly property var chrome: Chrome.forControl(field)
    opacity: spec.dimWhenUnfocused && !spin.activeFocus ? 0.5 : 1
    implicitHeight: Math.max(spec.kind === "note" ? 0 : 30, implicitContentHeight + 4)
    topPadding: 2
    bottomPadding: 2
    background: Item {
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: field.chrome.rule
            visible: !["status","note","command","previewActions"].includes(field.spec.kind)
            opacity: .68
        }
    }
    contentItem: RowLayout {
        id: fieldRow
        spacing: 8

        Glyph {
            visible: !!field.glyph && !field.metricLine &&
                !["command","action","link","alertColorPreview"].includes(field.spec.kind)
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
            Layout.alignment: field.stackedChoice ? Qt.AlignTop : Qt.AlignVCenter
            role: field.glyph
            ink: field.chrome.muted
            dark: field.chrome.dark
        }
        ColumnLayout {
            id: description
            visible: !field.metricLine && !["command","sizes","status","link","previewActions"].includes(field.spec.kind)
            Layout.fillWidth: true
            spacing: 2
            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: field.spec.label || ""
                color: field.spec.disabled ? field.chrome.disabled : field.palette.windowText
                font.bold: !!field.spec.heading
                wrapMode: Text.WordWrap
            }
            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: field.spec.note || ""
                color: field.chrome.muted
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }
        }
        Rectangle {
            visible: field.spec.kind === "status"
            Layout.fillWidth: true
            implicitHeight: statusLabels.implicitHeight + 16
            radius: 5
            color: field.chrome.surface
            border.color: field.chrome.rule
            ColumnLayout {
                id: statusLabels
                anchors.fill: parent
                anchors.margins: 8
                spacing: 3
                Label {
                    Layout.fillWidth: true
                    text: field.spec.label || ""
                    font.bold: true
                    wrapMode: Text.WordWrap
                }
                Label {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: field.spec.note || ""
                    wrapMode: Text.WordWrap
                }
            }
        }
        ChromeButton {
            visible: field.spec.kind === "link"
            objectName: "settingLink"
            flat: true
            text: field.spec.label || ""
            glyph: field.glyph
            onClicked: field.spec.activate()
        }
        RowLayout {
            visible: field.spec.kind === "previewActions"
            Layout.fillWidth: true
            ChromeButton {
                text: "Stop preview"
                glyph: "stop"
                visible: !!field.state.hasPreview
                onClicked: field.api.setting("stopPreview")
            }
            Item { Layout.fillWidth: true }
            ChromeButton {
                text: "Dismiss live alerts"
                glyph: "dismiss-alerts"
                visible: !!field.state.hasAlerts
                onClicked: field.api.setting("dismiss")
            }
        }
        RowLayout {
            visible: field.metricLine
            Layout.fillWidth: true
            Layout.minimumHeight: 28
            spacing: 6
            Glyph {
                visible: field.spec.kind === "metricRow"
                Layout.preferredWidth: 16
                Layout.preferredHeight: 16
                role: field.glyph
                ink: field.chrome.muted
                dark: field.chrome.dark
            }
            Label {
                Layout.fillWidth: true
                text: field.spec.kind === "metricHeader" ? "Metric" : field.spec.label || ""
                font.bold: field.spec.kind === "metricHeader"
                wrapMode: Text.WordWrap
            }
            Item {
                Layout.preferredWidth: 82
                implicitHeight: Math.max(metricSwitch.implicitHeight, statsHeading.implicitHeight)
                SettingsSwitch {
                    id: metricSwitch
                    anchors.centerIn: parent
                    objectName: field.spec.toggleKey ? "setting_" + field.spec.toggleKey : ""
                    visible: field.spec.kind === "metricRow"
                    enabled: !field.spec.toggleDisabled
                    checked: !!field.values[field.spec.toggleKey]
                    Accessible.name: field.spec.label + " stats and icons"
                    onToggled: field.api.setting("set", checked, field.spec.toggleKey)
                }
                Label {
                    id: statsHeading
                    anchors.centerIn: parent
                    visible: field.spec.kind === "metricHeader"
                    text: "Stats & icons"
                    font.pixelSize: 12
                    font.bold: true
                }
            }
            ChoiceStrip {
                objectName: field.spec.graphKey ? "setting_" + field.spec.graphKey : ""
                visible: field.spec.kind === "metricRow" && !!field.spec.graphKey
                enabled: !field.spec.graphDisabled
                Layout.preferredWidth: 132
                chrome: field.chrome
                options: ["Off","Mini","Full"]
                currentIndex: Number(field.values[field.spec.graphKey] || 0)
                label: field.spec.label + " graph"
                onActivated: index => field.api.setting("set", index, field.spec.graphKey)
            }
            Label {
                visible: field.spec.kind === "metricHeader" || field.spec.kind === "metricRow" && !field.spec.graphKey
                Layout.preferredWidth: 132
                text: field.spec.kind === "metricHeader" ? "Graph" : "—"
                font.bold: field.spec.kind === "metricHeader"
            }
        }
        SettingsSwitch {
            visible: field.spec.kind === "toggle"
            objectName: "switchControl"
            enabled: !field.spec.disabled
            checked: !!field.current
            Accessible.name: field.spec.label || ""
            onToggled: {
                if (field.spec.stateKey) field.api.setting(field.spec.key, checked);
                else field.api.setting("set", checked, field.spec.key);
            }
        }
        ChromeCombo {
            objectName: "choiceControl"
            visible: field.spec.kind === "choice" && !field.spec.segmented
            enabled: !field.spec.disabled
            Layout.preferredWidth: Math.min(Math.max(100, field.width * .43), Math.max(124, Math.min(210, implicitContentWidth + 30)))
            model: field.spec.options || []
            currentIndex: field.spec.ids ? field.spec.ids.indexOf(field.current) : Number(field.current || 0)
            displayText: field.spec.displayText || currentText
            Accessible.name: field.spec.label || ""
            onActivated: function(index) {
                field.api.setting("set", field.spec.ids ? field.spec.ids[index] : index, field.spec.key)
            }
        }
        ChoiceStrip {
            parent: field.stackedChoice ? description : fieldRow
            objectName: "segmentedControl"
            visible: field.spec.kind === "choice" && !!field.spec.segmented
            enabled: !field.spec.disabled
            Layout.fillWidth: field.stackedChoice
            Layout.topMargin: field.stackedChoice ? 4 : 0
            Layout.bottomMargin: field.stackedChoice ? 4 : 0
            Layout.preferredWidth: field.stackedChoice ? implicitWidth : Math.max(field.spec.choiceWidth || 192, implicitWidth)
            chrome: field.chrome
            options: field.spec.options || []
            currentIndex: field.spec.resolvedIndex ?? (field.spec.ids ? field.spec.ids.indexOf(field.current) : Number(field.current || 0))
            maxColumns: field.spec.columns || options.length
            label: field.spec.label || ""
            onActivated: index => field.api.setting("set", field.spec.ids ? field.spec.ids[index] : index, field.spec.key)
        }
        ChromeNumber {
            id: spin
            objectName: "numberControl"
            visible: field.spec.kind === "number"
            enabled: !field.spec.disabled
            Layout.preferredWidth: field.spec.key === "backgroundOpacity" ? 124 : 84
            readonly property int factor: field.spec.factor || 1
            from: Math.round((field.spec.min || 0) * factor)
            to: Math.round((field.spec.max || 100) * factor)
            value: Math.round(Number(field.current || 0) * factor)
            editable: true
            textFromValue: function(n) { return String(n / factor); }
            valueFromText: function(s) { return Math.round(Number(s) * factor); }
            validator: DoubleValidator { bottom: spin.from / spin.factor; top: spin.to / spin.factor }
            Accessible.name: field.spec.label || ""
            onValueModified: field.api.setting("set", value / factor, field.spec.key)
        }
        RowLayout {
            visible: field.spec.kind === "color"
            enabled: !field.spec.disabled
            Layout.fillWidth: false
            Layout.preferredWidth: 128
            spacing: 6
            ChromeButton {
                id: swatch
                Layout.preferredWidth: 26
                Layout.preferredHeight: 26
                Accessible.name: "Choose " + (field.spec.label || "")
                ToolTip.visible: hovered
                ToolTip.text: "Choose color"
                background: Rectangle {
                    radius: 5
                    color: field.current || "transparent"
                    border.color: swatch.visualFocus ? swatch.palette.highlight : swatch.palette.mid
                    border.width: swatch.visualFocus ? 2 : 1
                }
                onClicked: field.api.chooseAlertColor(field.spec.key, hex.acceptableInput ? hex.colorCode : field.current)
            }
            ChromeInput {
                id: hex
                readonly property string colorCode: text.startsWith("#") ? text : "#" + text
                Layout.preferredWidth: 96
                text: field.current || ""
                validator: RegularExpressionValidator { regularExpression: /^#?[0-9A-Fa-f]{6}$/ }
                Accessible.name: field.spec.label || ""
                onEditingFinished: if (acceptableInput) field.api.setting("set", colorCode, field.spec.key)
            }
        }
        ChromeButton {
            visible: field.spec.kind === "action"
            enabled: !field.spec.disabled
            text: field.spec.button || field.spec.label
            glyph: field.glyph
            onClicked: field.api.setting(field.spec.key, field.spec.value)
        }
        Item {
            visible: field.spec.kind === "command" && !!field.spec.alignRight
            Layout.fillWidth: true
        }
        ChromeButton {
            id: command
            visible: field.spec.kind === "command"
            enabled: !field.spec.disabled
            Layout.fillWidth: !!field.spec.primary
            Layout.alignment: field.spec.alignRight ? Qt.AlignRight : Qt.AlignLeft
            Layout.preferredWidth: field.spec.alignRight ? 128 : implicitWidth
            Layout.preferredHeight: field.spec.alignRight ? 30 : implicitHeight
            Layout.minimumHeight: implicitHeight
            primary: !!field.spec.primary
            text: field.spec.label || ""
            glyph: field.glyph
            onClicked: field.api.setting(field.spec.key, field.spec.value)
        }
        Flow {
            visible: field.spec.kind === "sizes"
            Layout.fillWidth: true
            Layout.preferredHeight: childrenRect.height
            spacing: 5
            Repeater {
                model: field.spec.kind === "sizes" ? field.spec.options : []
                delegate: ChromeButton {
                    required property string modelData
                    required property int index
                    implicitWidth: Math.max(56, implicitContentWidth + 22)
                    text: modelData
                    highlighted: field.current === index
                    onClicked: field.api.setting("set", index, field.spec.key)
                }
            }
        }
        ChromeButton {
            objectName: field.spec.transitionPreview ? "transitionPreview" : "alertPreview"
            visible: field.spec.kind === "preview" || !!field.spec.alertPreview || !!field.spec.thumbnailPreview || !!field.spec.transitionPreview
            enabled: (!field.spec.previewDisabled || stopping) &&
                     (!field.spec.transitionPreview || !field.state.transitionPreview)
            Layout.preferredWidth: 92
            Layout.alignment: field.stackedChoice ? Qt.AlignTop : Qt.AlignVCenter
            primary: !!field.spec.transitionPreview
            readonly property bool stopping: !!field.spec.thumbnailPreview && !!field.state.thumbnailAlertPreview
            text: stopping ? "Stop" : "Preview"
            glyph: stopping ? "stop" : "play"
            Accessible.name: field.spec.thumbnailPreview
                ? (stopping ? "Stop thumbnail alert preview" : "Preview thumbnail alert icon")
                : field.spec.transitionPreview ? "Preview show and hide transition" : "Preview " + field.spec.label
            onClicked: field.api.setting(field.spec.transitionPreview ? "previewTransition" :
                                        field.spec.thumbnailPreview ? "previewThumbnailAlert" : "previewAlert", field.spec.value)
        }
        RowLayout {
            visible: field.spec.kind === "alertColorPreview"
            spacing: 6
            ChromeButton {
                text: "Warning"
                glyph: "warning"
                Accessible.name: "Preview warning color"
                onClicked: field.api.setting("previewAlertColor", false)
            }
            ChromeButton {
                text: "Critical"
                glyph: "critical"
                Accessible.name: "Preview critical alert color"
                onClicked: field.api.setting("previewAlertColor", true)
            }
        }
        RowLayout {
            visible: field.spec.kind === "shortcut"
            readonly property string binding: (field.state.shortcuts || [])[field.spec.index] || ""
            readonly property bool listening: field.api.shortcutIndex === field.spec.index
            ChromeButton {
                text: parent.listening ? "Cancel capture" : parent.binding || "Not set · Assign"
                glyph: parent.listening ? "stop" : "hotkeys"
                Accessible.name: parent.listening ? "Cancel shortcut capture" :
                    (parent.binding ? "Change " : "Assign ") + field.spec.label + " shortcut"
                onClicked: field.api.captureShortcut(parent.listening ? -1 : field.spec.index)
            }
            ChromeButton {
                visible: parent.binding.length > 0 && !parent.listening
                text: "Clear"
                glyph: "trash"
                Accessible.name: "Clear " + field.spec.label + " shortcut"
                onClicked: field.api.clearShortcut(field.spec.index)
            }
        }
    }
}
