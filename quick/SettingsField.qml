import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: field
    required property var spec
    required property var values
    required property var state
    required property var api
    readonly property var current: spec.stateKey ? state[spec.stateKey] : values[spec.key]
    readonly property bool metricLine: spec.kind === "metricRow" || spec.kind === "metricHeader"
    opacity: spec.dimWhenUnfocused && !spin.activeFocus ? 0.5 : 1
    Layout.minimumHeight: field.spec.kind === "preview" ? 32 : 0
    spacing: 14

    Glyph {
        visible: !!field.spec.icon && field.spec.kind !== "command" && !field.metricLine
        Layout.preferredWidth: 19
        Layout.preferredHeight: 19
        sourceSize: Qt.size(64, 64)
        role: field.spec.icon || ""
        ink: field.state.dark ? "#f1f3f7" : "#20242a"
        dark: !!field.state.dark
    }
    ColumnLayout {
        visible: !field.metricLine && !["command","sizes","status","link","previewActions"].includes(field.spec.kind)
        Layout.fillWidth: true
        spacing: 2
        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: field.spec.label || ""
            font.bold: !!field.spec.heading
            wrapMode: Text.WordWrap
        }
        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: field.spec.note || ""
            color: field.state.dark ? "#b0b8c6" : "#515a67"
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
    }
    Rectangle {
        visible: field.spec.kind === "status"
        Layout.fillWidth: true
        implicitHeight: statusLabels.implicitHeight + 16
        radius: 5
        color: Qt.tint(field.palette.window, Qt.rgba(field.palette.highlight.r,field.palette.highlight.g,field.palette.highlight.b,.14))
        border.color: field.palette.mid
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
    Button {
        visible: field.spec.kind === "link"
        flat: true
        text: field.spec.label || ""
        onClicked: field.spec.activate()
    }
    RowLayout {
        visible: field.spec.kind === "previewActions"
        Layout.fillWidth: true
        Button {
            text: "Stop preview"
            enabled: !!field.state.hasPreview
            onClicked: field.api.setting("stopPreview")
        }
        Item { Layout.fillWidth: true }
        Button {
            text: "Dismiss live alerts"
            enabled: !!field.state.hasAlerts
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
            sourceSize: Qt.size(48, 48)
            role: field.metricLine ? (field.spec.icon || "") : ""
            ink: field.palette.windowText
            dark: !!field.state.dark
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
                checked: !!field.values[field.spec.toggleKey]
                dark: !!field.state.dark
                Accessible.name: field.spec.label + " stats and icons"
                onToggled: field.api.setting("set", checked, field.spec.toggleKey)
            }
            Label {
                id: statsHeading
                anchors.centerIn: parent
                visible: field.spec.kind === "metricHeader"
                text: "Stats & icons"
                font.bold: true
            }
        }
        ComboBox {
            objectName: field.spec.graphKey ? "setting_" + field.spec.graphKey : ""
            visible: field.spec.kind === "metricRow" && !!field.spec.graphKey
            Layout.preferredWidth: 82
            model: ["Off","Mini","Full"]
            currentIndex: Number(field.values[field.spec.graphKey] || 0)
            Accessible.name: field.spec.label + " graph"
            onActivated: index => field.api.setting("set", index, field.spec.graphKey)
        }
        Label {
            visible: field.spec.kind === "metricHeader" || field.spec.kind === "metricRow" && !field.spec.graphKey
            Layout.preferredWidth: 82
            text: field.spec.kind === "metricHeader" ? "Graph" : "—"
            font.bold: field.spec.kind === "metricHeader"
        }
    }
    SettingsSwitch {
        visible: field.spec.kind === "toggle"
        enabled: !field.spec.disabled
        checked: !!field.current
        dark: !!field.state.dark
        Accessible.name: field.spec.label || ""
        onToggled: {
            if (field.spec.stateKey) field.api.setting(field.spec.key, checked);
            else field.api.setting("set", checked, field.spec.key);
        }
    }
    ComboBox {
        objectName: "choiceControl"
        visible: field.spec.kind === "choice"
        enabled: !field.spec.disabled
        Layout.preferredWidth: field.width < 340 ? 130 : Math.max(150, Math.min(210, implicitContentWidth + 30))
        model: field.spec.options || []
        currentIndex: field.spec.ids ? field.spec.ids.indexOf(field.current) : Number(field.current || 0)
        displayText: field.spec.displayText || currentText
        Accessible.name: field.spec.label || ""
        onActivated: function(index) {
            field.api.setting("set", field.spec.ids ? field.spec.ids[index] : index, field.spec.key)
        }
    }
    SpinBox {
        id: spin
        objectName: "numberControl"
        visible: field.spec.kind === "number"
        enabled: !field.spec.disabled
        Layout.preferredWidth: 128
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
        ToolButton {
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
            onClicked: field.api.chooseGlowColor(field.spec.key, hex.acceptableInput ? hex.colorCode : field.current)
        }
        TextField {
            id: hex
            readonly property string colorCode: text.startsWith("#") ? text : "#" + text
            Layout.preferredWidth: 96
            text: field.current || ""
            validator: RegularExpressionValidator { regularExpression: /^#?[0-9A-Fa-f]{6}$/ }
            Accessible.name: field.spec.label || ""
            onEditingFinished: if (acceptableInput) field.api.setting("set", colorCode, field.spec.key)
        }
    }
    Button {
        visible: field.spec.kind === "action"
        enabled: !field.spec.disabled
        text: field.spec.button || field.spec.label
        onClicked: field.api.setting(field.spec.key, field.spec.value)
    }
    Item {
        visible: field.spec.kind === "command" && !!field.spec.alignRight
        Layout.fillWidth: true
    }
    Button {
        id: command
        visible: field.spec.kind === "command"
        enabled: !field.spec.disabled
        Layout.fillWidth: !!field.spec.primary || !!field.spec.icon
        Layout.alignment: field.spec.alignRight ? Qt.AlignRight : Qt.AlignLeft
        Layout.preferredWidth: field.spec.alignRight ? 128 : implicitWidth
        Layout.preferredHeight: field.spec.alignRight ? 30 : implicitHeight
        Layout.minimumHeight: field.spec.icon ? 40 : implicitHeight
        highlighted: !!field.spec.primary
        text: field.spec.label || ""
        icon.source: visible && field.spec.icon ? "qrc:/lookout/icons/" + (field.state.dark ? "dark/" : "light/") + field.spec.icon + ".svg" : ""
        icon.width: 18
        icon.height: 18
        background: Rectangle {
            radius: 7
            color: command.down ? command.palette.mid : command.highlighted ?
                Qt.tint(command.palette.button, Qt.rgba(command.palette.highlight.r, command.palette.highlight.g, command.palette.highlight.b, .3)) :
                command.hovered ? Qt.tint(command.palette.button, "#18ffffff") : command.palette.button
            border.color: command.highlighted || command.visualFocus ? command.palette.highlight :
                field.state.dark ? "#626b79" : "#8d96a3"
        }
        onClicked: field.api.setting(field.spec.key, field.spec.value)
    }
    Flow {
        visible: field.spec.kind === "sizes"
        Layout.fillWidth: true
        Layout.preferredHeight: childrenRect.height
        spacing: 5
        Repeater {
            model: field.spec.kind === "sizes" ? field.spec.options : []
            delegate: Button {
                required property string modelData
                required property int index
                implicitWidth: Math.max(56, implicitContentWidth + 22)
                text: modelData
                highlighted: field.current === index
                onClicked: field.api.setting("set", index, field.spec.key)
            }
        }
    }
    Button {
        objectName: field.spec.transitionPreview ? "transitionPreview" : "alertPreview"
        visible: field.spec.kind === "preview" || !!field.spec.alertPreview || !!field.spec.thumbnailPreview || !!field.spec.transitionPreview
        enabled: !field.spec.transitionPreview || !field.state.transitionPreview
        Layout.preferredWidth: 92
        readonly property bool stopping: !!field.spec.thumbnailPreview && !!field.state.thumbnailAlertPreview
        text: stopping ? "Stop" : "Preview"
        icon.source: visible && !stopping ? "qrc:/lookout/icons/play.svg" : ""
        icon.color: palette.buttonText
        icon.width: 14
        icon.height: 14
        Accessible.name: field.spec.thumbnailPreview
            ? (stopping ? "Stop thumbnail alert preview" : "Preview thumbnail alert icon")
            : field.spec.transitionPreview ? "Preview show and hide transition" : "Preview " + field.spec.label
        onClicked: field.api.setting(field.spec.transitionPreview ? "previewTransition" :
                                    field.spec.thumbnailPreview ? "previewThumbnailAlert" : "previewAlert", field.spec.value)
    }
    RowLayout {
        visible: field.spec.kind === "glowPreview"
        spacing: 6
        Button {
            text: "Warning"
            Accessible.name: "Preview warning glow"
            onClicked: field.api.setting("previewGlow", false)
        }
        Button {
            text: "Critical"
            Accessible.name: "Preview critical glow"
            onClicked: field.api.setting("previewGlow", true)
        }
    }
    RowLayout {
        visible: field.spec.kind === "shortcut"
        readonly property string binding: (field.state.shortcuts || [])[field.spec.index] || ""
        readonly property bool listening: field.api.shortcutIndex === field.spec.index
        Button {
            text: parent.listening ? "Cancel capture" : parent.binding || "Not set · Assign"
            Accessible.name: parent.listening ? "Cancel shortcut capture" :
                (parent.binding ? "Change " : "Assign ") + field.spec.label + " shortcut"
            onClicked: field.api.captureShortcut(parent.listening ? -1 : field.spec.index)
        }
        Button {
            visible: parent.binding.length > 0 && !parent.listening
            text: "Clear"
            Accessible.name: "Clear " + field.spec.label + " shortcut"
            onClicked: field.api.clearShortcut(field.spec.index)
        }
    }
}
