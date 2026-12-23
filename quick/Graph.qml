import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes

Item {
    id: chart
    property var model: ({})
    property var scene: ({})
    readonly property bool mini: !!model.compact
    readonly property bool hasPlot: model.graphs === true
    readonly property bool minimal: scene.chartDetail === 1
    readonly property string style: scene.chartLines || "area"
    readonly property real unit: scene.scale || 1
    readonly property real fontSize: scene.fontPx || 14
    readonly property color ink: scene.text || "white"
    readonly property color surface: scene.top || "#303030"
    readonly property color muted: scene.muted || (scene.dark ? "#b4c0cc" : "#435765")
    readonly property color accent: scene.accent || "#87b6ff"
    readonly property color alert: scene.alertWarning || "#ff525b"
    readonly property color valueInk: model.headerColor || ink
    readonly property real low: Number(model.min || 0)
    readonly property real high: Math.max(low + 0.00001, Number(model.max || 1))
    readonly property var readings: model.readings || []
    readonly property var history: model.series || []
    readonly property real padding: 9 * unit
    readonly property real axisFont: Math.max(8, fontSize * .78)

    function axisValue(value) {
        return Number((value / (model.axisScale || 1)).toPrecision(4)).toString();
    }

    function vertical(value, height) {
        const margin = Math.min(3, height * .16);
        const fraction = Math.max(0, Math.min(1, (value - low) / (high - low)));
        return margin + (height - margin * 2) * (1 - fraction);
    }

    function geometry(points, width, height, index, seriesCount) {
        if (width < 1 || height < 1)
            return {stroke:"", fill:"", marks:"", latest:null};

        const segments = [];
        let run = [];
        const inset = Math.min(3, width / 2);
        for (const sample of points) {
            if (sample[1] === null || !Number.isFinite(sample[1]) || !Number.isFinite(sample[0])) {
                if (run.length) segments.push(run);
                run = [];
            } else {
                const time = Math.max(0, Math.min(1, sample[0]));
                run.push([inset + time * (width - 2 * inset), vertical(sample[1], height)]);
            }
        }
        const latest = run.length ? run[run.length - 1] : null;
        if (run.length) segments.push(run);

        let stroke = "";
        let fill = "";
        let marks = "";
        const base = height - 1;
        function dot(x, y, radius) {
            return "M " + (x - radius) + " " + y +
                " a " + radius + " " + radius + " 0 1 0 " + (radius * 2) + " 0" +
                " a " + radius + " " + radius + " 0 1 0 " + (-radius * 2) + " 0 Z ";
        }

        if (style === "dots") {
            const spacing = mini ? 4 : 5;
            for (const segment of segments) {
                let lastX = -Infinity;
                for (const point of segment) {
                    if (point[0] - lastX < spacing || point === latest) continue;
                    marks += dot(point[0], point[1], mini ? 1.4 : 1.8);
                    lastX = point[0];
                }
            }
        } else if (style === "columns") {
            const bins = Math.max(1, Math.floor((width - 2 * inset) / (mini ? 6 : 9)));
            const step = (width - 2 * inset) / bins;
            const span = step * .76 / seriesCount;
            const barWidth = span * .82;
            const heights = [];
            for (const segment of segments) {
                for (const [x, y] of segment) {
                    const bucket = Math.min(bins - 1, Math.floor((x - inset) / Math.max(.001, step)));
                    heights[bucket] = Math.min(heights[bucket] ?? base, y);
                }
            }
            for (let bucket = 0; bucket < heights.length; ++bucket) {
                if (heights[bucket] === undefined) continue;
                const x = inset + step * (bucket + .12) + span * index;
                const y = Math.min(base - 1, heights[bucket]);
                const radius = Math.min(2, barWidth / 2, base - y);
                marks += "M " + x + " " + base + " V " + (y + radius) +
                    " Q " + x + " " + y + " " + (x + radius) + " " + y +
                    " H " + (x + barWidth - radius) +
                    " Q " + (x + barWidth) + " " + y + " " + (x + barWidth) + " " + (y + radius) +
                    " V " + base + " Z ";
            }
        } else {
            for (const segment of segments) {
                const first = segment[0];
                if (segment.length === 1) {
                    if (first !== latest) marks += dot(first[0], first[1], 1.7);
                    continue;
                }
                let path = "M " + first[0] + " " + first[1];
                for (let i = 1; i < segment.length; ++i) {
                    const [px, py] = segment[i - 1];
                    const [x, y] = segment[i];
                    const middle = (px + x) / 2;
                    path += " C " + middle + " " + py + " " + middle + " " + y + " " + x + " " + y;
                }
                stroke += path + " ";
                fill += path + " L " + segment[segment.length - 1][0] + " " + base +
                    " L " + first[0] + " " + base + " Z ";
            }
        }
        return {stroke:stroke, fill:fill, marks:marks, latest:style === "columns" ? null : latest};
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: chart.padding
        spacing: 4 * chart.unit
        RowLayout {
            visible: !chart.mini
            Layout.fillWidth: true
            spacing: 7 * chart.unit
            Glyph {
                Layout.preferredWidth: chart.fontSize + 2
                Layout.preferredHeight: chart.fontSize + 2
                sourceSize: Qt.size(64, 64)
                visible: !chart.minimal
                role: chart.model.icon || "graphs"
                ink: chart.accent
                dark: !!chart.scene.dark
            }
            Text {
                Layout.fillWidth: true
                text: chart.model.label || ""
                color: chart.valueInk
                font.pixelSize: chart.fontSize
                font.family: "Segoe UI"
                font.weight: chart.minimal ? Font.Normal : Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                Layout.maximumWidth: chart.width * .53
                text: chart.model.value || ""
                color: chart.valueInk
                font.pixelSize: chart.fontSize
                font.family: "Segoe UI"
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
        }
        Flow {
            visible: !chart.mini && chart.readings.length > (chart.model.rate ? 1 : 0)
            Layout.fillWidth: true
            Layout.preferredHeight: childrenRect.height
            spacing: 9 * chart.unit
            Repeater {
                model: chart.readings
                delegate: Row {
                    required property var modelData
                    spacing: 4
                    Glyph {
                        width: chart.axisFont + 2; height: width
                        role: modelData.icon
                        ink: modelData.color
                        dark: !!chart.scene.dark
                    }
                    Text {
                        color: chart.ink
                        text: modelData.label + (modelData.value ? "  " + modelData.value : "")
                        font.pixelSize: chart.axisFont
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: chart.hasPlot
            spacing: 6 * chart.unit
            Column {
                visible: chart.mini
                spacing: 2
                Repeater {
                    model: chart.model.rate ? (chart.readings.length ? chart.readings : chart.model.idleIcons || []) :
                        [{icon: chart.model.icon || "graphs", color:chart.valueInk}]
                    delegate: Row {
                        required property var modelData
                        spacing: 4
                        Glyph {
                            width: Math.max(10, Math.min(chart.fontSize + 1, 18 * chart.unit)); height: width
                            role: modelData.icon
                            ink: modelData.color || chart.valueInk
                            dark: !!chart.scene.dark
                        }
                    }
                }
            }
            ColumnLayout {
                visible: !chart.mini && !chart.minimal
                Layout.fillHeight: true
                spacing: 0
                Text { text: chart.axisValue(chart.high); color: chart.muted; font.pixelSize: chart.axisFont }
                Item { Layout.fillHeight: true }
                Text { text: chart.axisValue(chart.low); color: chart.muted; font.pixelSize: chart.axisFont }
            }
            Item {
                id: plot
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                Repeater {
                    model: chart.mini || chart.minimal ? 1 : 3
                    delegate: Rectangle {
                        required property int index
                        width: plot.width
                        height: 1
                        y: Math.max(0, plot.height * (index + 1) / (chart.mini || chart.minimal ? 1 : 3) - 1)
                        color: chart.muted
                        opacity: index === (chart.mini || chart.minimal ? 0 : 2) ? .26 : .14
                    }
                }
                Shape {
                    anchors.fill: parent
                    visible: chart.model.threshold !== undefined && chart.model.threshold >= chart.low &&
                        chart.model.threshold <= chart.high
                    ShapePath {
                        fillColor: "transparent"
                        strokeColor: Qt.rgba(chart.alert.r, chart.alert.g, chart.alert.b, .66)
                        strokeWidth: 1
                        strokeStyle: ShapePath.DashLine
                        dashPattern: [4, 4]
                        startX: 0
                        startY: chart.vertical(Number(chart.model.threshold || 0), plot.height)
                        PathLine { x: plot.width; y: chart.vertical(Number(chart.model.threshold || 0), plot.height) }
                    }
                }
                Repeater {
                    model: chart.history
                    delegate: Shape {
                        id: trace
                        required property var modelData
                        required property int index
                        readonly property color seriesInk: modelData.color || chart.accent
                        readonly property var paths: chart.geometry(modelData.points || [], plot.width, plot.height,
                            index, Math.max(1, chart.history.length))
                        anchors.fill: parent
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeWidth: -1
                            fillGradient: LinearGradient {
                                x1: 0; y1: 0; x2: 0; y2: plot.height
                                GradientStop { position: 0; color: Qt.rgba(trace.seriesInk.r, trace.seriesInk.g, trace.seriesInk.b, .46) }
                                GradientStop { position: .58; color: Qt.rgba(trace.seriesInk.r, trace.seriesInk.g, trace.seriesInk.b, .25) }
                                GradientStop { position: 1; color: Qt.rgba(trace.seriesInk.r, trace.seriesInk.g, trace.seriesInk.b, .07) }
                            }
                            PathSvg { path: trace.paths.fill }
                        }
                        ShapePath {
                            fillColor: "transparent"
                            strokeColor: trace.seriesInk
                            strokeWidth: chart.mini ? 1.5 : 2
                            capStyle: ShapePath.RoundCap
                            joinStyle: ShapePath.RoundJoin
                            PathSvg { path: trace.paths.stroke }
                        }
                        ShapePath {
                            strokeWidth: -1
                            fillColor: chart.style === "columns" ?
                                Qt.rgba(trace.seriesInk.r, trace.seriesInk.g, trace.seriesInk.b, .74) : trace.seriesInk
                            PathSvg { path: trace.paths.marks }
                        }
                        Rectangle {
                            visible: !!trace.paths.latest
                            width: chart.mini ? 4 : 6
                            height: width
                            radius: width / 2
                            x: trace.paths.latest ? trace.paths.latest[0] - width / 2 : 0
                            y: trace.paths.latest ? trace.paths.latest[1] - height / 2 : 0
                            color: chart.surface
                            border.color: trace.seriesInk
                            border.width: chart.mini ? 1 : 1.5
                        }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    width: parent.width
                    visible: !chart.mini && text.length > 0 && text !== chart.model.value
                    text: chart.model.hint || ""
                    color: chart.muted
                    horizontalAlignment: Text.AlignHCenter
                    font.pixelSize: chart.axisFont
                    elide: Text.ElideRight
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: chart.hasPlot && !chart.mini
            Text {
                Layout.fillWidth: true
                text: (chart.model.footnote || "") || (chart.model.seconds < 60 ?
                    chart.model.seconds + " sec ago" : Math.round((chart.model.seconds || 60) / 60) + " min ago")
                color: chart.muted
                font.pixelSize: chart.axisFont
                elide: Text.ElideRight
            }
            Text {
                text: chart.minimal ? "Now" : chart.model.unit || "Now"
                color: chart.muted
                font.pixelSize: chart.axisFont
            }
        }
    }
}
