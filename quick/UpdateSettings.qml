import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    required property var updater
    required property string currentVersion
    required property string currentNotes
    readonly property var state: updater ? updater.state : ({})
    spacing: 12
    RowLayout {
        Layout.fillWidth: true
        Label {
            objectName: "installedVersion"
            Layout.fillWidth: true
            text: "lookout " + root.currentVersion
            font.pixelSize: 18
            font.bold: true
        }
        Button {
            objectName: "checkUpdates"
            text: "Check for updates"
            enabled: !!root.state.canCheck
            onClicked: root.updater.check()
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
    RowLayout {
        visible: !!root.state.version && !root.state.queued
        Button {
            objectName: "installUpdate"
            text: restart.checked && root.state.canRestart ? "Download and restart OBS" : "Download and install after OBS closes"
            visible: parent.visible
            enabled: !!root.state.canInstall
            onClicked: root.updater.install(restart.checked && !!root.state.canRestart)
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
    Label {
        visible: !!root.state.version
        text: "Patch notes · lookout " + (root.state.version || "")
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
    Label {
        Layout.topMargin: 8
        text: "Patch notes"
        font.bold: true
    }
    Label {
        objectName: "currentPatchNotes"
        Layout.fillWidth: true
        text: root.currentNotes
        textFormat: Text.MarkdownText
        wrapMode: Text.WordWrap
    }
    Label {
        Layout.topMargin: 8
        text: "How lookout works"
        font.bold: true
    }
    Label {
        objectName: "lookoutGuide"
        Layout.fillWidth: true
        textFormat: Text.MarkdownText
        wrapMode: Text.WordWrap
        text: "lookout shows your OBS preview, stats, graphs, and alerts in floating Windows panels. "
              + "You can choose what appears under **Panels** and put your most-used controls in the OBS dock under **Dock**.\n\n"
              + "**Panels missing on the desktop?** Under **Overlay**, set **Show panels** to **Always** and check that "
              + "at least one panel is enabled. **Active** shows icons and graphs for running OBS outputs and their related metrics. "
              + "If **Fade hovered panel** is on, move the pointer away to reveal that panel.\n\n"
              + "**Using Display Capture?** With **Include in recordings and streams** off, lookout pauses "
              + "its panels if a visible Display Capture uses **Automatic** or **DXGI Desktop Duplication**. "
              + "To keep the panels private, open that source’s **Properties**, find **Capture Method**, "
              + "and select **Windows 10 (1903 and up)** (Windows Graphics Capture). "
              + "lookout only controls its own windows. Changes to OBS sources and scenes are made in OBS.\n\n"
              + "**Panels missing in a game?** Use borderless fullscreen. lookout pauses its panels in "
              + "detected exclusive fullscreen."
    }
}
