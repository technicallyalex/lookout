import QtQuick
import QtQuick.Controls.Basic as Basic
import "Chrome.js" as Chrome

Basic.SpinBox {
    id: control
    readonly property var chrome: Chrome.forControl(control)
    implicitHeight: 27
    leftPadding: 7
    rightPadding: 22
    font.family: "Segoe UI"
    font.pixelSize: 13
    background: Rectangle {
        radius: 5
        color: control.chrome.control
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? control.chrome.focus :
            control.enabled ? control.chrome.edge : control.chrome.rule
    }
    contentItem: TextInput {
        text: control.displayText
        font: control.font
        color: control.enabled ? control.chrome.text : control.chrome.disabled
        selectionColor: control.chrome.selected
        selectedTextColor: control.chrome.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        readOnly: !control.editable
        validator: control.validator
        inputMethodHints: control.inputMethodHints
        selectByMouse: true
    }
    component Step: Text {
        required property bool pressed
        width: 18
        height: Math.floor((control.height - 2) / 2)
        x: control.width - width - 2
        color: pressed ? control.chrome.accent : control.chrome.muted
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.pixelSize: 10
        opacity: enabled ? 1 : .55
    }
    up.indicator: Step { text: "▴"; y: 1; pressed: control.up.pressed }
    down.indicator: Step { text: "▾"; y: control.height - height - 1; pressed: control.down.pressed }
}
