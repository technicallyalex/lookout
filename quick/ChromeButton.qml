import QtQuick
import QtQuick.Controls.Basic as Basic
import "Chrome.js" as Chrome

Basic.Button {
    id: control
    property string glyph: ""
    property bool primary: false
    property bool destructive: false
    readonly property var chrome: Chrome.forControl(control)
    readonly property bool filled: enabled && (primary || destructive)
    readonly property color ink: filled ? (destructive ? chrome.dangerText : chrome.primaryText) : chrome.text
    implicitHeight: Math.max(27, implicitContentHeight + topPadding + bottomPadding)
    leftPadding: 8
    rightPadding: 8
    topPadding: 4
    bottomPadding: 4
    spacing: 6
    hoverEnabled: true
    font.family: "Segoe UI"
    font.pixelSize: 13
    font.weight: filled || highlighted ? Font.DemiBold : Font.Normal
    opacity: enabled ? 1 : .58
    contentItem: Item {
        implicitWidth: buttonLabel.implicitWidth + (control.glyph ? 15 + (control.text ? control.spacing : 0) : 0)
        implicitHeight: Math.max(buttonLabel.implicitHeight, control.glyph ? 15 : 0)
        Row {
            id: buttonContents
            anchors.centerIn: parent
            spacing: control.spacing
            Glyph {
                visible: !!control.glyph
                role: control.glyph
                ink: control.ink
                dark: control.chrome.dark
                width: 15
                height: 15
                anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                id: buttonLabel
                visible: !!text
                text: control.text
                font: control.font
                color: control.ink
                textFormat: Text.PlainText
                elide: Text.ElideRight
                width: Math.max(0, Math.min(implicitWidth, control.availableWidth -
                    (control.glyph ? 15 + (text ? control.spacing : 0) : 0)))
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
    background: Rectangle {
        radius: 5
        color: control.filled ? (control.destructive ?
            (control.down ? control.chrome.dangerDown : control.hovered ? control.chrome.dangerHover : control.chrome.danger) :
            (control.down ? control.chrome.primaryDown : control.hovered ? control.chrome.primaryHover : control.chrome.primary)) :
            control.down || control.checked || control.highlighted ? control.chrome.selected :
            control.hovered ? control.chrome.hover : control.flat ? "transparent" : control.chrome.control
        border.width: control.visualFocus ? 2 : control.filled || (control.flat && !control.checked && !control.highlighted) ? 0 : 1
        border.color: control.visualFocus ? (control.filled ? control.ink : control.chrome.focus) :
            control.highlighted || control.checked ? control.chrome.accent :
            control.enabled ? control.chrome.edge : control.chrome.rule
    }
}
