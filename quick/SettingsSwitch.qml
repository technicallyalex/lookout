import QtQuick
import QtQuick.Controls
import "Chrome.js" as Chrome

Switch {
    id: control
    readonly property var chrome: Chrome.forControl(control)
    implicitWidth: implicitIndicatorWidth + leftPadding + rightPadding
    rightPadding: 0

    indicator: Rectangle {
        id: track
        implicitWidth: 33
        implicitHeight: 18
        x: control.leftPadding + (control.availableWidth - width) / 2
        y: control.topPadding + (control.availableHeight - height) / 2
        radius: height / 2
        color: control.checked ? control.chrome.switchOn : control.chrome.switchOff
        border.color: control.checked ? control.chrome.switchOn : control.chrome.edge
        opacity: control.enabled ? 1 : 0.5

        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            visible: control.visualFocus
            color: "transparent"
            border.color: control.chrome.focus
            border.width: 2
            radius: height / 2
        }
        Rectangle {
            width: track.height - 6
            height: width
            x: 3 + control.visualPosition * (track.width - width - 6)
            anchors.verticalCenter: parent.verticalCenter
            radius: width / 2
            color: control.checked ? control.chrome.switchThumb : control.chrome.muted
            Behavior on x {
                enabled: !control.pressed
                NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
            }
        }
    }
}
