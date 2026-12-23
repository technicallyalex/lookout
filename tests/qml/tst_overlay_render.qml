import QtQuick
import QtTest
import "qrc:/quick" as Lookout

Rectangle {
    id: fixture
    width: 284
    height: 392
    color: "#193249"

    property var controller: overlayController
    QtObject {
        id: overlayController
        property var scene: ({})
        property var motion: ({})
        property var audioMeterLevels: ({})
        function beginTransform(card, resizing) {}
    }

    Lookout.Main {
        anchors.fill: parent
    }

    TestCase {
        name: "LookoutOverlayRender"
        when: windowShown

        function makeScene(dark) {
            const text = dark ? "#f3f6fa" : "#233138"
            const surface = dark ? "#15191e" : "#f6f8f9"
            return {
                visible: true, dark: dark, text: text, muted: dark ? "#b4c0cc" : "#435765",
                top: surface, bottom: surface, opacity: 1,
                edge: dark ? "#39434d" : "#a5b2ba", accent: dark ? "#98bbeb" : "#356aab",
                chartLines: "area", chartDetail: 0, texture: {supported: false},
                cards: [
                    {id: "stats", type: "stats", x: 12, y: 12, w: 260, h: 48, rows: [
                        {icon: "recording", label: "Recording", value: "Active",
                         color: text, names: true, values: true,
                         iconRect: {x: 8, y: 16, w: 16, h: 16},
                         nameRect: {x: 30, y: 8, w: 120, h: 32},
                         valueRect: {x: 150, y: 8, w: 100, h: 32}}
                    ]},
                    {id: "alert", type: "alert", x: 12, y: 68, w: 260, h: 38,
                     html: "<b>Recording disk running low</b>"},
                    {id: "bitrate", type: "chart", x: 12, y: 114, w: 260, h: 105,
                     graphs: true, rate: true, min: 0, max: 125,
                     label: "Bitrate", value: "100 kbps",
                     series: [{color: "#5294ff", points: [[0, 30], [0.3, 62], [0.7, 58], [1, 100]]}]},
                    {id: "thumbnail", type: "thumbnail", x: 12, y: 227, w: 260, h: 156,
                     preview: {x: 8, y: 28, w: 244, h: 120}, alertIcon: true}
                ]
            }
        }

        function render(filename) {
            let pixels = null
            const track = findChild(fixture, "meterTrack_mic")
            const sample = track ? track.mapToItem(fixture, track.width / 2, track.height / 2) : Qt.point(0,0)
            verify(fixture.grabToImage(result => {
                const saved = !snapshotDirectory || !filename || result.saveToFile(snapshotDirectory + "/" + filename)
                pixels = {
                    stats: qaImage.pixel(result, 20, 26),
                    background: qaImage.pixel(result, 2, 2),
                    alert: qaImage.pixel(result, 20, 78),
                    meter: qaImage.pixel(result, Math.round(sample.x), Math.round(sample.y)),
                    saved: saved
                }
            }))
            tryVerify(() => pixels !== null)
            verify(pixels.saved)
            return pixels
        }

        function test_chartThemeSnapshots() {
            if (!snapshotDirectory || !panelThemeFixtures.length)
                skip("Run the native palette test first to capture production theme colors.")
            failOnWarning(/.*/)
            const full = {id:"bitrate",type:"chart",x:12,y:105,w:260,h:143,graphs:true,rate:true,
                label:"Bitrate",value:"7.4 Mb/s",min:0,max:10,unit:"Mb/s",seconds:60,
                series:[],readings:[]}
            const recording = [[0,4],[.07,4.3],[.13,4.1],[.19,5],[.25,6.8],[.31,6.5],[.37,6.8],
                [.43,null],[.49,5.7],[.55,6.2],[.62,4.5],[.69,5.6],[.75,7.7],[.81,7.5],[.88,7],[.94,7.8],[1,7.4]]
            const stream = [[0,2],[.08,2.1],[.17,2.8],[.26,2.2],[.35,3.6],[.44,2.8],[.55,3.1],
                [.66,3.4],[.74,2.7],[.84,3.9],[.92,3.5],[1,4.1]]
            function preview(palette, style, detail) {
                const scene = Object.assign(makeScene(palette.dark),palette,{chartLines:style,chartDetail:detail})
                const graph = Object.assign({},full,{series:[
                    {color:palette.accent,points:recording},{color:palette.secondary,points:stream}
                ],readings:[
                    {icon:"recording",label:"Rec",color:palette.accent},
                    {icon:"streaming",label:"Stream",color:palette.secondary}
                ]})
                scene.cards[0] = Object.assign({},scene.cards[0],{rows:[
                    Object.assign({},scene.cards[0].rows[0],{color:palette.text,recording:true})]})
                scene.cards[1] = {id:"alert",type:"alert",x:12,y:65,w:260,h:32,
                    html:"<b>Recording disk running low</b>",alertColor:palette.alertWarning}
                scene.cards[2] = graph
                scene.cards[3] = {id:"mini",type:"chart",x:12,y:256,w:260,h:48,graphs:true,compact:true,
                    icon:"cpu",min:0,max:10,series:[{color:palette.accent,points:recording}]}
                scene.cards[4] = {id:"critical",type:"alert",x:12,y:313,w:260,h:37,
                    html:"<b>Recording disk full</b>",critical:true,alertColor:palette.alertCritical}
                if (palette.design === "monochrome")
                    scene.cards[5] = {id:"active-icons",type:"icons",x:12,y:352,w:136,h:36,icons:[
                        {icon:"recording",color:"#ff4b55"}, {icon:"streaming",color:"#40baf0"},
                        {icon:"replay",color:"#65d8dc"}
                    ]}
                overlayController.scene = scene
                render("preview-" + palette.design + (palette.dark ? "-dark-" : "-light-") + style +
                    (detail ? "-minimal" : "") + ".png")
            }
            for (const palette of panelThemeFixtures)
                preview(palette,"area",0)
            for (const palette of panelThemeFixtures.filter(theme => theme.design === "cobalt"))
                for (const style of ["columns","dots"])
                    for (const detail of [0,1])
                        preview(palette,style,detail)
        }

        function test_compactPanels() {
            failOnWarning(/.*/)
            const scene = makeScene(true)
            fixture.width = 460
            const summary = {id:"stats",type:"summary",x:12,y:12,w:425,h:36,readings:[
                {kind:"recording",label:"Rec",value:"12:48",active:true},
                {kind:"storage",label:"Disk Space",value:"84 GiB",known:true,fraction:0.328},
                {kind:"audio",label:"Mic",source:"Microphone",id:"mic"}]}
            scene.cards = [summary]
            overlayController.audioMeterLevels = {mic:{db:-18,muted:false}}
            overlayController.scene = scene
            const disk = findChild(fixture, "summary_storage")
            const mic = findChild(fixture, "summary_audio")
            verify(disk && disk.Accessible.name === "Disk Space: 84 GiB")
            verify(mic && mic.Accessible.name.includes("-18 dB"))
            tryCompare(disk, "y", 0)
            tryCompare(mic, "y", 0)
            verify(mic.x + mic.width <= summary.w - 16)
            render("overlay-minimal.png")
            const thumbnail = {id:"thumbnail",type:"thumbnail",x:12,y:56,w:425,h:246,
                preview:{x:8,y:8,w:409,h:230}}
            overlayController.scene = Object.assign({},scene,{cards:[summary,thumbnail]})
            tryVerify(() => !!findChild(fixture,"liveThumbnail"))
            const liveFrame = findChild(fixture, "liveThumbnail")
            tryCompare(liveFrame, "y", 8)
            compare(liveFrame.width, 409)
            render("overlay-minimal-thumbnail.png")
            scene.cards = [Object.assign({},summary,{w:204,iconsOnly:true,readings:summary.readings.concat(
                [{kind:"alert",label:"Storage running low"}])})]
            overlayController.scene = Object.assign({},scene)
            const warning = findChild(fixture, "summary_alert")
            verify(warning && warning.Accessible.name === "Storage running low")
            tryVerify(() => warning.x > 0 && warning.y === 0 && warning.x + warning.width <= 188)
            const iconDisk = findChild(fixture, "summary_storage")
            const gauge = findChild(iconDisk, "storageGauge")
            const fill = findChild(iconDisk, "storageFreeFill")
            compare(iconDisk.Accessible.name, "Disk Space: 84 GiB, 33% free")
            fuzzyCompare(fill.width, (gauge.width - 4) * 0.328, 0.001)
            render("overlay-icons.png")
            for (const sample of [{known:true,fraction:0}, {known:true,fraction:0.8},
                                  {known:true,fraction:1}, {known:false,fraction:0.8}]) {
                const card = scene.cards[0]
                const readings = card.readings.map(reading => reading.kind === "storage" ?
                    Object.assign({}, reading, sample) : reading)
                overlayController.scene = Object.assign({}, scene, {cards:[Object.assign({}, card, {readings:readings})]})
                const disk = findChild(fixture, "summary_storage")
                compare(findChild(disk, "storageUnavailable").visible, !sample.known)
                const freeFill = findChild(disk, "storageFreeFill")
                compare(freeFill.visible, sample.known && sample.fraction > 0)
                fuzzyCompare(freeFill.width, sample.known ? (gauge.width - 4) * sample.fraction : 0, 0.001)
            }
            overlayController.audioMeterLevels = ({})
            fixture.width = 284
        }

        function test_allPanelsFadeTogether() {
            failOnWarning(/.*/)
            const scene = makeScene(true)
            scene.transition = "fade"
            overlayController.scene = scene
            const stats = findChild(fixture, "overlayCard_stats")
            const chart = findChild(fixture, "overlayCard_bitrate")
            verify(stats && chart)
            overlayController.scene = Object.assign({}, scene, {
                cards:scene.cards.map(card => Object.assign({},card,{hoverHidden:true}))
            })
            tryVerify(() => stats.hoverProgress > 0 && stats.hoverProgress < 1 &&
                chart.hoverProgress > 0 && chart.hoverProgress < 1)
            tryCompare(stats, "hoverOpacity", 0)
            tryCompare(chart, "hoverOpacity", 0)
            overlayController.scene = scene
            tryCompare(stats, "hoverOpacity", 1)
            tryCompare(chart, "hoverOpacity", 1)
        }

        function test_hoverUsesSelectedTransition() {
            failOnWarning(/.*/)
            for (const style of ["instant","fade","flash","slide","blur","fall"]) {
                const scene = makeScene(true)
                scene.transition = style
                scene.right = true
                overlayController.scene = scene
                const stats = findChild(fixture, "overlayCard_stats")
                const chart = findChild(fixture, "overlayCard_bitrate")
                verify(stats && chart)
                const cards = scene.cards.slice()
                cards[0] = Object.assign({}, cards[0], {hoverHidden:true})
                overlayController.scene = Object.assign({}, scene, {cards:cards})
                if (style === "instant") compare(stats.hoverProgress, 1)
                else {
                    tryVerify(() => stats.hoverProgress > 0 && stats.hoverProgress < 1)
                    if (style === "slide") verify(stats.hoverX > 0)
                    if (style === "fall") verify(stats.hoverY > 0)
                    if (style === "flash") verify(stats.hoverFlash > 0)
                    if (style === "blur") verify(stats.hoverBlur > 0)
                }
                tryCompare(stats, "hoverOpacity", 0)
                compare(chart.hoverOpacity, 1)
                overlayController.scene = scene
                tryCompare(stats, "hoverOpacity", 1)
            }
        }

        function test_volumeLevelsRender() {
            failOnWarning(/.*/)
            const scene = makeScene(true)
            scene.cards = [{id:"audio-levels",type:"audioLevels",x:12,y:12,w:260,h:110,
                meters:[{id:"mic",name:"Microphone",db:-6,muted:false},{id:"desktop",name:"Desktop Audio",db:-60,muted:true}]}]
            overlayController.scene = scene
            const before = render("volume-levels.png")
            overlayController.audioMeterLevels = {mic:{db:-60,muted:true}}
            const after = render()
            verify(before.meter !== after.meter, "Meter samples repaint the bar without replacing the overlay scene")
            overlayController.audioMeterLevels = ({})
        }

        function test_fullPanelGroups() {
            failOnWarning(/.*/)
            fixture.width = 346
            const scene = makeScene(true)
            function stats(id, y, readings) {
                const rows = readings.map((reading, index) => {
                    const top = 8 + index * 22
                    return {icon:reading[0], stat:reading[0], label:reading[1], value:reading[2],
                        recording:reading[0] === "recording", secondary:!["recording","storage"].includes(reading[0]),
                        color:scene.text, names:true, values:true,
                        iconRect:{x:8,y:top+4,w:14,h:14}, nameRect:{x:28,y:top,w:118,h:22},
                        valueRect:{x:146,y:top,w:165,h:22}}
                })
                return {id:id,type:"stats",x:12,y:y,w:322,h:16+rows.length*22,rows:rows}
            }
            const session = stats("stats", 12, [
                ["recording","Recording","12:48"],
                ["streaming","Stream","LIVE"],
                ["storage","Disk space","84.0 GiB"],
                ["disk-time","Disk full in","≈5 h 20 min"]])
            const performance = stats("performance", 242, [
                ["cpu","CPU Usage","12%"],
                ["memory","Memory Usage","1434 MiB"],
                ["network","Dropped frames","0.0%"]])
            const audio = {id:"audio-levels",type:"audioLevels",x:12,y:124,w:322,h:104,
                meters:[{id:"mic",name:"Microphone",db:-18,muted:false},
                        {id:"desktop",name:"Desktop Audio",db:-26,muted:false}]}
            fixture.height = 492
            performance.y = 348
            scene.chartDetail = 1
            scene.cards = [session, audio, Object.assign({}, scene.cards[2],
                {label:"Stream bitrate",value:"6.1 Mb/s",y:236,w:322}), performance]
            overlayController.scene = scene
            const rendered = render("overlay-full.png")
            verify(rendered.stats !== rendered.background)
            overlayController.scene = Object.assign({}, scene, {dark:false, top:"#f6f8f9",
                text:"#233138", muted:"#435765", edge:"#a5b2ba",
                cards:scene.cards.map(card => card.rows ? Object.assign({},card,{rows:card.rows.map(row =>
                    Object.assign({},row,{color:"#233138"}))}) : card)})
            render("overlay-full-light.png")
            fixture.width = 284
            fixture.height = 392
        }

        function test_volumeLevelScale() {
            failOnWarning(/.*/)
            const scene = makeScene(true)
            const meter = {id:"audio-levels",type:"audioLevels",x:12,y:12,w:260,h:110,
                showDbScale:true,meters:[{id:"mic",name:"Microphone",db:-6,muted:false}]}
            scene.cards = [meter]
            overlayController.scene = scene
            const scale = findChild(fixture, "volumeDbScale")
            verify(scale && scale.visible)
            render("volume-levels-db-scale.png")
            meter.showDbScale = false
            overlayController.scene = Object.assign({}, scene)
            verify(!scale.visible)
        }

        function test_renderAndHover() {
            failOnWarning(/.*/)
            const dark = makeScene(true)
            overlayController.scene = dark
            const thumbnail = findChild(fixture, "liveThumbnail")
            verify(thumbnail)
            const darkImage = render("overlay-dark.png")
            compare(darkImage.stats, Qt.color(dark.top))
            compare(darkImage.background, fixture.color)

            const light = makeScene(false)
            overlayController.scene = light
            const lightImage = render("overlay-light.png")
            compare(lightImage.stats, Qt.color(light.top))
            compare(findChild(fixture, "liveThumbnail"), thumbnail)

            light.cards[0].hoverHidden = true
            overlayController.scene = Object.assign({}, light)
            wait(250)
            const faded = render()
            compare(faded.stats, fixture.color)
            compare(faded.alert, lightImage.alert)
            compare(findChild(fixture, "liveThumbnail"), thumbnail)
        }
    }
}
