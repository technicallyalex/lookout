import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: preview
    required property var values
    required property var panelPalette
    required property var chrome
    required property bool dark
    property int maximumCardWidth: 318

    readonly property string detail: values.panelPresentation || "full"
    readonly property bool full: detail === "full"
    readonly property real cardWidth: Math.max(1, Math.min(illustration.width - 20, detail === "icons" ? 173 : maximumCardWidth))
    readonly property real cardX: Math.round((illustration.width - cardWidth) / 2)
    readonly property var cards: exampleCards()
    readonly property real exampleHeight: cards[cards.length - 1].y + cards[cards.length - 1].h + 12
    implicitHeight: contents.implicitHeight + 28
    radius: 9
    color: chrome.surface
    border.color: chrome.rule
    objectName: "panelAppearancePreview"

    function exampleCards() {
        const x = cardX;
        const w = cardWidth;
        const cards = [];
        let y = 12;
        const showThumbnail = !!values.thumbnail && detail !== "icons";
        const below = values.thumbnailPosition === 1;
        function addThumbnail() {
            const frameWidth = Math.max(1, w - 16);
            const frameHeight = Math.round(frameWidth * 9 / 16);
            const height = frameHeight + 16;
            cards.push({id:"example-thumbnail", type:"thumbnail", example:true, x:x, y:y, w:w, h:height,
                preview:{x:8,y:8,w:frameWidth,h:frameHeight}});
            y += height + 8;
        }
        if (showThumbnail && !below)
            addThumbnail();
        if (!full) {
            cards.push({id:"example-summary", type:"summary", x:x, y:y, w:w, h:33,
                iconsOnly:detail === "icons", readings:[
                    {kind:"recording", label:"Rec", value:"12:48", active:true},
                    {kind:"storage", label:"Disk Space", value:"84 GiB", fraction:.33, known:true},
                    {kind:"audio", id:"mic", source:"Microphone", label:"Mic"}
                ]});
            y += 41;
        } else {
            const rows = [
                {icon:"recording", recording:true, label:"Recording", value:"12:48"},
                {icon:"storage", label:"Disk Space", value:"84 GiB"}
            ].map((reading, index) => Object.assign(reading, {
                names:true, values:true, nameRect:{y:9+21*index,h:19}, valueRect:{x:w*.45,y:9+21*index,h:19}
            }));
            cards.push({id:"example-stats", type:"stats", x:x, y:y, w:w, h:61, rows:rows});
            y += 69;
            cards.push({id:"example-graph", type:"chart", x:x, y:y, w:w, h:110, label:"Bitrate", graphs:true,
                min:0, max:8, value:"6.1 Mbps", seconds:Number(values.graphWindow || 300),
                series:[{points:[[0,3.2],[.13,3.9],[.24,3.7],[.36,5.2],
                    [.50,4.9],[.61,6.2],[.74,5.6],[.86,6.4],[1,6.1]]}]});
            y += 118;
        }
        if (showThumbnail && below)
            addThumbnail();
        return cards;
    }

    QtObject {
        id: sampleController
        readonly property var motion: ({})
        readonly property var audioMeterLevels: ({mic:{db:-18}})
        readonly property var scene: ({
            cards:preview.cards, opacity:Number(preview.values.backgroundOpacity ?? 100) / 100,
            dark:preview.panelPalette.dark ?? preview.dark, fontPx:preview.maximumCardWidth < 300 ? 11 : 13,
            top:preview.panelPalette.top || preview.chrome.window,
            bottom:preview.panelPalette.bottom || preview.chrome.surface,
            text:preview.panelPalette.text || preview.chrome.text,
            muted:preview.panelPalette.muted || preview.chrome.muted,
            edge:preview.panelPalette.edge || preview.chrome.edge,
            accent:preview.panelPalette.accent || preview.chrome.accent,
            chartDetail:Number(preview.values.chartDetail || 0),
            chartLines:preview.values.chartLines || "area"
        })
    }

    ColumnLayout {
        id: contents
        anchors.fill: parent
        anchors.margins: 14
        spacing: 5
        Label {
            text: "Panel preview"
            font.weight: Font.DemiBold
            font.pixelSize: 15
        }
        Label {
            text: "Example readings"
            color: preview.chrome.muted
            font.pixelSize: 12
        }
        Rectangle {
            id: illustration
            Layout.topMargin: 5
            Layout.fillWidth: true
            Layout.preferredHeight: preview.exampleHeight
            color: preview.chrome.preview
            radius: 6
            clip: true
            Main {
                objectName: "previewRenderer"
                anchors.fill: parent
                panelController: sampleController
            }
        }
    }
}
