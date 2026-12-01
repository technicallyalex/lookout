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
        function setCardHoverOpacity(key, opacity) {}
        function beginTransform(card, resizing) {}
    }

    Lookout.Main {
        anchors.fill: parent
    }

    TestCase {
        name: "LookoutOverlayRender"
        when: windowShown

        function makeScene(dark) {
            const text = dark ? "#f1f3f7" : "#172332"
            const surface = dark ? "#252633" : "#e8f2fa"
            return {
                visible: true, dark: dark, text: text, muted: text,
                top: surface, bottom: surface, opacity: 1,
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
                    {id: "thumbnail", type: "thumbnail", x: 12, y: 227, w: 260, h: 152,
                     preview: {x: 8, y: 8, w: 244, h: 136}, alertIcon: true}
                ]
            }
        }

        function render(filename) {
            let pixels = null
            verify(fixture.grabToImage(result => {
                const saved = !snapshotDirectory || !filename || result.saveToFile(snapshotDirectory + "/" + filename)
                pixels = {
                    stats: qaImage.pixel(result, 20, 26),
                    background: qaImage.pixel(result, 2, 2),
                    alert: qaImage.pixel(result, 20, 78),
                    saved: saved
                }
            }))
            tryVerify(() => pixels !== null)
            verify(pixels.saved)
            return pixels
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
