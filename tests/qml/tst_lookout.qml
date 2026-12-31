import QtQuick
import QtTest
import "qrc:/quick" as Lookout
import "qrc:/quick/Chrome.js" as Chrome

Item {
    id: fixture
    width: 1480
    height: 820

    QtObject {
        id: api
        property string releaseNotes: "### Panel layout\n\n- Arrange panels."
        property QtObject updater: QtObject {
            property var state: ({status: "Ready", canCheck: true, canInstall: true,
                version: "1.0.0-rc.4", notes: "Example patch notes"})
            property bool checked: false
            property bool installed: false
            property bool restartRequested: false
            function check() { checked = true }
            function install(restart) { installed = true; restartRequested = restart }
        }
        property var settings: ({
            dark: true,
            themeIds: ["obs","limestone","rosewater","celadon","cobalt","saffron","monochrome"],
            themeNames: ["Follow OBS","Limestone","Rosewater","Celadon","Cobalt","Saffron","Black & White"],
            chartStyleIds: ["area","columns","dots"],
            chartStyleNames: ["Filled area","Columns","Sample dots"],
            values: {thumbnail: false, showAlertIcon: false, textStats: true,
                     iconVisibility: 2, graphVisibility: 0, panelPresentation: "full", hoverHideMode: "off"},
            statLabels: {storage: "Disk space available", encoder: "Skipped frames due to encoding lag",
                         network: "Dropped Frames (Network)"},
            monitors: ["Display"],
            presets: ["Gaming"],
            shortcuts: ["Ctrl+F1"],
            shortcutLabels: ["Show panels", "Hide panels until an alert", "Disable panels and alerts", "Toggle thumbnail", "Toggle all metrics", "Toggle capture visibility", "Cycle anchor corners", "Cycle saved positions", "Toggle panels", "Cycle panel detail", "Toggle text stats", "Cycle graph visibility", "Cycle icon visibility", "Toggle volume levels", "Toggle hide on hover", "Dismiss alerts", "Reset panel position", "Toggle panel placement editing", "Open settings"],
            dockOptions: [{id: "settings", label: "Settings", icon: "settings"},
                          {id: "show", label: "Show panels", icon: "show"},
                          {id: "hide", label: "Hide panels", icon: "hide"},
                          {id: "thumbnail", label: "Toggle thumbnail", icon: "thumbnail"}],
            dockOrder: ["settings", "show", "hide"],
            dockButtonOrder: ["settings", "show", "hide", "thumbnail"]
        })
        property int shortcutIndex: -1
        property string lastAction: ""
        property string lastKey: ""
        property var lastValue
        property bool applyEdits: false
        function captureShortcut(index) { shortcutIndex = index }
        function setting(action, value, key) {
            lastAction = action
            lastKey = key || ""
            lastValue = value
            if (applyEdits && action === "set") {
                Qt.callLater(() => {
                    const values = Object.assign({}, settings.values)
                    values[key] = value
                    if (key === "customSizePercent")
                        values.panelScale = 4
                    settings = Object.assign({}, settings, {values: values})
                })
            }
        }
    }

    Component {
        id: settingsComponent
        Lookout.Settings { width: 1080; height: 800; controller: api }
    }

    Component {
        id: dropdownComponent
        Lookout.ChromeCombo {
            width: 128
            model: Array.from({length: 18}, (_, index) => "Display " + (index + 1) + " · long option name")
            currentIndex: 16
        }
    }

    Component {
        id: panelOrderComponent
        Lookout.DockSettings {
            width: 500
            panelEditor: true
            controller: api
            options: api.settings.panelOptions || []
            order: api.settings.panelOrder || []
            showLabels: false
            surface: "#24272d"
            edge: "#474f5b"
            ink: "#f1f3f7"
            chrome: Chrome.colors(true)
        }
    }

    Component {
        id: graphComponent
        Lookout.Graph {
            width: 260
            height: 125
            model: ({
                graphs: true, rate: true, min: 0, max: 100,
                label: "Bitrate", value: "50 kbps", threshold: 80,
                readings: [{icon: "streaming", label: "Streaming", color: "#5294ff"}],
                series: [{color: "#5294ff", points: [[0, 20], [0.3, null], [0.6, 30], [1, 50]]}]
            })
        }
    }

    TestCase {
        name: "LookoutQml"
        when: windowShown

        function init() {
            failOnWarning(/.*/)
        }

        function test_dropdownStartsAtFirstOption() {
            const combo = createTemporaryObject(dropdownComponent, fixture, {x: 50, y: 100})
            verify(combo)
            const menu = combo.popup
            const list = menu.contentItem
            mouseClick(combo)
            tryCompare(menu, "opened", true)
            tryCompare(list, "atYBeginning", true)
            compare(combo.currentIndex, 16)
            compare(combo.highlightedIndex, 16)
            compare(list.mapToItem(fixture, 0, 0).y, combo.y + combo.height + 2 + menu.topPadding)
            compare(list.mapToItem(fixture, 0, 0).x, combo.x + menu.leftPadding)
            verify(menu.width > combo.width)
            verify(list.contentHeight > list.height)
            keyClick(Qt.Key_Up)
            tryCompare(combo, "highlightedIndex", 15)
            tryVerify(() => !list.atYBeginning)
            list.positionViewAtEnd()
            verify(!list.atYBeginning)
            keyClick(Qt.Key_Escape)
            tryCompare(menu, "opened", false)
            compare(combo.currentIndex, 16)

            combo.y = fixture.height - 57
            combo.x = fixture.width - combo.width - 10
            mouseClick(combo)
            tryCompare(menu, "opened", true)
            tryCompare(list, "atYBeginning", true)
            compare(list.mapToItem(fixture, 0, list.height).y,
                combo.y - 2 - menu.bottomPadding)
            verify(list.mapToItem(fixture, list.width, 0).x < fixture.width)
            tryVerify(() => list.itemAtIndex(0))
            mouseClick(list.itemAtIndex(0))
            tryCompare(menu, "opened", false)
            compare(combo.currentIndex, 0)
        }

        function test_saveSettingsSnapshots() {
            if (!snapshotDirectory)
                skip("Enable snapshots in the QA runner to save settings images")
            const previous = api.settings
            const previousUpdate = api.updater.state
            const cards = [["thumbnail","Thumbnail","thumbnail"],["alert","Alerts","alerts"],["stats","Session stats","stats"],
                ["active-icons","Icons","layout"],["audio-levels","Volume levels","graphs"],["bitrate","Bitrate graph","graphs"],
                ["replay","Replay Buffer graph","replay"],["performance","Performance stats","cpu"],
                ["disk","Disk space graph","storage"],["encoder","Skipped frames graph","encoder"],["network","Dropped frames graph","network"],
                ["cpu","CPU usage graph","cpu"],["memory","Memory usage graph","memory"],["disk-time","Disk full in graph","disk-time"]]
            const values = Object.assign({}, previous.values, {thumbnail:true, thumbnailPosition:0, showAlertIcon:true, panelMode:1,
                panelPresentation:"minimal", panelDesign:"obs", panelTransition:"fade", backgroundOpacity:75, chartLines:"area", graphWindow:300,
                panelScale:1, customSizePercent:100, panelWidth:320, thumbnailWidth:280, offsetX:24, offsetY:24, cardSpacing:8,
                snapDistance:6, snapCards:true, snapScreen:true, storage:true, storageWarningPercent:10, lifecycle:true, encoder:true,
                network:true, alertWarningColor:"#e8b83c", alertCriticalColor:"#e65465",
                textStats:true,
                iconVisibility:2, graphVisibility:0, audioLevels:true, audioDbScale:true,
                "audioSource/mic":true, "audioSource/desktop":false})
            for (const id of ["recording","streaming","camera","replay","storage","encoder","network","bitrate","cpu","memory","disk-time"]) {
                values["iconVisible/"+id] = true
                values["graph/"+id] = 2
            }
            api.settings = Object.assign({}, previous, {values:values, version:"1.0.0-rc.9", overlayStatus:"Panels enabled",
                audioSources:[{id:"mic",name:"Microphone"},{id:"desktop",name:"Desktop Audio"}],
                captureStatus:"Windows capture exclusion is on", editing:true, hasPreview:true, alertPreviewTitle:"Low free space",
                canUndoPanelOrder:true, panelOptions:cards.map(c=>({id:c[0],label:c[1],icon:c[2]})), panelOrder:cards.map(c=>c[0]),
                dockOptions:[{id:"togglePanels",label:"Toggle panels",icon:"show"},
                             {id:"lookoutSettings",label:"Settings",icon:"settings"},
                             {id:"showPanels",label:"Show panels",icon:"show"},
                             {id:"hidePanels",label:"Hide panels",icon:"hide"},
                             {id:"toggleThumbnail",label:"Toggle thumbnail",icon:"thumbnail"}],
                dockOrder:["togglePanels","lookoutSettings"],
                dockButtonOrder:["togglePanels","lookoutSettings","showPanels","hidePanels","toggleThumbnail"]})
            api.updater.state = {status:"Downloading update…", busy:true, progress:41, canRestart:true,
                version:"Example update", notes:"Example patch notes"}
            const settings = createTemporaryObject(settingsComponent, fixture, {width: 1440})
            verify(settings)
            for (const sample of [{width:1128,dark:true,prefix:"settings-"}, {width:1080,dark:true,prefix:"medium-"},
                {width:600,dark:false,prefix:"compact-"},
                {width:1128,dark:false,prefix:"light-"}, {width:600,dark:true,prefix:"compact-dark-"}]) {
                settings.width = sample.width
                settings.height = sample.width === 600 ? 760 : 820
                api.settings = Object.assign({}, api.settings, {dark:sample.dark})
                for (let page = 0; page < settings.navigation.length; ++page) {
                    settings.openPage(page)
                    wait(0)
                    if (page === Lookout.Settings.PanelsPage && sample.width >= 1080) {
                        const viewport = findChild(settings, "settingsScroll").contentItem
                        tryVerify(() => viewport.contentHeight <= viewport.height)
                    }
                    const path = snapshotDirectory + "/" + sample.prefix + settings.navigation[page].toLowerCase() + ".png"
                    let saved = false
                    verify(settings.grabToImage(result => { saved = result.saveToFile(path) }))
                    tryVerify(() => saved, 2000, path)
                }
                settings.openPage(Lookout.Settings.PanelsPage)
                for (const [index, name] of [[0,"metrics"],[1,"content"],[2,"appearance"]]) {
                    const detail = index === 0 && sample.prefix !== "compact-dark-" ? "full" : "minimal"
                    api.settings = Object.assign({}, api.settings, {values:Object.assign({}, values,{panelPresentation:detail})})
                    settings.openPanelTab(index)
                    wait(0)
                    const path = snapshotDirectory + "/" + sample.prefix + "panels-" + name + ".png"
                    let saved = false
                    verify(settings.grabToImage(result => { saved = result.saveToFile(path) }))
                    tryVerify(() => saved, 2000, path)
                }
                settings.openPanelTab(2)
            }
            settings.openPage(Lookout.Settings.PanelsPage)
            settings.openPanelTab(2)
            const theme = findChild(findChild(settings, "setting_panelDesign"), "choiceControl")
            theme.popup.open()
            tryCompare(theme.popup, "opened", true)
            let popupSaved = false
            verify(theme.popup.contentItem.grabToImage(result => {
                popupSaved = result.saveToFile(snapshotDirectory + "/compact-panel-theme.png")
            }))
            tryVerify(() => popupSaved)
            theme.popup.close()
            api.settings = previous
            api.updater.state = previousUpdate
        }

        function test_panelAppearancePreviewFollowsSettings() {
            const previous = api.settings
            api.settings = Object.assign({}, previous, {
                values: Object.assign({}, previous.values, {panelPresentation:"full", backgroundOpacity:75, thumbnail:true}),
                panelPalette:{top:"#233b35", bottom:"#172a25", text:"#e7fbf1", dark:true}
            })
            const settings = createTemporaryObject(settingsComponent, fixture,
                {page: Lookout.Settings.PanelsPage, width:1128})
            settings.openPanelTab(2)
            const preview = findChild(settings, "panelAppearancePreview")
            const renderer = findChild(preview, "previewRenderer")
            verify(renderer)
            tryVerify(() => findChild(renderer, "overlayCard_example-graph"))
            const thumbnail = findChild(renderer, "overlayCard_example-thumbnail")
            tryVerify(() => thumbnail.width >= 300)
            const thumbnailSize = Qt.size(thumbnail.width, thumbnail.height)
            const frameSize = Qt.size(thumbnail.c.preview.w, thumbnail.c.preview.h)
            compare(thumbnail.c.preview.y, 8)
            if (snapshotDirectory) {
                let saved = false
                verify(settings.grabToImage(result => {
                    saved = result.saveToFile(snapshotDirectory + "/settings-panels-full-thumbnail.png")
                }))
                tryVerify(() => saved)
            }
            compare(renderer.cardOpacity, .75)
            compare(renderer.s.top, "#233b35")
            api.applyEdits = true
            try {
                const detail = findChild(settings, "setting_panelPresentation")
                mouseClick(findChild(detail, "segment_1"))
                tryCompare(preview, "detail", "minimal")
                tryVerify(() => findChild(renderer, "overlayCard_example-summary"))
                compare(renderer.s.cards.find(card => card.id === "example-summary").iconsOnly, false)
                compare(findChild(renderer, "overlayCard_example-thumbnail"), thumbnail)
                compare(thumbnail.c.preview.y, 8)
                compare(Qt.size(thumbnail.width, thumbnail.height), thumbnailSize)
                compare(Qt.size(thumbnail.c.preview.w, thumbnail.c.preview.h), frameSize)

                settings.width = 600
                const compactPreview = findChild(settings, "panelAppearancePreview")
                const compactRenderer = findChild(compactPreview, "previewRenderer")
                tryVerify(() => findChild(compactRenderer, "summary_audio")?.y === 0)
                mouseClick(findChild(findChild(settings, "setting_panelPresentation"), "segment_2"))
                tryCompare(compactPreview, "detail", "icons")
                compare(compactRenderer.s.cards[0].iconsOnly, true)
                verify(!findChild(compactRenderer, "overlayCard_example-thumbnail"))
                api.settings = Object.assign({}, api.settings, {
                    values: Object.assign({}, api.settings.values, {backgroundOpacity:25}),
                    panelPalette:{top:"#f1f5ea", text:"#273021", dark:false}
                })
                tryCompare(compactRenderer, "cardOpacity", .25)
                compare(compactRenderer.s.top, "#f1f5ea")
                compare(compactRenderer.s.dark, false)
                api.settings = Object.assign({}, api.settings, {
                    values: Object.assign({}, api.settings.values, {
                        panelPresentation:"full", chartLines:"dots", chartDetail:1, graphWindow:900
                    })
                })
                tryVerify(() => findChild(compactRenderer, "overlayCard_example-graph"))
                compare(compactRenderer.s.chartLines, "dots")
                compare(compactRenderer.s.chartDetail, 1)
                compare(compactRenderer.s.cards.find(card => card.id === "example-graph").seconds, 900)
                tryVerify(() => !!findChild(compactRenderer, "overlayCard_example-thumbnail"))
                api.settings = Object.assign({}, api.settings, {
                    values: Object.assign({}, api.settings.values, {thumbnail:false})
                })
                tryVerify(() => !findChild(compactRenderer, "overlayCard_example-thumbnail"))
            } finally {
                api.applyEdits = false
                api.settings = previous
            }
        }

        function test_retiredControlsStayAbsent() {
            const settings = createTemporaryObject(settingsComponent, fixture)
            verify(settings)
            for (let page = 0; page < settings.navigation.length; ++page) {
                settings.openPage(page)
                if (page === Lookout.Settings.AlertsPage)
                    settings.alertColorsOpen = true
                const tabs = page === Lookout.Settings.PanelsPage ? [0,1,2] : [-1]
                for (const tab of tabs) {
                    if (tab >= 0)
                        settings.openPanelTab(tab)
                    wait(0)
                    for (const section of settings.sections) {
                        for (const field of section.fields || []) {
                            const key = field.key || ""
                            verify(!/^(displayMode|showMetrics|backgroundBlur|blurAmount|alertDuration|encoderThreshold|networkThreshold)$|glow/i.test(key), key)
                        }
                    }
                    verify(!findChild(settings, "githubReleases"))
                }
            }
            verify(findChild(settings, "checkUpdates"))
            verify(findChild(settings, "aboutBrand"))
        }

        function test_alertsPaused() {
            const previous = api.settings
            const settings = createTemporaryObject(settingsComponent, fixture)
            verify(settings)
            try {
                api.settings = Object.assign({}, previous, {values:Object.assign({}, previous.values,
                    {panelMode:2,storage:true,storageWarningPercent:10})})
                settings.openPage(Lookout.Settings.AlertsPage)
                tryVerify(() => findChild(settings,"setting_alertsPaused")?.visible)
                for (const width of [600,1128]) {
                    settings.width = width
                    wait(0)
                    if (snapshotDirectory) {
                        let saved = false
                        const path = snapshotDirectory + "/alerts-off-" + width + ".png"
                        verify(settings.grabToImage(result => { saved = result.saveToFile(path) }))
                        tryVerify(() => saved)
                    }
                }
                mouseClick(findChild(findChild(settings,"setting_alert0"),"alertPreview"))
                compare(api.lastAction,"previewAlert")
                compare(api.lastValue,0)
                mouseClick(findChild(findChild(settings,"setting_resumeAlerts"),"settingLink"))
                compare(settings.page,Lookout.Settings.OverlayPage)
                verify(findChild(settings,"setting_panelMode"))
                settings.openPage(Lookout.Settings.AlertsPage)
                api.settings = Object.assign({}, api.settings, {values:Object.assign({}, api.settings.values,{panelMode:0})})
                tryVerify(() => !findChild(settings,"setting_alertsPaused").visible)
                compare(settings.values.storage,true)
                compare(settings.values.storageWarningPercent,10)
            } finally {
                api.settings = previous
            }
        }

        function test_settingsPages() {
            const settings = createTemporaryObject(settingsComponent, fixture)
            verify(settings)
            compare(settings.page, Lookout.Settings.PanelsPage)
            compare(settings.panelTab, 2)
            compare(settings.destinations.map(item => item.label), ["Panels","Overlay","Alerts","Controls","About"])
            compare(settings.navigation, ["Overlay", "Panels", "Placement", "Alerts", "Shortcuts", "Dock", "About"])
            for (let page = 0; page < settings.navigation.length; ++page) {
                settings.page = page
                wait(0)
                verify(settings.implicitHeight > 0, settings.navigation[page])
            }
            settings.page = Lookout.Settings.AlertsPage
            verify(!findChild(settings, "setting_alertWarningColor"))
            mouseClick(findChild(findChild(settings, "setting_alertColorsOpen"), "settingLink"))
            tryVerify(() => findChild(settings, "setting_alertWarningColor")?.visible)
            verify(findChild(settings, "setting_previewAlertColor"))
            settings.width = 800
            settings.page = Lookout.Settings.PanelsPage
            compare(settings.navigation[1], "Panels")
            compare(settings.sections[0].title, "Metrics")
            settings.openPanelTab(1)
            verify(findChild(settings, "setting_thumbnailPosition"))
            verify(!findChild(settings, "setting_thumbnail"))
            compare(settings.sections[1].title, "Thumbnail")
            verify(!findChild(settings, "setting_presentation"))
            compare(settings.columnCount, 1)
            settings.openPanelTab(2)
            verify(findChild(settings, "setting_thumbnail"))
            verify(findChild(settings, "setting_panelDesign"))
            verify(!findChild(settings, "setting_chartLines"))
            settings.openPanelTab(0)
            verify(findChild(settings, "setting_textStats"))
            tryVerify(() => findChild(settings, "setting_chartLines")?.visible)
            verify(findChild(settings, "setting_chartDetail"))
            for (const [key, selected] of [["iconVisibility",2],["graphVisibility",0]]) {
                const field = findChild(settings, "setting_" + key)
                const segments = findChild(field, "segmentedControl")
                compare(field.spec.options, ["On", "Active", "Off"])
                verify(findChild(segments, "segment_" + selected).highlighted)
            }
            for (const id of ["storage", "encoder", "network"]) {
                const row = findChild(settings, "setting_metric/" + id)
                verify(findChild(row, "setting_iconVisible/" + id))
                verify(findChild(row, "setting_graph/" + id))
            }
            compare(settings.columnCount, 1)
            settings.width = 1080
            compare(settings.columnCount, 2)
            wait(0)
            settings.width = 1440
            compare(settings.columnCount, 2)
            verify(findChild(settings, "sidebarNavigation"))
            settings.width = 600
            compare(settings.columnCount, 1)
            verify(findChild(settings, "compactNavigation"))
            for (const page of [Lookout.Settings.OverlayPage, Lookout.Settings.PanelsPage,
                                Lookout.Settings.PlacementPage, Lookout.Settings.AlertsPage,
                                Lookout.Settings.ShortcutsPage, Lookout.Settings.DockPage, Lookout.Settings.AboutPage]) {
                settings.page = page
                wait(0)
                verify(settings.implicitHeight > 0, settings.navigation[page])
            }
            settings.page = Lookout.Settings.OverlayPage
            verify(!findChild(settings, "setting_panelDesign"))
        }

        function test_panelDetailDisablesInapplicableControls() {
            const previous = api.settings
            const settings = createTemporaryObject(settingsComponent, fixture,
                {page:Lookout.Settings.PanelsPage, width:1080})
            function field(key, control) {
                return findChild(findChild(settings, "setting_" + key), control)
            }
            try {
                for (const detail of ["icons", "minimal", "full"]) {
                    api.settings = Object.assign({}, previous, {values:Object.assign({}, previous.values, {
                        panelPresentation:detail, thumbnail:true, chartLines:"dots", "graph/storage":2
                    })})
                    const full = detail === "full"
                    settings.openPanelTab(0)
                    const chart = field("chartLines", "segmentedControl")
                    verify(chart.visible)
                    compare(chart.enabled, full)
                    compare(field("graphVisibility", "segmentedControl").enabled, full)
                    compare(field("metric/storage", "setting_graph/storage").enabled, full)
                    compare(field("metric/storage", "setting_graph/storage").currentIndex, 2)
                    compare(field("metric/streaming", "setting_iconVisible/streaming").enabled, full)
                    verify(field("metric/storage", "setting_iconVisible/storage").enabled)
                    settings.openPanelTab(1)
                    compare(field("thumbnailPosition", "segmentedControl").enabled, detail !== "icons")
                    compare(field("showAlertIcon", "alertPreview").enabled, detail !== "icons")
                    compare(field("audioDbScale", "switchControl").enabled, full)
                }
            } finally {
                api.settings = previous
            }
        }

        function test_chooseVolumeLevelsSources() {
            const previous = api.settings
            api.settings = Object.assign({}, previous, {
                audioSources: [{id:"mic", name:"Microphone"}, {id:"desktop", name:"Desktop Audio"}],
                values: Object.assign({}, previous.values, {audioLevels:true, "audioSource/mic":true})
            })
            try {
                const settings = createTemporaryObject(settingsComponent, fixture, {page: Lookout.Settings.PanelsPage})
                settings.openPanelTab(1)
                verify(findChild(settings, "setting_audioLevels"))
                const mic = findChild(findChild(settings, "setting_audioSource/mic"), "switchControl")
                const desktop = findChild(findChild(settings, "setting_audioSource/desktop"), "switchControl")
                verify(mic.checked)
                verify(!desktop.checked)
                desktop.checked = true
                desktop.toggled()
                compare(api.lastKey, "audioSource/desktop")
                compare(api.lastValue, true)
            } finally {
                api.settings = previous
            }
        }

        function test_hoverSetting() {
            const settings = createTemporaryObject(settingsComponent, fixture, {page: Lookout.Settings.OverlayPage})
            const field = findChild(settings, "setting_hoverHideMode")
            verify(field && field.spec.kind === "choice")
            compare(field.spec.label, "Hide on hover")
            const control = findChild(field, "segmentedControl")
            compare(control.options, ["Off","Hovered panel","All panels"])
            for (const [index, mode] of [[1,"panel"],[2,"all"],[0,"off"]]) {
                mouseClick(findChild(control, "segment_" + index))
                compare(api.lastKey, "hoverHideMode")
                compare(api.lastValue, mode)
            }
        }
        function test_hiddenPointerSettings() {
            const previous = api.settings
            const settings = createTemporaryObject(settingsComponent, fixture, {page: Lookout.Settings.OverlayPage})
            const toggle = findChild(findChild(settings, "setting_hoverHiddenPointer"), "switchControl")
            const mode = findChild(findChild(settings, "setting_hoverHideMode"), "segmentedControl")
            verify(!toggle.enabled && !toggle.checked)
            api.applyEdits = true
            try {
                mouseClick(findChild(mode, "segment_2"))
                tryCompare(toggle, "enabled", true)
                mouseClick(toggle)
                tryVerify(() => api.settings.values.hoverHiddenPointer === true)
                mouseClick(findChild(mode, "segment_0"))
                tryCompare(toggle, "enabled", false)
                verify(toggle.checked)
                mouseClick(findChild(mode, "segment_1"))
                tryCompare(toggle, "enabled", true)
                verify(toggle.checked)
                mouseClick(toggle)
                tryVerify(() => api.settings.values.hoverHiddenPointer === false)
            } finally {
                api.applyEdits = false
                api.settings = previous
            }
        }
        function test_wideAndCompactLayout() {
            const settings = createTemporaryObject(settingsComponent, fixture, {width: 1440, height: 760})
            const scroll = findChild(settings, "settingsScroll")
            for (const width of [1440, 960, 600]) {
                settings.width = width
                settings.openPage(Lookout.Settings.DockPage)
                const preview = findChild(settings, "dockPreview")
                const list = findChild(settings, "dockButtonList")
                const rightEdge = () => preview.mapToItem(settings, preview.width, 0).x
                tryVerify(() => preview.width >= 280 && rightEdge() <= width)
                if (width >= 960)
                    compare(preview.y, list.y)
                else
                    verify(preview.y >= list.y + list.height)
            }
            settings.openPage(Lookout.Settings.PanelsPage)
            wait(0)
            const viewport = scroll.contentItem
            const contentTab = findChild(settings, "panelSection_1")
            mouseClick(contentTab)
            tryVerify(() => findChild(settings, "setting_thumbnailPosition"))
            compare(viewport.contentY, 0)
            mouseClick(findChild(settings, "settingsNav_Overlay"))
            tryCompare(settings, "page", Lookout.Settings.OverlayPage)
            mouseClick(findChild(settings, "settingsTab_" + Lookout.Settings.PlacementPage))
            tryCompare(settings, "page", Lookout.Settings.PlacementPage)
            verify(!findChild(settings, "panelOrderList"))
            const panelOrder = findChild(findChild(settings, "setting_panelOrderOpen"), "settingLink")
            panelOrder.forceActiveFocus()
            keyClick(Qt.Key_Space)
            tryVerify(() => findChild(settings, "panelOrderList")?.visible)
            mouseClick(findChild(settings, "settingsNav_Controls"))
            tryCompare(settings, "page", Lookout.Settings.DockPage)
            mouseClick(findChild(settings, "settingsTab_" + Lookout.Settings.ShortcutsPage))
            tryCompare(settings, "page", Lookout.Settings.ShortcutsPage)
            settings.openPage(Lookout.Settings.OverlayPage)
            compare(viewport.contentY, 0)
            settings.width = 1280
            settings.openPage(Lookout.Settings.PanelsPage)
            tryVerify(() => viewport.contentHeight <= viewport.height)
        }
        function test_updateControls() {
            const settings = createTemporaryObject(settingsComponent, fixture, {page: Lookout.Settings.AboutPage})
            wait(0)
            mouseClick(findChild(settings, "checkUpdates"))
            verify(api.updater.checked)
            mouseClick(findChild(settings, "installUpdate"))
            verify(api.updater.installed)
            compare(findChild(settings, "updatePatchNotes").text, "Example patch notes")
            const previous = api.updater.state
            const restart = findChild(settings, "restartObsForUpdate")
            verify(!restart.enabled && !api.updater.restartRequested)
            api.updater.state = Object.assign({}, previous, {canRestart: true})
            mouseClick(restart)
            mouseClick(findChild(settings, "installUpdate"))
            verify(api.updater.restartRequested)
            const progress = findChild(settings, "updateProgress")
            const percent = findChild(settings, "updatePercent")
            api.updater.state = Object.assign({}, previous, {busy: true, progress: 41, canInstall: false})
            verify(progress.visible && !progress.indeterminate)
            compare(percent.text, "41%")
            api.updater.state = Object.assign({}, api.updater.state, {progress: -1})
            verify(progress.indeterminate && !percent.visible)
            api.updater.state = Object.assign({}, previous, {queued: true, progress: 100, canInstall: false})
            verify(progress.visible && !findChild(settings, "installUpdate").visible)
            compare(percent.text, "100%")
            api.updater.state = previous
        }
        function test_aboutCurrentRelease() {
            const previous = api.settings
            const previousUpdate = api.updater.state
            api.settings = Object.assign({}, previous, {version: "1.0.0-rc.4", build: "internal-build"})
            api.updater.state = {status: "", canCheck: true, version: ""}
            const settings = createTemporaryObject(settingsComponent, fixture, {page: Lookout.Settings.AboutPage})
            compare(findChild(settings, "installedVersion").text, "lookout 1.0.0-rc.4")
            const notes = findChild(settings, "currentPatchNotes")
            verify(notes.visible)
            compare(notes.text, api.releaseNotes)
            const guide = findChild(settings, "lookoutGuide")
            verify(guide.visible)
            verify(findChild(settings, "captureHelp").text.includes("Windows 10 (1903 and up)"))
            verify(findChild(settings, "checkUpdates").visible)
            verify(!findChild(settings, "installUpdate").visible)
            api.updater.state = {status: "lookout is up to date.", canCheck: true, version: ""}
            compare(notes.text, api.releaseNotes)
            api.settings = previous
            api.updater.state = previousUpdate
        }

        function test_thumbnailAlertPreview() {
            const settings = createTemporaryObject(settingsComponent, fixture, {page: Lookout.Settings.PanelsPage})
            verify(settings)
            settings.openPanelTab(1)
            const field = findChild(settings, "setting_showAlertIcon")
            verify(field)
            const button = findChild(field, "alertPreview")
            verify(button && button.enabled && button.visible)
            compare(button.text, "Preview")
            button.clicked()
            compare(api.lastAction, "previewThumbnailAlert")
            const previous = api.settings
            api.settings = Object.assign({}, previous, {thumbnailAlertPreview: true})
            compare(button.text, "Stop")
            api.settings = previous
        }

        function test_thumbnailPlacementOnPanels() {
            const previous = api.settings
            const settings = createTemporaryObject(settingsComponent, fixture, {page: Lookout.Settings.PanelsPage})
            verify(settings)
            settings.openPanelTab(1)
            const panels = findChild(findChild(settings, "setting_thumbnailPosition"), "segmentedControl")
            compare(panels.currentText, "Above")
            api.applyEdits = true
            const left = findChild(panels, "segment_2")
            left.forceActiveFocus()
            keyClick(Qt.Key_Right)
            tryVerify(() => api.settings.values.thumbnailPosition === 3)
            settings.page = Lookout.Settings.PlacementPage
            verify(!findChild(settings, "setting_thumbnailPosition"))
            settings.page = Lookout.Settings.PanelsPage
            const restored = findChild(findChild(settings, "setting_thumbnailPosition"), "segmentedControl")
            compare(restored.currentText, "Right")
            api.applyEdits = false
            api.settings = previous
        }

        function test_transitionPreview() {
            const settings = createTemporaryObject(settingsComponent, fixture, {page:Lookout.Settings.OverlayPage})
            verify(settings)
            const row = findChild(settings, "setting_panelTransition")
            const button = findChild(row, "transitionPreview")
            verify(button && button.visible && button.enabled)
            button.clicked()
            compare(api.lastAction, "previewTransition")
            const previous = api.settings
            api.settings = Object.assign({}, previous, {transitionPreview: true})
            verify(!button.enabled)
            api.settings = previous
        }

        function test_followObsDisablesAppearance() {
            const settings = createTemporaryObject(settingsComponent, fixture,
                {page: Lookout.Settings.PanelsPage, width: 1440})
            verify(settings)
            settings.openPanelTab(2)
            const field = findChild(settings, "setting_logoTheme")
            verify(field)
            const previous = api.settings
            api.settings = Object.assign({}, previous, {values: {panelDesign: "obs", logoTheme: 1}})
            verify(field.spec.disabled)
            verify(field.spec.note.includes("Following OBS (Dark)"))
            compare(field.current, 1)
            const colors = findChild(findChild(settings, "setting_panelDesign"), "choiceControl")
            const appearance = findChild(field, "segmentedControl")
            api.applyEdits = true
            colors.activated(3)
            tryCompare(appearance, "enabled", true)
            compare(field.current, 1)
            mouseClick(findChild(appearance, "segment_2"))
            tryVerify(() => api.settings.values.logoTheme === 2)
            colors.activated(api.settings.themeIds.indexOf("monochrome"))
            tryCompare(colors, "currentText", "Black & White")
            compare(field.current, 2)
            colors.activated(0)
            tryCompare(appearance, "enabled", false)
            compare(field.current, 2)
            api.applyEdits = false
            api.settings = previous
        }

        function test_settingsColorsFollowLivePanelPalette() {
            const previous = api.settings
            const settings = createTemporaryObject(settingsComponent, fixture, {width:1128})
            const palettes = [
                {id:"cobalt", dark:true, top:"#1f3264", bottom:"#101c43", text:"#f0f4ff", accent:"#a5c5ff"},
                {id:"cobalt", dark:false, top:"#edf1ff", bottom:"#dce6ff", text:"#182744", accent:"#244eb4"},
                {id:"monochrome", dark:false, top:"#ffffff", bottom:"#ffffff", text:"#151515", accent:"#242424"},
                {id:"obs", dark:true, top:"#15191e", bottom:"#15191e", text:"#f3f6fa", accent:"#98bbeb"}
            ]
            try {
                for (const tone of palettes) {
                    const saved = {panelDesign:tone.id, logoTheme:tone.dark ? 2 : 1, thumbnail:true}
                    api.settings = Object.assign({}, previous, {dark:true, panelPalette:tone,
                        values:Object.assign({}, previous.values, saved)})
                    settings.openPage(Lookout.Settings.PanelsPage)
                    settings.openPanelTab(2)
                    compare(settings.pageColor, Qt.color(tone.top))
                    compare(settings.ink, Qt.color(tone.text))
                    compare(settings.darkAppearance, tone.dark)
                    const thumbnail = findChild(findChild(settings, "setting_thumbnail"), "switchControl")
                    compare(thumbnail.chrome.switchOn, Qt.color(tone.accent))
                    compare(thumbnail.chrome.control, settings.chrome.control)
                    settings.openPage(Lookout.Settings.DockPage)
                    const dockChoice = findChild(settings, "dockLabelMode")
                    compare(dockChoice.chrome.selected, settings.chrome.selected)
                    settings.openPage(Lookout.Settings.AboutPage)
                    const update = findChild(settings, "installUpdate")
                    compare(update.chrome.primary, Qt.color(tone.accent))
                    if (snapshotDirectory && tone.id === "cobalt") {
                        settings.openPage(Lookout.Settings.PanelsPage)
                        settings.openPanelTab(2)
                        settings.width = tone.dark ? 1128 : 600
                        let saved = false
                        const path = snapshotDirectory + "/settings-cobalt-" + (tone.dark ? "dark" : "light") + ".png"
                        verify(settings.grabToImage(result => { saved = result.saveToFile(path) }))
                        tryVerify(() => saved)
                    }
                }
            } finally {
                api.settings = previous
            }
        }

        function test_effectEditsKeepAppearanceSelection() {
            const previous = api.settings
            api.settings = Object.assign({}, previous, {values: {
                panelDesign: "celadon", logoTheme: 2, backgroundOpacity: 100, blurAmount: 0
            }})
            const settings = createTemporaryObject(settingsComponent, fixture,
                {page: Lookout.Settings.PanelsPage, width: 1440})
            verify(settings)
            settings.openPanelTab(2)
            const row = findChild(settings, "setting_logoTheme")
            const choice = findChild(row, "segmentedControl")
            verify(choice)
            tryCompare(choice, "currentIndex", 2)
            api.applyEdits = true
            const edits = [["backgroundOpacity", "25", 1, "Light"], ["backgroundOpacity", "50", 2, "Dark"]]
            for (const [key, amount, theme, label] of edits) {
                const editor = findChild(findChild(settings, "setting_" + key), "numberControl").contentItem
                editor.forceActiveFocus()
                editor.selectAll()
                for (const digit of amount)
                    keyClick(Qt.Key_0 + Number(digit))
                mouseClick(findChild(choice, "segment_" + theme))
                tryVerify(() => api.settings.values[key] === Number(amount))
                tryCompare(choice, "currentIndex", theme)
                compare(choice.currentText, label)
            }
            api.applyEdits = false
            api.settings = previous
        }

        function test_customScaleCanBeEditedFromPreset() {
            const previous = api.settings
            api.settings = Object.assign({}, previous, {values: {panelScale: 1, customSizePercent: 86}})
            const settings = createTemporaryObject(settingsComponent, fixture, {page: Lookout.Settings.PlacementPage})
            verify(settings)
            const row = findChild(settings, "setting_customSizePercent")
            const spin = findChild(row, "numberControl")
            verify(spin.enabled && row.opacity < 1)
            const editor = spin.contentItem
            mouseClick(editor)
            tryCompare(row, "opacity", 1)
            compare(api.settings.values.panelScale, 1)
            api.applyEdits = true
            editor.selectAll()
            keyClick(Qt.Key_9)
            keyClick(Qt.Key_2)
            keyClick(Qt.Key_Return)
            tryVerify(() => api.settings.values.customSizePercent === 92 && api.settings.values.panelScale === 4)
            settings.forceActiveFocus()
            compare(row.opacity, 1)
            api.applyEdits = false
            api.settings = previous
        }

        function test_dockSwitchesAndDrag() {
            const previous = api.settings
            const settings = createTemporaryObject(settingsComponent, fixture, {page: Lookout.Settings.DockPage})
            verify(settings)
            const first = findChild(settings, "dockButton_settings")
            const last = findChild(settings, "dockButton_hide")
            const available = findChild(settings, "dockButton_thumbnail")
            verify(first.parent === last.parent && last.parent === available.parent)
            verify(first.y < last.y && last.y < available.y)
            const source = findChild(first, "dockDragHandle")
            const destination = findChild(last, "dockDragHandle")
            verify(source.visible && destination.visible && !findChild(available, "dockDragHandle").visible)
            const point = destination.mapToItem(source, destination.width / 2, destination.height / 2)
            mouseDrag(source, source.width / 2, source.height / 2,
                      0, point.y - source.height / 2)
            compare(api.lastAction, "dockButton")
            compare(api.lastKey, "settings")
            compare(api.lastValue, 2)
            const enabled = findChild(first, "dockButtonSwitch")
            const disabled = findChild(available, "dockButtonSwitch")
            const originalY = first.y
            verify(enabled.checked && !disabled.checked)
            mouseClick(enabled)
            compare(api.lastValue, "remove")
            compare(api.lastKey, "settings")
            api.settings = Object.assign({}, previous, {dockOrder: ["show", "hide"]})
            compare(findChild(settings, "dockButton_settings"), first)
            compare(first.y, originalY)
            verify(!enabled.checked && !source.visible)
            mouseClick(disabled)
            compare(api.lastValue, "add")
            compare(api.lastKey, "thumbnail")
            const mode = findChild(settings, "dockLabelMode")
            compare(mode.currentText, "Icons only")
            mode.activated(1)
            compare(api.lastAction, "dockLabels")
            compare(api.lastValue, true)
            api.settings = Object.assign({}, previous, {dockLabels: true,
                dockOrder: ["hide", "thumbnail", "settings", "show"],
                dockButtonOrder: ["hide", "thumbnail", "settings", "show"]})
            compare(mode.currentText, "Icons and labels")
            const newlyEnabled = findChild(settings, "dockButton_thumbnail")
            verify(findChild(newlyEnabled, "dockDragHandle").visible)
            tryVerify(() => findChild(settings, "dockButton_hide").y < newlyEnabled.y &&
                            newlyEnabled.y < findChild(settings, "dockButton_settings").y)
            api.settings = previous
        }

        function test_dockLegacyButtonsAndReorder() {
            const previous = api.settings
            api.settings = Object.assign({}, previous, {
                dockOptions:[{id:"togglePanels",label:"Toggle panels",icon:"show"},
                             {id:"showPanels",label:"Show panels",icon:"show"},
                             {id:"hidePanels",label:"Hide panels",icon:"hide"},
                             {id:"panelControls",label:"Panels",icon:"stats"},
                             {id:"lookoutSettings",label:"Settings",icon:"settings"}],
                dockOrder:["togglePanels","hidePanels","lookoutSettings"],
                dockButtonOrder:["togglePanels","showPanels","hidePanels","panelControls","lookoutSettings"]
            })
            try {
                const settings = createTemporaryObject(settingsComponent, fixture, {page:Lookout.Settings.DockPage})
                const toggle = findChild(settings, "dockButton_togglePanels")
                const hide = findChild(settings, "dockButton_hidePanels")
                verify(toggle.visible && hide.visible)
                verify(!findChild(settings, "dockButton_showPanels").visible)
                verify(!findChild(settings, "dockButton_panelControls").visible)
                const source = findChild(toggle, "dockDragHandle")
                const destination = findChild(hide, "dockDragHandle")
                const point = destination.mapToItem(source, destination.width / 2, destination.height / 2)
                mouseDrag(source, source.width / 2, source.height / 2, 0, point.y - source.height / 2)
                compare(api.lastKey, "togglePanels")
                compare(api.lastValue, 2)
                source.forceActiveFocus()
                keyClick(Qt.Key_Down)
                compare(api.lastValue, 2)
                api.settings = Object.assign({}, api.settings, {dockOrder:["togglePanels","lookoutSettings"]})
                verify(!hide.visible)
            } finally {
                api.settings = previous
            }
        }

        function test_panelOrderDragAndKeyboard() {
            const previous = api.settings
            api.settings = Object.assign({}, previous, {
                panelOptions: [{id: "stats", label: "Text stats", icon: "stats"},
                               {id: "alert", label: "Alerts", icon: "alerts"},
                               {id: "thumbnail", label: "Thumbnail", icon: "thumbnail"}],
                panelOrder: ["stats", "alert", "thumbnail"]})
            const settings = createTemporaryObject(panelOrderComponent, fixture)
            verify(settings)
            const first = findChild(settings, "panelOrder_stats")
            const last = findChild(settings, "panelOrder_thumbnail")
            const source = findChild(first, "panelDragHandle")
            const target = findChild(last, "panelDragHandle")
            verify(source.visible && target.visible)
            verify(!findChild(first, "dockButtonSwitch").visible)
            const point = target.mapToItem(source, target.width / 2, target.height / 2)
            mouseDrag(source, source.width / 2, source.height / 2, 0, point.y - source.height / 2)
            compare(api.lastAction, "panelOrder")
            compare(api.lastKey, "stats")
            compare(api.lastValue, 2)
            source.forceActiveFocus()
            keyClick(Qt.Key_Down)
            compare(api.lastValue, "down")
            verify(!findChild(first, "panelOrder_up"))
            mouseClick(findChild(settings, "resetPanelOrder"))
            compare(api.lastValue, "reset")
            api.settings = previous
        }

        function test_chartModes() {
            const graph = createTemporaryObject(graphComponent, fixture)
            verify(graph && graph.hasPlot)
            for (const lines of ["area", "columns", "dots"]) {
                graph.scene = {design: "obs", chartLines: lines, chartDetail: 0, text: "#ffffff", top: "#292929"}
                verify(!graph.mini && !graph.minimal)
                graph.scene = {design: "obs", chartLines: lines, chartDetail: 1, text: "#141414", top: "#eeeeee"}
                verify(graph.minimal)
                wait(0)
            }
            graph.model = Object.assign({}, graph.model, {compact: true})
            verify(graph.mini)
            const points = graph.model.series[0].points
            const dots = graph.geometry(points, 100, 100, 0, 1)
            compare(dots.marks.match(/M /g).length, 2)
            verify(dots.latest)
            graph.scene = {chartLines:"area"}
            const area = graph.geometry([[0,30],[.2,50],[.4,null],[.6,30],[1,80]], 100, 60, 0, 1)
            compare(area.stroke.match(/M /g).length, 2)
            compare(area.fill.match(/Z /g).length, 2)
            graph.scene = {chartLines:"columns"}
            const columns = graph.geometry([[0,30],[.02,70],[.9,40]], 100, 60, 0, 1)
            compare(columns.marks.match(/M /g).length, 2)
            compare(columns.latest, null)
        }
    }
}
