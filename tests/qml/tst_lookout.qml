import QtQuick
import QtTest
import "qrc:/quick" as Lookout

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
            values: {thumbnail: false, showAlertIcon: false, textStats: true,
                     iconVisibility: 2, graphVisibility: 0},
            statLabels: {storage: "Disk space available", encoder: "Skipped frames due to encoding lag",
                         network: "Dropped Frames (Network)"},
            monitors: ["Display"],
            presets: ["Gaming"],
            shortcuts: ["Ctrl+F1"],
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
            dark: true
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

        function test_saveSettingsSnapshots() {
            if (!snapshotDirectory)
                skip("Enable snapshots in the QA runner to save settings images")
            const previous = api.settings
            const previousUpdate = api.updater.state
            const cards = [["thumbnail","Thumbnail","thumbnail"],["alert","Alerts","alerts"],["active-icons","Icons","layout"],
                ["stats","Text stats","stats"],["bitrate","Bitrate graph","graphs"],["replay","Replay Buffer graph","replay"],
                ["disk","Disk space graph","storage"],["encoder","Skipped frames graph","encoder"],["network","Dropped frames graph","network"],
                ["cpu","CPU usage graph","cpu"],["memory","Memory usage graph","memory"],["disk-time","Disk full in graph","disk-time"]]
            const values = Object.assign({}, previous.values, {thumbnail:true, thumbnailPosition:0, showAlertIcon:true, panelMode:1,
                panelDesign:"obs", panelTransition:"fade", backgroundOpacity:75, blurAmount:30, chartLines:"area", graphWindow:300,
                panelScale:1, customSizePercent:100, panelWidth:320, thumbnailWidth:280, offsetX:24, offsetY:24, cardSpacing:8,
                snapDistance:6, snapCards:true, snapScreen:true, storage:true, storageWarningPercent:10, lifecycle:true, encoder:true,
                network:true, glowEnabled:true, glowWarningColor:"#e8b83c", glowCriticalColor:"#e65465", glowIntensity:100,
                glowSpread:24, glowSpeed:1})
            for (const id of ["recording","streaming","camera","replay","storage","encoder","network","bitrate","cpu","memory","disk-time"]) {
                values["iconVisible/"+id] = true
                values["graph/"+id] = 2
            }
            api.settings = Object.assign({}, previous, {values:values, version:"1.0.0-rc.8", overlayStatus:"Panels enabled",
                captureStatus:"Windows capture exclusion is on", editing:true, hasPreview:true, alertPreviewTitle:"Low free space",
                canUndoPanelOrder:true, panelOptions:cards.map(c=>({id:c[0],label:c[1],icon:c[2]})), panelOrder:cards.map(c=>c[0])})
            api.updater.state = {status:"Downloading update…", busy:true, progress:41, canRestart:true,
                version:"Example update", notes:"Example patch notes"}
            const settings = createTemporaryObject(settingsComponent, fixture, {width: 1440})
            verify(settings)
            for (const compact of [false,true]) {
                settings.width = compact ? 600 : 1440
                settings.height = compact ? 760 : 820
                api.settings = Object.assign({}, api.settings, {dark:!compact,
                    palette:compact ? {background:"#eef0f3",accent:"#24588f"} : {background:"#23262c",accent:"#2d63ab"}})
                for (let page = 0; page < settings.navigation.length; ++page) {
                    settings.openPage(page)
                    wait(0)
                    const path = snapshotDirectory + (compact ? "/compact-" : "/settings-") + settings.navigation[page].toLowerCase() + ".png"
                    let saved = false
                    verify(settings.grabToImage(result => { saved = result.saveToFile(path) }))
                    tryVerify(() => saved, 2000, path)
                }
            }
            api.settings = previous
            api.updater.state = previousUpdate
        }

        function test_settingsPages() {
            const settings = createTemporaryObject(settingsComponent, fixture)
            verify(settings)
            compare(settings.navigation, ["Overlay", "Panels", "Placement", "Alerts", "Shortcuts", "Dock", "About"])
            for (let page = 0; page < settings.navigation.length; ++page) {
                settings.page = page
                wait(0)
                verify(settings.implicitHeight > 0, settings.navigation[page])
            }
            settings.page = Lookout.Settings.AlertsPage
            verify(findChild(settings, "setting_glowWarningColor").spec.disabled)
            verify(findChild(settings, "setting_previewGlow"))
            settings.width = 800
            settings.page = Lookout.Settings.PanelsPage
            compare(settings.navigation[1], "Panels")
            compare(settings.sections[0].title, "Metrics")
            verify(findChild(settings, "setting_thumbnail"))
            compare(settings.sections[1].title, "Thumbnail")
            verify(!findChild(settings, "setting_presentation"))
            verify(findChild(settings, "setting_textStats"))
            verify(findChild(settings, "setting_chartLines"))
            verify(findChild(settings, "setting_chartDetail"))
            const iconVisibility = findChild(findChild(settings, "setting_iconVisibility"), "choiceControl")
            const graphVisibility = findChild(findChild(settings, "setting_graphVisibility"), "choiceControl")
            compare(iconVisibility.currentText, "Off")
            compare(graphVisibility.currentText, "On")
            for (const control of [iconVisibility, graphVisibility])
                compare(control.model, ["On", "Active", "Off"])
            for (const id of ["storage", "encoder", "network"]) {
                const row = findChild(settings, "setting_metric/" + id)
                verify(findChild(row, "setting_iconVisible/" + id))
                verify(findChild(row, "setting_graph/" + id))
            }
            verify(settings.sections[4].panelOrder)
            verify(findChild(settings, "setting_panelDesign"))
            compare(settings.columnCount, 1)
            settings.width = 1080
            compare(settings.columnCount, 2)
            wait(0)
            settings.width = 1440
            compare(settings.columnCount, 3)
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

        function test_hoverSetting() {
            const settings = createTemporaryObject(settingsComponent, fixture, {page: Lookout.Settings.OverlayPage})
            const field = findChild(settings, "setting_hideOnHover")
            verify(field && field.spec.kind === "toggle")
            compare(field.spec.label, "Fade hovered panel")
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
            const viewport = scroll.contentItem
            tryVerify(() => viewport.contentHeight > viewport.height)
            viewport.contentY = viewport.contentHeight - viewport.height
            verify(viewport.contentY > 0)
            const order = findChild(settings, "panelOrderList")
            tryVerify(() => order.mapToItem(viewport, 0, 0).y < viewport.height)
            settings.openPage(Lookout.Settings.OverlayPage)
            compare(viewport.contentY, 0)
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
            const panels = findChild(findChild(settings, "setting_thumbnailPosition"), "choiceControl")
            compare(panels.currentText, "Above metrics")
            api.applyEdits = true
            panels.activated(3)
            tryVerify(() => api.settings.values.thumbnailPosition === 3)
            settings.page = Lookout.Settings.PlacementPage
            verify(!findChild(settings, "setting_thumbnailPosition"))
            settings.page = Lookout.Settings.PanelsPage
            const restored = findChild(findChild(settings, "setting_thumbnailPosition"), "choiceControl")
            compare(restored.currentText, "Right of metrics")
            api.applyEdits = false
            api.settings = previous
        }

        function test_transitionPreview() {
            const settings = createTemporaryObject(settingsComponent, fixture)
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
            const field = findChild(settings, "setting_logoTheme")
            verify(field)
            const previous = api.settings
            api.settings = Object.assign({}, previous, {values: {panelDesign: "obs", logoTheme: 1}})
            verify(field.spec.disabled)
            verify(field.spec.note.includes("Following OBS (Dark)"))
            compare(field.current, 1)
            const colors = findChild(findChild(settings, "setting_panelDesign"), "choiceControl")
            const appearance = findChild(field, "choiceControl")
            api.applyEdits = true
            colors.activated(3)
            tryCompare(appearance, "enabled", true)
            compare(field.current, 1)
            appearance.activated(2)
            tryVerify(() => api.settings.values.logoTheme === 2)
            colors.activated(0)
            tryCompare(appearance, "enabled", false)
            compare(field.current, 2)
            api.applyEdits = false
            api.settings = previous
        }

        function test_effectEditsKeepAppearanceSelection() {
            const previous = api.settings
            api.settings = Object.assign({}, previous, {values: {
                panelDesign: "minimal", logoTheme: 2, backgroundOpacity: 100, blurAmount: 0
            }})
            const settings = createTemporaryObject(settingsComponent, fixture,
                {page: Lookout.Settings.PanelsPage, width: 1440})
            verify(settings)
            const row = findChild(settings, "setting_logoTheme")
            const choice = findChild(row, "choiceControl")
            verify(choice)
            tryCompare(choice, "currentIndex", 2)
            api.applyEdits = true
            const edits = [["backgroundOpacity", "25", 1, "Light"], ["blurAmount", "50", 2, "Dark"]]
            for (const [key, amount, theme, label] of edits) {
                const editor = findChild(findChild(settings, "setting_" + key), "numberControl").contentItem
                editor.forceActiveFocus()
                editor.selectAll()
                for (const digit of amount)
                    keyClick(Qt.Key_0 + Number(digit))
                mouseClick(choice)
                tryCompare(choice.popup, "opened", true)
                tryVerify(() => api.settings.values[key] === Number(amount))
                const option = choice.popup.contentItem.itemAtIndex(theme)
                verify(option)
                mouseClick(option)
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
            compare(mode.currentText, "Icons and text labels")
            const newlyEnabled = findChild(settings, "dockButton_thumbnail")
            verify(findChild(newlyEnabled, "dockDragHandle").visible)
            tryVerify(() => findChild(settings, "dockButton_hide").y < newlyEnabled.y &&
                            newlyEnabled.y < findChild(settings, "dockButton_settings").y)
            api.settings = previous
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
            mouseClick(findChild(settings, "resetPanelOrder"))
            compare(api.lastValue, "reset")
            api.settings = previous
        }

        function test_chartModes() {
            const graph = createTemporaryObject(graphComponent, fixture)
            verify(graph && graph.hasPlot)
            for (const lines of ["line", "area", "stepped", "grid"]) {
                graph.scene = {design: "obs", chartLines: lines, chartDetail: 0, text: "#ffffff", top: "#292929"}
                verify(!graph.mini && !graph.minimal)
                graph.scene = {design: "obs", chartLines: lines, chartDetail: 1, text: "#141414", top: "#eeeeee"}
                verify(graph.minimal)
                wait(0)
            }
            graph.model = Object.assign({}, graph.model, {compact: true})
            verify(graph.mini)
            const points = graph.model.series[0].points
            compare(graph.tracePath(points, 100, 100, false).match(/M /g).length, 2)
        }
    }
}
