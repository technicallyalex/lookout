import QtQuick
import QtQuick.Layouts

Rectangle {
    id: strip
    property var options: []
    property int currentIndex: -1
    property int maxColumns: options.length
    property string label: ""
    readonly property string currentText: options[currentIndex] || ""
    required property var chrome
    signal activated(int index)

    implicitWidth: choices.implicitWidth + 6
    implicitHeight: choices.implicitHeight + 6
    radius: 6
    color: chrome.control
    border.color: chrome.rule

    GridLayout {
        id: choices
        anchors.fill: parent
        anchors.margins: 3
        columns: Math.max(1, Math.min(strip.options.length, strip.maxColumns))
        uniformCellWidths: true
        columnSpacing: 2
        rowSpacing: 2

        Repeater {
            id: entries
            model: strip.visible ? strip.options : []
            delegate: ChromeButton {
                id: option
                required property int index
                required property string modelData
                objectName: "segment_" + index
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                leftPadding: 4
                rightPadding: 4
                text: modelData
                flat: true
                highlighted: index === strip.currentIndex
                focusPolicy: activeFocus || highlighted || (strip.currentIndex < 0 && index === 0) ?
                    Qt.StrongFocus : Qt.ClickFocus
                Accessible.role: Accessible.RadioButton
                Accessible.checked: highlighted
                Accessible.name: strip.label + ": " + text
                Keys.onLeftPressed: move(-1)
                Keys.onRightPressed: move(1)
                Keys.onUpPressed: move(-choices.columns)
                Keys.onDownPressed: move(choices.columns)
                onClicked: strip.activated(index)

                function move(offset) {
                    const next = index + offset
                    if (next >= 0 && next < entries.count) {
                        entries.itemAt(next).forceActiveFocus(Qt.TabFocusReason)
                        strip.activated(next)
                    }
                }
            }
        }
    }
}
