import QtQuick
import QtQuick.Controls.Basic as Basic
import "Chrome.js" as Chrome

Basic.TextField {
    id: control
    readonly property var chrome: Chrome.forControl(control)
    implicitHeight: 27
    leftPadding: 8
    rightPadding: 8
    topPadding: 4
    bottomPadding: 4
    font.family: "Segoe UI"
    font.pixelSize: 13
    color: enabled ? chrome.text : chrome.disabled
    placeholderTextColor: chrome.muted
    background: Rectangle {
        radius: 5
        color: control.chrome.control
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? control.chrome.focus :
            control.enabled ? control.chrome.edge : control.chrome.rule
    }
}
