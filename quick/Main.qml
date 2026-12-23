import QtQuick
import QtQuick.Effects
import Lookout 1.0

Item {
    id: root
    property var panelController: controller
    property var s: panelController.scene
    readonly property var motion: panelController.motion
    readonly property color ink: s.text || "white"
    readonly property real fontPx: s.fontPx || 13
    readonly property color secondary: s.muted || (s.dark ? "#b4c0cc" : "#435765")
    readonly property real cardOpacity: Math.max(s.edit ? .035 : 0, s.opacity === undefined ? 1 : s.opacity)
    ListModel { id: cardsModel }
    // Keep delegates (especially the live GPU texture) alive across samples.
    // Replacing the whole Repeater model would briefly blank the thumbnail.
    function syncCards() {
        var next = s.cards || [];
        for (var i=0; i<next.length; ++i) {
            var key=next[i].id + ":" + (next[i].label || next[i].type), found=-1;
            for(var j=i;j<cardsModel.count;++j) if(cardsModel.get(j).cardKey === key){found=j;break;}
            var data=JSON.stringify(next[i]);
            if(found < 0) cardsModel.insert(i,{cardKey:key,cardData:data});
            else { if(found !== i) cardsModel.move(found,i,1); if(cardsModel.get(i).cardData !== data) cardsModel.setProperty(i,"cardData",data); }
        }
        if(cardsModel.count > next.length) cardsModel.remove(next.length,cardsModel.count-next.length);
    }
    onSChanged: syncCards()
    Component.onCompleted: syncCards()
    function asColor(value) { return Qt.tint("transparent", value); }
    function alpha(color, a) { return Qt.rgba(color.r, color.g, color.b, Math.max(0, Math.min(1, a))); }
    Repeater {
        model: cardsModel
        delegate: Item {
            id: card
            required property string cardKey
            required property string cardData
            property var c: JSON.parse(cardData)
            readonly property point origin: root.motion.offset || Qt.point(0, 0)
            readonly property point travel: (root.motion.cards || ({}))[cardKey] || Qt.point(0, 0)
            x: c.x + origin.x + travel.x
            y: c.y + origin.y + travel.y
            width: c.w; height: c.h
            objectName: "overlayCard_" + c.id
            readonly property string hoverStyle: root.s.transition || "fade"
            property real hoverProgress: c.hoverHidden && !root.s.edit ? 1 : 0
            Behavior on hoverProgress {
                enabled: !root.s.edit && card.hoverStyle !== "instant"
                NumberAnimation {
                    duration: card.hoverStyle === "fall" ? 360 : card.hoverStyle === "flash" ? 150 :
                        card.hoverStyle === "fade" ? 160 : 220
                    easing.type: card.hoverStyle === "fall" && !card.c.hoverHidden ? Easing.OutBounce : Easing.InOutQuad
                }
            }
            readonly property real hoverOpacity: 1 - hoverProgress
            readonly property real hoverX: hoverStyle === "slide" ?
                (root.s.right ? 1 : -1) * Math.min(42, width * .35) * hoverProgress : 0
            readonly property real hoverY: hoverStyle === "fall" ? height * .65 * hoverProgress : 0
            readonly property real hoverBlur: hoverStyle === "blur" ? hoverProgress : 0
            readonly property real hoverFlash: hoverStyle === "flash" ? Math.sin(Math.PI * hoverProgress) * .68 : 0
            opacity: (root.motion.opacity === undefined ? 1 : root.motion.opacity) * hoverOpacity
            clip: hoverX !== 0 || hoverY !== 0
            readonly property bool callout: c.type === "alert"
            readonly property real cornerRadius: callout ? 7 : 8
            readonly property color alertInk: c.alertColor || (c.critical ? root.s.alertCritical : root.s.alertWarning) || root.ink
            readonly property color panelSurface: root.s.top || (root.s.dark ? "#15191e" : "#f6f8f9")
            readonly property color panelBase: root.s.bottom || panelSurface
            readonly property color surface: callout && !c.neutral ?
                Qt.tint(panelSurface, root.alpha(alertInk, root.s.dark ? .09 : .07)) : panelSurface
            readonly property color edge: callout && !c.neutral ?
                Qt.tint(panelSurface, root.alpha(alertInk, .55)) :
                root.s.edge || (root.s.dark ? "#39434d" : "#a5b2ba")
            Item {
                anchors.fill: parent
                transform: Translate { x: card.hoverX; y: card.hoverY }
                layer.enabled: (root.motion.blur || 0) > 0 || card.hoverBlur > 0
                layer.effect: MultiEffect {
                    blurEnabled: true
                    blurMax: 24
                    blur: Math.max(root.motion.blur || 0, card.hoverBlur)
                }
                Rectangle {
                    anchors.fill: parent
                    radius: card.cornerRadius
                    gradient: Gradient {
                        GradientStop { position: 0; color: root.alpha(card.surface, root.cardOpacity) }
                        GradientStop { position: 1; color: root.alpha(card.callout && !card.c.neutral ?
                            Qt.tint(card.panelBase, root.alpha(card.alertInk, root.s.dark ? .09 : .07)) :
                            card.panelBase, root.cardOpacity) }
                    }
                    border.width: 1
                    border.color: root.alpha(card.edge, Math.min(1, root.cardOpacity * 1.2))
                    antialiasing: true
                }
                Repeater {
                    model: card.c.rows || []
                    delegate: Item {
                        required property var modelData
                        property var r: modelData
                        property color tint: r.color || root.ink
                        readonly property real inset: Math.max(7, 10 * (root.s.scale || 1))
                        readonly property bool recording: r.icon === "recording"
                        Rectangle {
                            visible: parent.recording
                            x: parent.inset
                            y: parent.r.nameRect.y + (parent.r.nameRect.h-height)/2
                            width: Math.max(5, root.fontPx * .54)
                            height: width
                            radius: width/2
                            color: parent.r.recording ? "#fb767a" : root.secondary
                        }
                        Rectangle {
                            visible: parent.r.stat === "storage" && parent.r.nameRect.y > parent.inset + 6
                            x: parent.inset
                            y: parent.r.nameRect.y - 2
                            width: Math.max(0, card.width - 2 * x)
                            height: 1
                            color: card.edge
                            opacity: .65
                        }
                        Text {
                            x: parent.inset + (parent.recording ? root.fontPx + 1 : 0)
                            y: parent.r.nameRect.y
                            width: Math.max(0, parent.r.valueRect.x - x - 7); height: parent.r.nameRect.h
                            visible: parent.r.names
                            text: parent.r.label
                            color: parent.r.secondary && !parent.r.alert ? root.secondary : parent.tint
                            font.family: "Segoe UI"
                            font.pixelSize: root.fontPx * (parent.r.secondary ? .94 : 1)
                            verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
                        }
                        Text {
                            x: parent.r.valueRect.x; y: parent.r.valueRect.y
                            width: Math.max(0, card.width - parent.inset - x); height: parent.r.valueRect.h
                            visible: parent.r.values
                            text: parent.r.value; color: parent.tint
                            font.family: "Segoe UI"
                            font.pixelSize: root.fontPx
                            font.weight: Font.DemiBold
                            horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
                        }
                    }
                }
                Loader {
                    anchors.fill: parent
                    active: card.c.type === "chart"
                    sourceComponent: Graph { model: card.c; scene: root.s }
                }
                Loader {
                    anchors.fill: parent
                    active: card.c.type === "summary"
                    sourceComponent: CompactPanel {
                        summary: card.c
                        levels: root.panelController.audioMeterLevels || ({})
                        scene: root.s
                    }
                }
                Loader {
                    anchors.fill: parent
                    anchors.margins: 8
                    active: card.c.type === "audioLevels"
                    sourceComponent: Column {
                        spacing: 4
                        Item {
                            width: parent.width
                            height: meterTitle.implicitHeight
                            Text {
                                id: meterTitle
                                text: "Volume levels"
                                color: root.ink
                                font.family: "Segoe UI"
                                font.pixelSize: root.fontPx
                                font.weight: Font.DemiBold
                            }
                            Text {
                                anchors.right: parent.right
                                text: "Peak"
                                color: root.secondary
                                font.family: "Segoe UI"
                                font.pixelSize: root.fontPx * .91
                            }
                        }
                        Repeater {
                            model: card.c.meters || []
                            delegate: Column {
                                id: meter
                                required property var modelData
                                readonly property var reading: (root.panelController.audioMeterLevels || ({}))[modelData.id] || modelData
                                readonly property real db: reading.db === undefined ? -60 : reading.db
                                width: parent.width
                                spacing: 2
                                Text {
                                    width: Math.max(0, parent.width - level.implicitWidth - 6)
                                    text: meter.modelData.name
                                    textFormat: Text.PlainText
                                    color: root.secondary
                                    font.family: root.s.font || "Segoe UI"
                                    font.pixelSize: root.fontPx
                                    elide: Text.ElideRight
                                    Text {
                                        id: level
                                        x: parent.width + 6
                                        text: meter.reading.muted ? "Muted" :
                                            meter.db <= -60 ? "−∞" : Math.round(meter.db) + " dB"
                                        color: root.ink
                                        font: parent.font
                                    }
                                }
                                Rectangle {
                                    objectName: "meterTrack_" + meter.modelData.id
                                    width: parent.width
                                    height: 4
                                    radius: height / 2
                                    color: root.asColor(root.s.edge || "#666666")
                                    Rectangle {
                                        visible: !card.c.showDbScale
                                        width: parent.width * Math.max(0, Math.min(1, (meter.db + 60) / 60))
                                        height: parent.height
                                        radius: height / 2
                                        color: root.s.dark ? "#62c18a" : "#258151"
                                    }
                                    Repeater {
                                        model: card.c.showDbScale ? [
                                            {start:-60, end:-20, color:"#38a66a"},
                                            {start:-20, end:-9, color:"#e5b536"},
                                            {start:-9, end:0, color:"#e45757"}
                                        ] : []
                                        delegate: Rectangle {
                                            required property var modelData
                                            x: parent.width * (modelData.start + 60) / 60
                                            width: parent.width * (modelData.end - modelData.start) / 60
                                            height: parent.height
                                            color: root.alpha(root.asColor(modelData.color), .32)
                                            Rectangle {
                                                width: parent.width * Math.max(0, Math.min(1,
                                                    (meter.db - parent.modelData.start) / (parent.modelData.end - parent.modelData.start)))
                                                height: parent.height
                                                color: parent.modelData.color
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        Item {
                            id: dbScale
                            objectName: "volumeDbScale"
                            visible: !!card.c.showDbScale
                            width: parent.width
                            readonly property real labelSize: Math.max(8, root.fontPx * .78)
                            height: labelSize + 7
                            Repeater {
                                model: !dbScale.visible ? [] : dbScale.width >= dbScale.labelSize * 19 ?
                                    [-60, -40, -20, -9, 0] : [-60, -30, 0]
                                delegate: Item {
                                    required property int modelData
                                    x: Math.min(dbScale.width - 1, dbScale.width * (modelData + 60) / 60)
                                    Rectangle { width: 1; height: 3; color: root.ink; opacity: .65 }
                                    Text {
                                        x: Math.max(-parent.x, Math.min(-width / 2, dbScale.width - parent.x - width))
                                        y: 4
                                        text: parent.modelData === 0 ? "0 dB" : "−" + Math.abs(parent.modelData)
                                        font.family: root.s.font || "Segoe UI"
                                        font.pixelSize: dbScale.labelSize
                                        color: root.s.muted || root.ink
                                    }
                                }
                            }
                        }
                    }
                }
                Text {
                    anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                    visible: card.c.type === "alert"
                    text: card.c.html || ""; textFormat: Text.RichText
                    color: card.alertInk
                    wrapMode: Text.WordWrap
                    verticalAlignment: Text.AlignVCenter
                    font.family: "Segoe UI"; font.pixelSize: root.fontPx
                }
                Loader {
                    anchors.fill: parent
                    active: card.c.type === "thumbnail"
                    sourceComponent: Item {
                        Rectangle {
                            anchors.fill: thumbnail
                            radius: 4
                            color: root.alpha(root.secondary, .15)
                            Glyph {
                                visible: !!card.c.example
                                anchors.centerIn: parent
                                width: 27; height: width
                                role: "thumbnail"
                                ink: root.secondary
                                dark: !!root.s.dark
                            }
                        }
                        SharedPreview {
                            id: thumbnail
                            objectName: "liveThumbnail"
                            x: card.c.preview.x; y: card.c.preview.y
                            width: card.c.preview.w; height: card.c.preview.h
                            descriptor: root.s.texture || ({})
                            property bool frameReady: false
                            property bool failed: false
                            onFrameCopied: frameReady = true
                            onDescriptorChanged: { frameReady = false; failed = false; }
                            onImportFailed: failed = true
                        }
                        Text { anchors.centerIn: thumbnail; visible: !card.c.example && !thumbnail.frameReady; text: thumbnail.failed ? "Thumbnail unavailable" : root.s.texture && root.s.texture.supported === false ? "Thumbnail needs Direct3D 11" : "Waiting for OBS video…"; color: root.s.muted || "#aaaaaa"; font.pixelSize: root.fontPx }
                        Rectangle {
                            anchors.centerIn: thumbnail
                            width: Math.min(thumbnail.width, thumbnail.height)*0.5
                            height: width; radius: width/2
                            color: "#99000000"
                            visible: !!card.c.alertIcon
                            Glyph { anchors.fill: parent; anchors.margins: parent.width*0.18; role: card.c.alertRole || "storage"; ink: root.asColor(card.c.alertColor || root.s.alertWarning || "#ffd43b"); dark: true }
                        }
                    }
                }
                Flow {
                    anchors.fill: parent; anchors.margins: 8 * (root.s.scale || 1)
                    spacing: 8 * (root.s.scale || 1)
                    visible: card.c.type === "icons"
                    Repeater {
                        model: card.c.icons || []
                        Glyph {
                            required property var modelData
                            width: 24 * (root.s.scale || 1); height: width
                            role: modelData.icon; ink: root.asColor(modelData.color); dark: !!root.s.dark
                            SequentialAnimation on scale {
                                running: !!modelData.flash
                                NumberAnimation { from: 0.82; to: 1.12; duration: 120; easing.type: Easing.OutCubic }
                                NumberAnimation { to: 1; duration: 100; easing.type: Easing.InOutQuad }
                            }
                        }
                    }
                }
                Rectangle {
                    anchors.fill: parent
                    radius: card.cornerRadius
                    color: root.s.dark ? "#edf5ff" : "#ffffff"
                    opacity: Math.max(root.motion.flash || 0, card.hoverFlash)
                    visible: opacity > 0
                    antialiasing: true
                }
            }
            MouseArea {
                anchors.fill: parent
                enabled: !!root.s.edit
                acceptedButtons: Qt.LeftButton
                hoverEnabled: enabled
                cursorShape: Qt.SizeAllCursor
                onPressed: root.panelController.beginTransform(card.c.id, false)
            }
            MouseArea {
                anchors.right: parent.right; anchors.bottom: parent.bottom
                width: 20; height: 20
                visible: !!root.s.edit
                acceptedButtons: Qt.LeftButton
                hoverEnabled: true
                cursorShape: root.s.independent && card.c.id !== "thumbnail" ? Qt.SizeHorCursor : Qt.SizeFDiagCursor
                onPressed: root.panelController.beginTransform(card.c.id, true)
                Rectangle {
                    anchors.right: parent.right; anchors.bottom: parent.bottom
                    anchors.margins: 4
                    width: 10; height: 2; radius: 1
                    color: root.ink
                }
                Rectangle {
                    anchors.right: parent.right; anchors.bottom: parent.bottom
                    anchors.margins: 4
                    width: 2; height: 10; radius: 1
                    color: root.ink
                }
            }
        }
    }
}
