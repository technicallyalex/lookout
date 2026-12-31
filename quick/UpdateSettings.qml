import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Chrome.js" as Chrome

GridLayout {
    id: root
    required property var updater
    required property string currentVersion
    required property string currentNotes
    property bool twoColumns: false
    property bool nightBrand: false
    readonly property var state: updater ? updater.state : ({})
    columns: twoColumns ? 2 : 1
    columnSpacing: 14
    rowSpacing: 14

    RowLayout {
        Layout.columnSpan: root.columns
        Layout.fillWidth: true
        spacing: 10
        BrandMark {
            objectName: "aboutBrand"
            Layout.preferredWidth: 58
            Layout.preferredHeight: 58
            night: root.nightBrand
            play: !!root.currentVersion && root.Window.window !== null && root.Window.window.visible
        }
        Label {
            text: "lookout"
            font.family: "Georgia"
            font.pixelSize: 24
        }
    }

    component SettingsPane: Pane {
        Layout.fillWidth: true
        contentHeight: contentItem.implicitHeight
        contentWidth: contentItem.implicitWidth
        padding: 0
        background: null
    }
    component SectionTitle: RowLayout {
        id: sectionTitle
        required property string text
        required property string glyph
        Layout.fillWidth: true
        Layout.bottomMargin: 2
        spacing: 7
        Glyph {
            role: sectionTitle.glyph
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
            ink: root.palette.highlight
        }
        Label {
            text: sectionTitle.text
            Layout.fillWidth: true
            font.pixelSize: 15
            font.weight: Font.DemiBold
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
                SectionTitle { text: "Software update"; glyph: "update" }
                RowLayout {
                    Layout.fillWidth: true
                    Glyph { role: "info"; ink: root.palette.windowText; Layout.preferredWidth: 15; Layout.preferredHeight: 15 }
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
                        implicitHeight: 8
                        background: Rectangle {
                            radius: 4
                            color: Chrome.forControl(updateProgress).control
                            border.color: Chrome.forControl(updateProgress).rule
                        }
                        contentItem: Item {
                            clip: true
                            Rectangle {
                                id: progressFill
                                height: parent.height
                                width: parent.width * (updateProgress.indeterminate ? .27 : updateProgress.position)
                                radius: 4
                                color: updateProgress.palette.highlight
                                SequentialAnimation on x {
                                    running: updateProgress.visible && updateProgress.indeterminate
                                    loops: Animation.Infinite
                                    NumberAnimation {
                                        from: -progressFill.width
                                        to: progressFill.parent.width
                                        duration: 1100
                                    }
                                    onStopped: progressFill.x = 0
                                }
                            }
                        }
                    }
                    Label {
                        objectName: "updatePercent"
                        visible: !updateProgress.indeterminate
                        text: Math.round(updateProgress.value) + "%"
                    }
                }
                RowLayout {
                    visible: !!root.state.version && !root.state.queued
                    Layout.fillWidth: true
                    Glyph { role: "replay"; ink: root.palette.windowText; Layout.preferredWidth: 15; Layout.preferredHeight: 15 }
                    Label {
                        text: "Close and reopen OBS automatically"
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                    }
                    SettingsSwitch {
                        id: restart
                        objectName: "restartObsForUpdate"
                        enabled: !!root.state.canInstall && !!root.state.canRestart
                        Accessible.name: "Close and reopen OBS automatically"
                    }
                }
                Label {
                    Layout.fillWidth: true
                    visible: !!root.state.version && !root.state.queued && !root.state.canRestart && !root.state.busy
                    text: "Stop any active OBS outputs to enable automatic restart."
                    wrapMode: Text.WordWrap
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: parent.width >= checkButton.implicitWidth + installButton.implicitWidth + columnSpacing ? 2 : 1
                    columnSpacing: 8
                    rowSpacing: 8
                    ChromeButton {
                        id: checkButton
                        objectName: "checkUpdates"
                        text: "Check for updates"
                        glyph: "update"
                        primary: !installButton.visible
                        enabled: !!root.state.canCheck
                        onClicked: root.updater.check()
                    }
                    ChromeButton {
                        id: installButton
                        objectName: "installUpdate"
                        text: restart.checked && root.state.canRestart ? "Download and restart OBS" :
                            "Download and install after OBS closes"
                        glyph: "save"
                        visible: !!root.state.version && !root.state.queued
                        enabled: !!root.state.canInstall
                        primary: true
                        onClicked: root.updater.install(restart.checked && !!root.state.canRestart)
                    }
                }
            }
        }
        SettingsPane {
            contentItem: ColumnLayout {
                spacing: 8
                SectionTitle { text: "Release notes"; glyph: "stats" }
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
            SectionTitle {
                objectName: "lookoutGuide"
                text: "Help"
                glyph: "about"
            }
            Repeater {
                model: [
                    {title:"Why are my panels hidden?", icon:"hide", help:"In Overlay → Visibility, set Panel visibility to Always to keep panels on screen. Alerts only shows panels for alerts and enabled output notices. Off disables alerts. Check Hide on hover and Capture privacy, then enable at least one panel in Panels."},
                    {title:"Using Display Capture", icon:"capture", help:"For private panels, select Windows 10 (1903 and up) in the Display Capture source properties. Automatic or Legacy (DXGI) can pause private panels. lookout leaves OBS sources and scenes as configured."},
                    {title:"Playing in fullscreen", icon:"display", help:"Use borderless fullscreen if lookout pauses in exclusive fullscreen."}
                ]
                delegate: ColumnLayout {
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    spacing: 3
                    ChromeButton {
                        id: disclosure
                        Layout.fillWidth: true
                        flat: true
                        checkable: true
                        checked: index === 0
                        text: modelData.title
                        Accessible.name: modelData.title
                        Accessible.description: checked ? "Expanded" : "Collapsed"
                        contentItem: RowLayout {
                            spacing: 7
                            Glyph {
                                role: modelData.icon
                                ink: root.palette.windowText
                                Layout.preferredWidth: 16
                                Layout.preferredHeight: 16
                            }
                            Label {
                                text: disclosure.text
                                Layout.fillWidth: true
                                verticalAlignment: Text.AlignVCenter
                                wrapMode: Text.WordWrap
                            }
                            Glyph {
                                role: "chevron"
                                rotation: disclosure.checked ? 90 : 0
                                ink: root.palette.windowText
                                Layout.preferredWidth: 14
                                Layout.preferredHeight: 14
                            }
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
