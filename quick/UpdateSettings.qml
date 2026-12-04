import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

GridLayout {
    id: root
    required property var updater
    required property string currentVersion
    required property string currentNotes
    property bool twoColumns: false
    readonly property var state: updater ? updater.state : ({})
    columns: twoColumns ? 2 : 1
    columnSpacing: 14
    rowSpacing: 14

    component SettingsPane: Pane {
        Layout.fillWidth: true
        contentHeight: contentItem.implicitHeight
        contentWidth: contentItem.implicitWidth
        padding: 14
        background: Rectangle {
            color: root.palette.button
            border.color: root.palette.mid
            radius: 9
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.alignment: Qt.AlignTop
        spacing: 14
        SettingsPane {
            contentItem: ColumnLayout {
                spacing: 9
                Label { text: "Software update"; font.bold: true }
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: "Installed version"; Layout.fillWidth: true }
                    Label {
                        objectName: "installedVersion"
                        text: "lookout " + root.currentVersion
                        font.bold: true
                    }
                }
                Label {
                    visible: text.length > 0
                    Layout.fillWidth: true
                    text: root.state.status || ""
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: !!root.state.busy || !!root.state.queued
                    ProgressBar {
                        id: updateProgress
                        objectName: "updateProgress"
                        Layout.fillWidth: true
                        Accessible.name: "Update download progress"
                        indeterminate: root.state.progress === undefined || root.state.progress < 0
                        from: 0
                        to: 100
                        value: indeterminate ? 0 : root.state.progress
                    }
                    Label {
                        objectName: "updatePercent"
                        visible: !updateProgress.indeterminate
                        text: Math.round(updateProgress.value) + "%"
                    }
                }
                CheckBox {
                    id: restart
                    objectName: "restartObsForUpdate"
                    visible: !!root.state.version && !root.state.queued
                    enabled: !!root.state.canInstall && !!root.state.canRestart
                    text: "Close and reopen OBS automatically"
                }
                Label {
                    Layout.fillWidth: true
                    visible: restart.visible && !root.state.canRestart && !root.state.busy
                    text: "Stop any active OBS outputs to enable automatic restart."
                    wrapMode: Text.WordWrap
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: parent.width >= checkButton.implicitWidth + installButton.implicitWidth + columnSpacing ? 2 : 1
                    columnSpacing: 8
                    rowSpacing: 8
                    Button {
                        id: checkButton
                        objectName: "checkUpdates"
                        text: "Check for updates"
                        enabled: !!root.state.canCheck
                        onClicked: root.updater.check()
                    }
                    Button {
                        id: installButton
                        objectName: "installUpdate"
                        text: restart.checked && root.state.canRestart ? "Download and restart OBS" :
                            "Download and install after OBS closes"
                        visible: !!root.state.version && !root.state.queued
                        enabled: !!root.state.canInstall
                        highlighted: true
                        onClicked: root.updater.install(restart.checked && !!root.state.canRestart)
                    }
                }
            }
        }
        SettingsPane {
            contentItem: ColumnLayout {
                spacing: 8
                Label { text: "Release notes"; font.bold: true }
                Label { text: "Installed version · " + root.currentVersion; font.bold: true }
                Label {
                    objectName: "currentPatchNotes"
                    Layout.fillWidth: true
                    text: root.currentNotes
                    textFormat: Text.MarkdownText
                    wrapMode: Text.WordWrap
                }
                Label {
                    visible: !!root.state.version
                    text: "Available update · " + (root.state.version || "")
                    font.bold: true
                }
                Label {
                    objectName: "updatePatchNotes"
                    Layout.fillWidth: true
                    visible: !!root.state.version
                    text: root.state.notes || "No patch notes provided."
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                }
            }
        }
    }

    SettingsPane {
        Layout.preferredWidth: 1
        Layout.alignment: Qt.AlignTop
        contentItem: ColumnLayout {
            spacing: 8
            Label {
                objectName: "lookoutGuide"
                text: "Help"
                font.bold: true
            }
            Repeater {
                model: [
                    {title:"Why are my panels hidden?", help:"In Overlay, check Show panels and capture privacy. In Panels, make sure at least one panel is enabled. Hover fade can temporarily hide one panel."},
                    {title:"Using Display Capture", help:"For private panels, select Windows 10 (1903 and up) in the Display Capture source properties. Automatic or Legacy (DXGI) can pause private panels. lookout leaves OBS sources and scenes as configured."},
                    {title:"Playing in fullscreen", help:"Use borderless fullscreen if lookout pauses in exclusive fullscreen."}
                ]
                delegate: ColumnLayout {
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    spacing: 3
                    Button {
                        id: disclosure
                        Layout.fillWidth: true
                        flat: true
                        checkable: true
                        checked: index === 0
                        text: (checked ? "▾  " : "▸  ") + modelData.title
                        Accessible.name: modelData.title
                        contentItem: Label {
                            text: disclosure.text
                            verticalAlignment: Text.AlignVCenter
                            wrapMode: Text.WordWrap
                        }
                    }
                    Label {
                        objectName: index === 1 ? "captureHelp" : ""
                        Layout.fillWidth: true
                        visible: disclosure.checked
                        text: modelData.help
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
