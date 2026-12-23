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
    required property var chrome
    property bool panelEditor: false
    property bool wide: false
    property bool canUndo: false
    readonly property string orderAction: panelEditor ? "panelOrder" : "dockButton"
    readonly property bool landscape: wide && !panelEditor
    readonly property var legacyButtons: ["showPanels", "hidePanels", "panelControls"]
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
        implicitHeight: previewContents.implicitHeight
        color: "transparent"
        ColumnLayout {
            id: previewContents
            anchors.fill: parent
            spacing: 8
            SectionHeading { label: "Dock preview"; role: "dock" }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: editor.chrome.edge }
            RowLayout {
                Layout.fillWidth: true
                Glyph { role: "layout"; ink: editor.chrome.muted; dark: editor.chrome.dark; Layout.preferredWidth: 16; Layout.preferredHeight: 16 }
                Label { text: "Button display"; Layout.fillWidth: true }
            }
            ChoiceStrip {
                objectName: "dockLabelMode"
                Layout.fillWidth: true
                chrome: editor.chrome
                options: ["Icons only", "Icons and labels"]
                currentIndex: editor.showLabels ? 1 : 0
                label: "Button display"
                onActivated: index => editor.controller.setting("dockLabels", index === 1)
            }
            Rectangle {
                Layout.fillWidth: true
                visible: editor.order.length > 0
                implicitHeight: previewFlow.childrenRect.height + 16
                color: editor.chrome.header
                border.color: editor.chrome.rule
                radius: 7
                Flow {
                id: previewFlow
                objectName: "dockPreviewButtons"
                anchors.fill: parent
                anchors.margins: 8
                spacing: 6
                Repeater {
                    model: editor.orderedOptions.filter(option => editor.order.includes(option.id))
                    delegate: Rectangle {
                        required property var modelData
                        width: previewButton.implicitWidth + 14
                        height: 27
                        color: editor.chrome.control
                        border.color: editor.chrome.edge
                        radius: 5
                        RowLayout {
                            id: previewButton
                            anchors.centerIn: parent
                            Glyph {
                                role: modelData.icon
                                dark: editor.chrome.dark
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
            }
            Label {
                Layout.fillWidth: true
                color: editor.ink
                opacity: 0.78
                wrapMode: Text.WordWrap
                text: editor.order.length ? "Buttons wrap to fit the dock." :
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
        implicitHeight: rows.implicitHeight
        color: "transparent"

        function targetAt(y) {
            let lastVisible = -1
            for (let i = 0; i < entries.count; ++i) {
                const row = entries.itemAt(i)
                if (!row.visible)
                    continue
                lastVisible = i
                if (y < row.y + row.height)
                    return i
            }
            return lastVisible
        }

        function moveWithKey(from, step) {
            const id = editor.orderedOptions[from].id
            if (editor.panelEditor) {
                editor.controller.setting(editor.orderAction, step < 0 ? "up" : "down", id)
                return
            }
            for (let i = from + step; i >= 0 && i < entries.count; i += step) {
                if (entries.itemAt(i).visible) {
                    editor.controller.setting(editor.orderAction, i, id)
                    return
                }
            }
        }

        function endDrag() {
            draggedIndex = -1
            targetIndex = -1
        }

        ColumnLayout {
            id: rows
            anchors.fill: parent
            spacing: 0
            SectionHeading {
                label: editor.panelEditor ? "Panel order" : "Dock buttons"
                role: editor.panelEditor ? "layout" : "dock"
                Layout.bottomMargin: 5
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: editor.chrome.edge }
            Label {
                text: editor.panelEditor ? "Drag to reorder. Hidden panels and individual positions are preserved." : "Drag to reorder. Hidden buttons keep their place."
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: editor.chrome.muted
                font.pixelSize: 11
                Layout.topMargin: 5
                Layout.bottomMargin: 5
            }
            Repeater {
                id: entries
                model: editor.orderedOptions.length
                delegate: Item {
                    id: entry
                    required property int index
                    readonly property var modelData: editor.orderedOptions[index]
                    readonly property bool placed: editor.order.includes(modelData.id)
                    visible: editor.panelEditor || placed || !editor.legacyButtons.includes(modelData.id)
                    objectName: (editor.panelEditor ? "panelOrder_" : "dockButton_") + modelData.id
                    Layout.fillWidth: true
                    Layout.minimumHeight: editor.panelEditor ? 25 : 30
                    implicitHeight: row.implicitHeight
                    RowLayout {
                        id: row
                        anchors.fill: parent
                        spacing: 8
                        ChromeButton {
                            id: handle
                            flat: true
                            objectName: editor.panelEditor ? "panelDragHandle" : "dockDragHandle"
                            visible: entry.placed
                            enabled: entries.count > 1
                            Layout.preferredWidth: 24
                            Layout.preferredHeight: 26
                            Accessible.name: "Reorder " + entry.modelData.label
                            Accessible.description: "Drag or use the Up and Down keys."
                            Keys.onUpPressed: card.moveWithKey(entry.index, -1)
                            Keys.onDownPressed: card.moveWithKey(entry.index, 1)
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
                            visible: !!entry.modelData.icon
                            Layout.preferredWidth: 18
                            Layout.preferredHeight: 18
                            sourceSize: Qt.size(54, 54)
                            role: entry.modelData.id === "audio-levels" ? "audio-levels" : entry.modelData.icon
                            dark: editor.chrome.dark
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
                            checked: entry.placed
                            Accessible.name: "Show on dock: " + entry.modelData.label
                            onToggled: editor.controller.setting(editor.orderAction, checked ? "add" : "remove", entry.modelData.id)
                        }
                    }
                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 1
                        color: editor.chrome.rule
                        opacity: .68
                        z: -1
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
        ChromeButton {
            objectName: editor.panelEditor ? "resetPanelOrder" : "resetDockButtons"
            text: editor.panelEditor ? "Restore default order" : "Restore default dock buttons"
            glyph: "reset-position"
            onClicked: editor.controller.setting(editor.orderAction, "reset")
        }
        Item { Layout.fillWidth: true }
        ChromeButton {
            objectName: "undoPanelOrder"
            visible: editor.panelEditor && editor.canUndo
            text: "Undo"
            glyph: "undo"
            Accessible.name: "Undo panel order change"
            onClicked: editor.controller.setting("panelOrder", "undo")
        }
    }

    component SectionHeading: RowLayout {
        id: sectionHeading
        required property string label
        required property string role
        spacing: 7
        Glyph { role: sectionHeading.role; ink: editor.chrome.accent; dark: editor.chrome.dark; Layout.preferredWidth: 16; Layout.preferredHeight: 16 }
        Label { text: sectionHeading.label; font.pixelSize: 15; font.weight: Font.DemiBold }
    }
}
