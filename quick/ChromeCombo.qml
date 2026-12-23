import QtQuick
import QtQuick.Controls.Basic as Basic
import "Chrome.js" as Chrome

Basic.ComboBox {
    id: control
    readonly property var chrome: Chrome.forControl(control)
    readonly property int optionHeight: 30
    implicitHeight: 27
    leftPadding: 8
    rightPadding: 24
    topPadding: 3
    bottomPadding: 3
    hoverEnabled: true
    font.family: "Segoe UI"
    font.pixelSize: 13
    background: Rectangle {
        radius: 5
        color: control.hovered || control.down ? control.chrome.hover : control.chrome.control
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? control.chrome.focus :
            control.enabled ? control.chrome.edge : control.chrome.rule
    }
    indicator: Text {
        x: control.width - width - 8
        anchors.verticalCenter: parent.verticalCenter
        text: "▾"
        font.pixelSize: 11
        color: control.enabled ? control.chrome.muted : control.chrome.disabled
    }
    contentItem: Text {
        text: control.displayText
        color: control.enabled ? control.chrome.text : control.chrome.disabled
        font: control.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    delegate: Basic.ItemDelegate {
        id: option
        required property int index
        required property var model
        width: ListView.view.width
        height: control.optionHeight
        text: model[control.textRole]
        font.family: control.font.family
        font.pixelSize: control.font.pixelSize
        font.weight: control.currentIndex === option.index ? Font.DemiBold : Font.Normal
        hoverEnabled: true
        highlighted: control.highlightedIndex === index
        contentItem: Text {
            text: option.text
            color: control.chrome.text
            font: option.font
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            color: option.highlighted ? control.chrome.selected :
                option.hovered ? control.chrome.hover : control.chrome.control
        }
    }
    FontMetrics { id: optionMetrics; font: control.font }
    popup: Basic.Popup {
        id: menu
        readonly property int gap: 2
        readonly property int inset: 6
        readonly property int preferredHeight: Math.min(control.count, 8) * control.optionHeight + topPadding + bottomPadding
        property bool opensAbove: false
        property int verticalSpace: preferredHeight
        property real menuWidth: control.width
        property real xOffset: 0

        function fitToWindow() {
            const area = control.Window.contentItem
            if (!area) return
            const top = control.mapToItem(area, 0, 0)
            const below = area.height - inset - (top.y + control.height + gap)
            const above = top.y - inset - gap
            opensAbove = below < Math.min(preferredHeight, 3 * control.optionHeight + topPadding + bottomPadding)
                && above > below
            verticalSpace = Math.max(0, Math.floor(opensAbove ? above : below))
            const usableWidth = Math.max(0, area.width - inset * 2)
            let contentWidth = control.width
            for (let index = 0; index < control.count; ++index)
                contentWidth = Math.max(contentWidth, optionMetrics.advanceWidth(control.textAt(index)) + 32)
            menuWidth = Math.min(usableWidth, Math.ceil(contentWidth))
            xOffset = Math.max(inset, Math.min(top.x, area.width - inset - menuWidth)) - top.x
        }

        x: xOffset
        y: opensAbove ? -height - gap : control.height + gap
        width: menuWidth
        padding: 2
        height: {
            const padding = topPadding + bottomPadding
            const rows = Math.floor((verticalSpace - padding) / control.optionHeight)
            return Math.min(preferredHeight, rows > 0 ? rows * control.optionHeight + padding : verticalSpace)
        }
        margins: inset
        palette: control.palette
        onAboutToShow: fitToWindow()
        onOpened: {
            // Qt positions the current selection first by default.
            options.forceLayout()
            options.positionViewAtBeginning()
        }
        Connections {
            target: menu.visible ? control.Window.contentItem : null
            function onWidthChanged() { menu.fitToWindow() }
            function onHeightChanged() { menu.fitToWindow() }
        }
        background: Rectangle { radius: 5; color: control.chrome.control; border.color: control.chrome.edge }
        contentItem: ListView {
            id: options
            clip: true
            model: menu.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            highlightMoveDuration: 0
            boundsBehavior: Flickable.StopAtBounds
            Basic.ScrollIndicator.vertical: Basic.ScrollIndicator {}
        }
    }
}
