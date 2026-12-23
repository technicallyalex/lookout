import QtQuick
import QtQuick.Layouts

Item {
    id: root
    required property var summary
    required property var levels
    required property var scene
    readonly property bool iconsOnly: !!summary.iconsOnly
    readonly property color ink: scene.text || "white"
    readonly property color muted: scene.muted || ink
    readonly property color track: scene.dark ? "#75899c" : "#748894"
    readonly property real fontPx: scene.fontPx || 13
    readonly property real iconSize: Math.max(12, fontPx * 1.4)

    Flow {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        anchors.topMargin: 7
        spacing: 8
        Repeater {
            model: root.summary.readings || []
            delegate: Row {
                id: reading
                required property var modelData
                required property int index
                readonly property string kind: modelData.kind
                readonly property var sample: kind === "audio" ? (root.levels[modelData.id] || {}) : ({})
                readonly property real peak: sample.db === undefined ? -60 : sample.db
                readonly property real level: Math.max(0, Math.min(1, (peak + 60) / 60))
                readonly property string value: kind !== "audio" ? (modelData.value || "") :
                    sample.muted ? "Muted" : peak <= -60 ? "−∞ dB" : Math.round(peak) + " dB"
                readonly property string name: kind === "audio" ? modelData.source :
                    kind === "recording" ? "Recording" : modelData.label || ""
                readonly property real freeFraction: modelData.known ?
                    Math.max(0, Math.min(1, Number(modelData.fraction) || 0)) : 0
                objectName: "summary_" + kind
                Accessible.role: Accessible.StaticText
                Accessible.name: name + (value ? ": " + value : "") +
                    (root.iconsOnly && kind === "storage" && modelData.known ?
                        ", " + Math.round(100 * freeFraction) + "% free" : "")
                height: Math.max(root.iconSize, root.fontPx + 4)
                spacing: 5

                Rectangle {
                    visible: reading.index > 0
                    width: 1
                    height: parent.height - 2
                    anchors.verticalCenter: parent.verticalCenter
                    color: root.track
                    opacity: .36
                }
                Rectangle {
                    visible: reading.kind === "recording"
                    anchors.verticalCenter: parent.verticalCenter
                    width: root.iconsOnly ? root.iconSize : 7
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.color: root.iconsOnly ? root.ink : "transparent"
                    border.width: 1
                    Rectangle {
                        anchors.centerIn: parent
                        width: root.iconsOnly ? parent.width * .54 : parent.width
                        height: width
                        radius: width / 2
                        color: reading.modelData.active ? "#fb767a" : root.iconsOnly ? "transparent" : root.muted
                    }
                }
                Glyph {
                    visible: root.iconsOnly && reading.kind !== "recording"
                    anchors.verticalCenter: parent.verticalCenter
                    width: root.iconSize
                    height: width
                    role: !visible ? "" : reading.kind === "audio" ? "microphone" :
                        reading.kind === "storage" ? "storage" : "alerts"
                    ink: reading.modelData.alertColor || root.ink
                    dark: !!root.scene.dark
                }
                Text {
                    visible: !root.iconsOnly
                    anchors.verticalCenter: parent.verticalCenter
                    text: reading.modelData.label || ""
                    textFormat: Text.PlainText
                    color: root.muted
                    font.family: root.scene.font || "Segoe UI"
                    font.pixelSize: root.fontPx
                    width: Math.min(implicitWidth, Math.max(28, root.width * .35))
                    elide: Text.ElideRight
                }
                Text {
                    visible: !root.iconsOnly
                    anchors.verticalCenter: parent.verticalCenter
                    text: reading.value
                    color: reading.modelData.alertColor || root.ink
                    font.family: root.scene.font || "Segoe UI"
                    font.pixelSize: root.fontPx
                    font.weight: Font.DemiBold
                    width: Math.min(implicitWidth, Math.max(44, root.width - 22 -
                                    Math.min(root.width * .35, reading.kind === "storage" ? root.fontPx * 5 : root.width * .35)))
                    elide: Text.ElideRight
                }
                Rectangle {
                    id: storageGauge
                    objectName: reading.kind === "storage" ? "storageGauge" : ""
                    visible: root.iconsOnly && reading.kind === "storage"
                    anchors.verticalCenter: parent.verticalCenter
                    width: root.iconSize * 1.65
                    height: 9
                    radius: 3
                    color: "transparent"
                    border.color: root.track
                    Rectangle {
                        objectName: reading.kind === "storage" ? "storageFreeFill" : ""
                        visible: !!reading.modelData.known && width > 0
                        x: 2
                        anchors.verticalCenter: parent.verticalCenter
                        width: (storageGauge.width - 4) * reading.freeFraction
                        height: storageGauge.height - 4
                        radius: 2
                        color: reading.modelData.alertColor || root.ink
                    }
                    Rectangle {
                        objectName: reading.kind === "storage" ? "storageUnavailable" : ""
                        visible: !reading.modelData.known
                        anchors.centerIn: parent
                        width: 6
                        height: 1
                        color: root.muted
                    }
                }
                Row {
                    visible: root.iconsOnly && reading.kind === "audio"
                    anchors.verticalCenter: parent.verticalCenter
                    height: root.iconSize
                    spacing: 2
                    Repeater {
                        model: 5
                        Rectangle {
                            required property int index
                            anchors.bottom: parent.bottom
                            width: Math.max(2, root.iconSize * .14)
                            height: root.iconSize * (.30 + index * .15)
                            radius: 1
                            color: !reading.sample.muted && reading.level > index / 5 ?
                                (root.scene.dark ? "#75cb9c" : "#22774b") : Qt.rgba(root.track.r,root.track.g,root.track.b,.46)
                        }
                    }
                }
            }
        }
    }

}
