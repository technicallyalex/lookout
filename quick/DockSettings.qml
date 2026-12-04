import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

GridLayout {
    id: editor
    required property var controller
    required property var options
    required property var order
    property var buttonOrder: order
    required property bool showLabels
    required property color surface
    required property color edge
    required property color ink
    required property bool dark
    property bool panelEditor: false
    property bool wide: false
    property bool canUndo: false
    readonly property string orderAction: panelEditor ? "panelOrder" : "dockButton"
    readonly property bool landscape: wide && !panelEditor
    columns: landscape ? 2 : 1
    columnSpacing: 14
    rowSpacing: 12

    readonly property var orderedOptions: buttonOrder.map(id => options.find(option => option.id === id))
        .filter(Boolean).concat(options.filter(option => !buttonOrder.includes(option.id)))

    Rectangle {
        objectName: "dockPreview"
        visible: !editor.panelEditor
        Layout.row: editor.landscape ? 0 : 1
        Layout.column: editor.landscape ? 1 : 0
        Layout.alignment: Qt.AlignTop
        Layout.fillWidth: true
        Layout.preferredWidth: editor.landscape ? 345 : 1
        Layout.minimumWidth: editor.landscape ? 280 : 0
        implicitHeight: previewContents.implicitHeight + 28
        color: editor.surface
        border.color: editor.edge
        radius: 9
        ColumnLayout {
            id: previewContents
            anchors.fill: parent
            anchors.margins: 14
            Label { text: "Dock preview"; font.bold: true }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "Button display"; Layout.fillWidth: true }
                ComboBox {
                    objectName: "dockLabelMode"
                    Layout.preferredWidth: 155
                    model: ["Icons only", "Icons and text labels"]
                    currentIndex: editor.showLabels ? 1 : 0
                    Accessible.name: "Button display"
                    onActivated: index => editor.controller.setting("dockLabels", index === 1)
                }
            }
            Flow {
                objectName: "dockPreviewButtons"
                Layout.fillWidth: true
                Layout.preferredHeight: childrenRect.height
                spacing: 5
                Repeater {
                    model: editor.orderedOptions.filter(option => editor.order.includes(option.id))
                    delegate: Rectangle {
                        required property var modelData
                        width: previewButton.implicitWidth + 14
                        height: 29
                        color: Qt.tint(editor.surface, editor.dark ? "#16ffffff" : "#16000000")
                        radius: 4
                        RowLayout {
                            id: previewButton
                            anchors.centerIn: parent
                            Glyph {
                                role: modelData.icon
                                dark: editor.dark
                                ink: editor.ink
                                Layout.preferredWidth: 15
                                Layout.preferredHeight: 15
                                sourceSize: Qt.size(45, 45)
                            }
                            Label { visible: editor.showLabels; text: modelData.label }
                        }
                    }
                }
            }
            Label {
                Layout.fillWidth: true
                color: editor.ink
                opacity: 0.78
                wrapMode: Text.WordWrap
                text: editor.order.length ? "Enabled buttons appear in this order and wrap as the dock narrows." :
                    "Turn on a button to see it in the preview."
            }
        }
    }

    Rectangle {
        id: card
        objectName: editor.panelEditor ? "panelOrderList" : "dockButtonList"
        property int draggedIndex: -1
        property int targetIndex: -1
        Layout.row: 0
        Layout.column: 0
        Layout.alignment: Qt.AlignTop
        Layout.fillWidth: true
        Layout.preferredWidth: editor.landscape ? 585 : 1
        implicitHeight: rows.implicitHeight + 28
        radius: 10
        color: editor.surface
        border.color: editor.edge

        function targetAt(y) {
            for (let i = 0; i < entries.count; ++i) {
                const row = entries.itemAt(i)
                if (y < row.y + row.height)
                    return i
            }
            return entries.count - 1
        }

        function endDrag() {
            draggedIndex = -1
            targetIndex = -1
        }

        ColumnLayout {
            id: rows
            anchors.fill: parent
            anchors.margins: 14
            spacing: 6
            Label {
                text: editor.panelEditor ? "Panel order" : "Dock buttons"
                font.bold: true
            }
            Label {
                text: editor.panelEditor ? "Drag to reorder. Hidden panels and individual positions are preserved." : "Drag to reorder. Hidden buttons keep their place."
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: editor.dark ? "#b0b8c6" : "#515a67"
                font.pixelSize: 12
                Layout.bottomMargin: 4
            }
            Repeater {
                id: entries
                model: editor.orderedOptions.length
                delegate: Item {
                    id: entry
                    required property int index
                    readonly property var modelData: editor.orderedOptions[index]
                    readonly property bool placed: editor.order.includes(modelData.id)
                    objectName: (editor.panelEditor ? "panelOrder_" : "dockButton_") + modelData.id
                    Layout.fillWidth: true
                    Layout.minimumHeight: editor.panelEditor ? 25 : 30
                    implicitHeight: row.implicitHeight
                    RowLayout {
                        id: row
                        anchors.fill: parent
                        spacing: 8
                        ToolButton {
                            id: handle
                            objectName: editor.panelEditor ? "panelDragHandle" : "dockDragHandle"
                            visible: entry.placed
                            enabled: entries.count > 1
                            Layout.preferredWidth: 24
                            Layout.preferredHeight: 26
                            Accessible.name: "Reorder " + entry.modelData.label
                            Accessible.description: "Drag or use the Up and Down keys."
                            Keys.onUpPressed: editor.controller.setting(editor.orderAction, "up", entry.modelData.id)
                            Keys.onDownPressed: editor.controller.setting(editor.orderAction, "down", entry.modelData.id)
                            contentItem: Item {
                                Grid {
                                    anchors.centerIn: parent
                                    columns: 2
                                    spacing: 3
                                    Repeater {
                                        model: 6
                                        Rectangle {
                                            width: 3
                                            height: 3
                                            radius: 1.5
                                            color: editor.ink
                                            opacity: grip.pressed || grip.containsMouse || handle.visualFocus ? 1 : 0.55
                                        }
                                    }
                                }
                            }
                            MouseArea {
                                id: grip
                                anchors.fill: parent
                                hoverEnabled: true
                                preventStealing: true
                                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                                onPressed: {
                                    handle.forceActiveFocus()
                                    card.draggedIndex = entry.index
                                    card.targetIndex = entry.index
                                }
                                onPositionChanged: mouse => {
                                    if (pressed)
                                        card.targetIndex = card.targetAt(mapToItem(rows, mouse.x, mouse.y).y)
                                }
                                onReleased: mouse => {
                                    const target = card.targetAt(mapToItem(rows, mouse.x, mouse.y).y)
                                    card.endDrag()
                                    if (target >= 0 && target !== entry.index)
                                        editor.controller.setting(editor.orderAction, target, entry.modelData.id)
                                }
                                onCanceled: card.endDrag()
                            }
                        }
                        Item {
                            visible: !entry.placed
                            Layout.preferredWidth: 24
                        }
                        Glyph {
                            Layout.preferredWidth: 18
                            Layout.preferredHeight: 18
                            sourceSize: Qt.size(54, 54)
                            role: entry.modelData.icon
                            dark: editor.dark
                            ink: editor.ink
                        }
                        Label {
                            Layout.fillWidth: true
                            text: entry.modelData.label
                            wrapMode: Text.WordWrap
                        }
                        SettingsSwitch {
                            visible: !editor.panelEditor
                            objectName: "dockButtonSwitch"
                            dark: editor.dark
                            checked: entry.placed
                            Accessible.name: "Show on dock: " + entry.modelData.label
                            onToggled: editor.controller.setting(editor.orderAction, checked ? "add" : "remove", entry.modelData.id)
                        }
                    }
                    Rectangle {
                        visible: card.targetIndex === entry.index && card.draggedIndex !== entry.index
                        width: parent.width
                        height: 2
                        y: card.draggedIndex < entry.index ? parent.height + 2 : -4
                        color: handle.palette.highlight
                        radius: 1
                    }
                }
            }
        }
    }

    RowLayout {
        Layout.row: editor.panelEditor || editor.landscape ? 1 : 2
        Layout.column: 0
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Button {
            objectName: editor.panelEditor ? "resetPanelOrder" : "resetDockButtons"
            text: editor.panelEditor ? "Restore default order" : "Restore default dock buttons"
            onClicked: editor.controller.setting(editor.orderAction, "reset")
        }
        Item { Layout.fillWidth: true }
        Button {
            objectName: "undoPanelOrder"
            visible: editor.panelEditor && editor.canUndo
            text: "Undo"
            Accessible.name: "Undo panel order change"
            onClicked: editor.controller.setting("panelOrder", "undo")
        }
    }
}
