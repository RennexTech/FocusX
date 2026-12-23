import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FocusX

Item {
    id: page
    readonly property var themeNames: ["Cyber Blue", "Matrix", "Dracula", "Nord", "Synthwave", "Midnight", "Mono", "Light", "Cream", "Mint", "Paper"]
    readonly property var accents: ["", "#00E5FF", "#448AFF", "#00E676", "#FF4FD8", "#BD93F9", "#FF1744", "#FFFFFF"]

    Flickable {
        anchors.fill: parent
        contentWidth: width; contentHeight: col.implicitHeight + 56
        clip: true; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }
        ColumnLayout {
            id: col
            x: 28; y: 28; width: Math.min(parent.width - 56, 900); spacing: 18
            RowLayout {
                Layout.fillWidth: true
                Text { Layout.fillWidth: true; text: "Settings"; color: Theme.text; font.pixelSize: 26; font.bold: true; font.family: Theme.fontUi }
                FxButton { text: "Reset to defaults"; flat: true; enabled: !pomo.hardcoreActive; onClicked: settings.resetDefaults() }
            }

            Rectangle {
                visible: pomo.hardcoreActive
                Layout.fillWidth: true; Layout.preferredHeight: 52; radius: 12
                color: Theme.alpha(Theme.bad, 0.15); border.color: Theme.bad
                Text { anchors.centerIn: parent; text: "HARDCORE DAY is on: timer, discipline, sleep and clock settings are locked for " + pomo.hardcoreLeft; color: Theme.text; font.pixelSize: 14; font.bold: true }
            }

            // ------------------------------------------------ discipline
            Card {
                Layout.fillWidth: true; title: "DISCIPLINE"; enabled: !pomo.hardcoreActive; opacity: enabled ? 1 : 0.5
                FxChips {
                    model: [{label: "Hardcore", value: "hardcore"}, {label: "Chill", value: "chill"}, {label: "Zen", value: "zen"}, {label: "Custom", value: "custom"}]
                    current: settings.mode
                    onPicked: function(v) { if (v !== "custom") settings.applyMode(v) }
                }
                SettingRow { title: "Lock keyboard on breaks"; FxSwitch { checked: settings.lockKeyboard; onToggled: function(v) { settings.lockKeyboard = v } } }
                SettingRow { title: "Lock mouse on breaks"; FxSwitch { checked: settings.lockMouse; onToggled: function(v) { settings.lockMouse = v } } }
                SettingRow { title: "Black screen on breaks"; desc: "Full-screen overlay on every monitor"; FxSwitch { checked: settings.blackout; onToggled: function(v) { settings.blackout = v } } }
                SettingRow { title: "Allow hold-to-skip on the break screen"; desc: "Only useful when the mouse is not locked"; FxSwitch { checked: settings.allowSkip; onToggled: function(v) { settings.allowSkip = v } } }
                SettingRow { title: "Skip button hold time"; FxStepper { from: 1; to: 15; value: settings.skipHoldSec; suffix: " s"; onEdited: function(v) { settings.skipHoldSec = v } } }
                SettingRow { title: "Close Task Manager while locked"; desc: "Windows only"; FxSwitch { checked: settings.killTaskMgr; onToggled: function(v) { settings.killTaskMgr = v } } }
                SettingRow { title: "Breathing circle on the break screen"; FxSwitch { checked: settings.breathing; onToggled: function(v) { settings.breathing = v } } }
            }

            // ------------------------------------------------ timer
            Card {
                Layout.fillWidth: true; title: "TIMER"; enabled: !pomo.hardcoreActive; opacity: enabled ? 1 : 0.5
                SettingRow { title: "Focus length"; FxStepper { from: 1; to: 240; step: 5; value: settings.workMin; suffix: " min"; onEdited: function(v) { settings.workMin = v } } }
                SettingRow { title: "Break length"; FxStepper { from: 5; to: 3600; step: 15; value: settings.breakSec; suffix: " s"; onEdited: function(v) { settings.breakSec = v } } }
                SettingRow { title: "Long break every N sessions"; desc: "0 = never, one break length only"; FxStepper { from: 0; to: 12; value: settings.longBreakEvery; onEdited: function(v) { settings.longBreakEvery = v } } }
                SettingRow { title: "Long break length"; FxStepper { from: 1; to: 60; step: 5; value: settings.longBreakMin; suffix: " min"; onEdited: function(v) { settings.longBreakMin = v } } }
                SettingRow { title: "Warning beep before break"; desc: "Seconds before the break starts (0 = off)"; FxStepper { from: 0; to: 120; step: 5; value: settings.warnSec; suffix: " s"; onEdited: function(v) { settings.warnSec = v } } }
                SettingRow { title: "Start the next focus automatically after a break"; FxSwitch { checked: settings.autoNext; onToggled: function(v) { settings.autoNext = v } } }
                SettingRow { title: "Auto-start focus when the app opens"; FxSwitch { checked: settings.autoRun; onToggled: function(v) { settings.autoRun = v } } }
                SettingRow { title: "Auto-start delay"; FxStepper { from: 0; to: 60; value: settings.autoRunSec; suffix: " s"; onEdited: function(v) { settings.autoRunSec = v } } }
                SettingRow { title: "Daily goal"; desc: "Sessions per day"; FxStepper { from: 1; to: 30; value: settings.dailyGoal; onEdited: function(v) { settings.dailyGoal = v } } }
            }

            // ------------------------------------------------ appearance
            Card {
                Layout.fillWidth: true; title: "LOOK"
                Text { text: "Theme"; color: Theme.text; font.pixelSize: 14 }
                Flow {
                    Layout.fillWidth: true; spacing: 10
                    Repeater {
                        model: page.themeNames
                        delegate: Rectangle {
                            required property string modelData
                            readonly property var tt: Theme.themes[modelData]
                            width: 118; height: 64; radius: 12; color: tt.bg
                            border.color: settings.theme === modelData ? Theme.accent : Theme.line; border.width: settings.theme === modelData ? 3 : 1
                            Row { anchors.left: parent.left; anchors.leftMargin: 10; anchors.top: parent.top; anchors.topMargin: 10; spacing: 4
                                Repeater { model: [tt.accent, tt.accent2, tt.good, tt.bad]; delegate: Rectangle { required property string modelData; width: 14; height: 14; radius: 7; color: modelData } } }
                            Text { anchors.left: parent.left; anchors.leftMargin: 10; anchors.bottom: parent.bottom; anchors.bottomMargin: 8; text: modelData; color: tt.text; font.pixelSize: 12; font.bold: true }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: settings.theme = modelData }
                        }
                    }
                }
                ColorPick { title: "Accent color"; value: settings.accent; presets: page.accents.slice(1); onPicked: function(v) { settings.accent = v } }
                SettingRow { title: "Interface scale"; FxSlider { from: 80; to: 150; stepSize: 5; value: settings.uiScale; onEdited: function(v) { settings.uiScale = v } } }
                SettingRow { title: "Break screen size"; FxSlider { from: 50; to: 140; stepSize: 5; value: settings.overlayScale; onEdited: function(v) { settings.overlayScale = v } } }
                SettingRow { title: "Jokes, tips and memes"; desc: "On the break screen and in the Lounge"; FxSwitch { checked: settings.funOn; onToggled: function(v) { settings.funOn = v } } }
            }

            // ------------------------------------------------ analog clock
            Card {
                Layout.fillWidth: true; title: "ANALOG CLOCK"
                RowLayout {
                    Layout.fillWidth: true; spacing: 20
                    AnalogClock { Layout.preferredWidth: 190; Layout.preferredHeight: 190
                        style: settings.clockStyle; numbers: settings.clockNumbers; ticks: settings.clockTicks; seconds: settings.clockSeconds
                        smooth: settings.clockSmooth; showDate: settings.clockDate; ring: settings.clockRing; digital: settings.clockDigital
                        ringFrac: 0.65; dateText: timeSrc.dateText(); digitalText: timeSrc.timeText(false, settings.clock24h) }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 8
                        FxChips {
                            model: [{label: "Classic", value: "classic"}, {label: "Minimal", value: "minimal"}, {label: "Roman", value: "roman"}, {label: "Neon", value: "neon"}, {label: "Mono", value: "mono"}]
                            current: settings.clockStyle; onPicked: function(v) { settings.clockStyle = v }
                        }
                        SettingRow { title: "Numbers"; FxSwitch { checked: settings.clockNumbers; onToggled: function(v) { settings.clockNumbers = v } } }
                        SettingRow { title: "Tick marks"; FxSwitch { checked: settings.clockTicks; onToggled: function(v) { settings.clockTicks = v } } }
                        SettingRow { title: "Second hand"; FxSwitch { checked: settings.clockSeconds; onToggled: function(v) { settings.clockSeconds = v } } }
                        SettingRow { title: "Smooth sweep"; FxSwitch { checked: settings.clockSmooth; onToggled: function(v) { settings.clockSmooth = v } } }
                        SettingRow { title: "Date on the face"; FxSwitch { checked: settings.clockDate; onToggled: function(v) { settings.clockDate = v } } }
                        SettingRow { title: "Pomodoro progress ring"; FxSwitch { checked: settings.clockRing; onToggled: function(v) { settings.clockRing = v } } }
                        SettingRow { title: "Digital time on the face"; FxSwitch { checked: settings.clockDigital; onToggled: function(v) { settings.clockDigital = v } } }
                        SettingRow { title: "24-hour time"; FxSwitch { checked: settings.clock24h; onToggled: function(v) { settings.clock24h = v } } }
                        SettingRow { title: "Face border"; FxSwitch { checked: settings.clockBorder; onToggled: function(v) { settings.clockBorder = v } } }
                        SettingRow { title: "Number size"; FxSlider { from: 60; to: 150; stepSize: 5; value: settings.clockNumScale; onEdited: function(v) { settings.clockNumScale = v } } }
                        SettingRow { title: "Hand thickness"; FxSlider { from: 50; to: 200; stepSize: 5; value: settings.clockHandScale; onEdited: function(v) { settings.clockHandScale = v } } }
                    }
                }
                ColorPick { title: "Face color"; value: settings.clockFaceColor; presets: ["#0A0A0A", "#1A1A1A", "#101A2E", "#0F2A1E", "#2A1034", "#FFFFFF", "#F6EFDF", "#E8F0FF"]; onPicked: function(v) { settings.clockFaceColor = v } }
                ColorPick { title: "Number color"; value: settings.clockNumColor; onPicked: function(v) { settings.clockNumColor = v } }
                ColorPick { title: "Hour + minute hands"; value: settings.clockHandColor; onPicked: function(v) { settings.clockHandColor = v } }
                ColorPick { title: "Second hand"; value: settings.clockSecColor; onPicked: function(v) { settings.clockSecColor = v } }
                ColorPick { title: "Tick marks"; value: settings.clockTickColor; onPicked: function(v) { settings.clockTickColor = v } }
            }

            // ------------------------------------------------ floating windows
            Card {
                Layout.fillWidth: true; title: "FLOATING CLOCK"
                SettingRow { title: "Show floating analog clock"; FxSwitch { checked: settings.fcOn; onToggled: function(v) { settings.fcOn = v } } }
                SettingRow { title: "Always on top"; FxSwitch { checked: settings.fcOnTop; onToggled: function(v) { settings.fcOnTop = v } } }
                SettingRow { title: "Click-through"; desc: "Mouse passes through it. Turn it off here to grab it again."; FxSwitch { checked: settings.fcClickThrough; onToggled: function(v) { settings.fcClickThrough = v } } }
                SettingRow { title: "Background"; FxChips { model: [{label: "Solid", value: "solid"}, {label: "Glass", value: "glass"}, {label: "None", value: "none"}]; current: settings.fcBg; onPicked: function(v) { settings.fcBg = v } } }
                SettingRow { title: "Glass strength"; desc: "Lower = more see-through background"; FxSlider { from: 5; to: 95; stepSize: 5; value: settings.fcGlassAlpha; onEdited: function(v) { settings.fcGlassAlpha = v } } }
                SettingRow { title: "Opacity (whole window)"; FxSlider { from: 15; to: 100; stepSize: 1; value: settings.fcOpacity; onEdited: function(v) { settings.fcOpacity = v } } }
                SettingRow { title: "Size"; FxSlider { from: 120; to: 700; stepSize: 10; value: settings.fcSize; onEdited: function(v) { settings.fcSize = v } } }
            }
            Card {
                Layout.fillWidth: true; title: "FLOATING TIMER"
                SettingRow { title: "Show floating digital timer"; FxSwitch { checked: settings.ftOn; onToggled: function(v) { settings.ftOn = v } } }
                SettingRow { title: "Always on top"; FxSwitch { checked: settings.ftOnTop; onToggled: function(v) { settings.ftOnTop = v } } }
                SettingRow { title: "Click-through"; FxSwitch { checked: settings.ftClickThrough; onToggled: function(v) { settings.ftClickThrough = v } } }
                SettingRow { title: "Clock line under the timer"; FxSwitch { checked: settings.ftShowClock; onToggled: function(v) { settings.ftShowClock = v } } }
                SettingRow { title: "Background"; FxChips { model: [{label: "Solid", value: "solid"}, {label: "Glass", value: "glass"}, {label: "None", value: "none"}]; current: settings.ftBg; onPicked: function(v) { settings.ftBg = v } } }
                SettingRow { title: "Glass strength"; FxSlider { from: 5; to: 95; stepSize: 5; value: settings.ftGlassAlpha; onEdited: function(v) { settings.ftGlassAlpha = v } } }
                SettingRow { title: "Opacity (whole window)"; FxSlider { from: 15; to: 100; stepSize: 1; value: settings.ftOpacity; onEdited: function(v) { settings.ftOpacity = v } } }
                SettingRow { title: "Size"; FxSlider { from: 50; to: 300; stepSize: 10; value: settings.ftScale; onEdited: function(v) { settings.ftScale = v } } }
                SettingRow { title: "Corner roundness"; FxSlider { from: 0; to: 40; stepSize: 2; value: settings.ftRadius; onEdited: function(v) { settings.ftRadius = v } } }
                SettingRow { title: "Digits font"; FxChips { model: [{label: "Mono", value: "mono"}, {label: "Clean", value: "ui"}]; current: settings.ftFont; onPicked: function(v) { settings.ftFont = v } } }
                ColorPick { title: "Background color"; value: settings.ftBgColor; presets: ["#0A0A0A", "#1A1A1A", "#101A2E", "#0F2A1E", "#2A1034", "#FFFFFF", "#F6EFDF", "#E8F0FF"]; onPicked: function(v) { settings.ftBgColor = v } }
                ColorPick { title: "Text color"; value: settings.ftTextColor; onPicked: function(v) { settings.ftTextColor = v } }
            }

            // ------------------------------------------------ timetable
            Card {
                Layout.fillWidth: true; title: "TIMETABLE"
                SettingRow { title: "Timetable drives the pomodoro"; desc: "Each slot starts a focus session on that activity"; FxSwitch { checked: settings.ttDrives; onToggled: function(v) { settings.ttDrives = v } } }
                SettingRow { title: "Days shown"; FxStepper { from: 5; to: 7; value: settings.ttDays; onEdited: function(v) { settings.ttDays = v } } }
                ColorPick { title: "Progress bar color"; allowAuto: false; value: settings.ttProgressColor; presets: ["#00E676", "#00C853", "#7C4DFF", "#4A148C", "#2979FF", "#00E5FF", "#FF4FD8", "#FF1744", "#FFFFFF"]; onPicked: function(v) { settings.ttProgressColor = v } }
            }

            Card {
                Layout.fillWidth: true; title: "BREAK SCREEN LOOK"
                ColorPick { title: "Background"; allowAuto: false; value: settings.overlayBg; presets: ["#0A0A0A", "#000000", "#0B1020", "#0F1F16", "#1A0F1F", "#101010", "#F6EFDF", "#FFFFFF"]; onPicked: function(v) { settings.overlayBg = v } }
                ColorPick { title: "Accent (timer, bar, glow)"; value: settings.overlayTint; presets: ["#FF1744", "#00E676", "#00E5FF", "#448AFF", "#BD93F9", "#FF4FD8", "#FFFFFF"]; onPicked: function(v) { settings.overlayTint = v } }
            }

            // ------------------------------------------------ sound
            Card {
                Layout.fillWidth: true; title: "SOUND"
                SettingRow { title: "Chimes and beeps"; FxSwitch { checked: settings.sound; onToggled: function(v) { settings.sound = v } } }
                SettingRow { title: "Volume"; FxSlider { from: 0; to: 100; stepSize: 1; value: settings.volume; onEdited: function(v) { settings.volume = v } } }
                SettingRow { title: "Ambient sound while you work"
                    FxChips { model: [{label: "Off", value: "off"}, {label: "Rain", value: "rain"}, {label: "Brown", value: "brown"}, {label: "Pink", value: "pink"}, {label: "White", value: "white"}]; current: settings.ambient; onPicked: function(v) { settings.ambient = v } } }
                SettingRow { title: "Ambient volume"; FxSlider { from: 0; to: 100; stepSize: 1; value: settings.ambientVol; onEdited: function(v) { settings.ambientVol = v } } }
                SettingRow { title: "Keep ambient sound during breaks"; FxSwitch { checked: settings.ambientBreaks; onToggled: function(v) { settings.ambientBreaks = v } } }
                FxButton { text: "Test chime"; onClicked: sounds.play("done", true) }
            }

            // ------------------------------------------------ distraction blocker
            Card {
                Layout.fillWidth: true; title: "DISTRACTION BLOCKER"
                SettingRow { title: "Close distracting apps during focus"; desc: "Kills the processes listed below every few seconds. Save your work in them first."; FxSwitch { checked: settings.blockerOn; onToggled: function(v) { settings.blockerOn = v } } }
                FxField { Layout.fillWidth: true; placeholderText: "discord, steam, spotify (process names, comma separated)"; text: settings.blockList; onEditingFinished: settings.blockList = text }
            }

            // ------------------------------------------------ hooks
            Card {
                Layout.fillWidth: true; title: "AUTOMATION HOOKS"
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pixelSize: 12
                    text: "Run any shell command on an event. Environment variables: FOCUSX_EVENT, FOCUSX_TASK, FOCUSX_MINUTES. Example: mute Slack, toggle Do Not Disturb, git commit a WIP." }
                FxField { Layout.fillWidth: true; placeholderText: "on focus start"; text: settings.hookFocus; onEditingFinished: settings.hookFocus = text }
                FxField { Layout.fillWidth: true; placeholderText: "on break start"; text: settings.hookBreak; onEditingFinished: settings.hookBreak = text }
                FxField { Layout.fillWidth: true; placeholderText: "on session finished"; text: settings.hookDone; onEditingFinished: settings.hookDone = text }
            }

            // ------------------------------------------------ sleep lock
            Card {
                Layout.fillWidth: true; title: "SLEEP LOCK"; enabled: !pomo.hardcoreActive; opacity: enabled ? 1 : 0.5
                SettingRow { title: "Lock the PC at bedtime"; desc: "Keyboard and mouse locked from bedtime until wake time. Warnings at 5 and 2 minutes."; FxSwitch { checked: settings.sleepOn; onToggled: function(v) { settings.sleepOn = v } } }
                SettingRow { title: "Bedtime (HH:MM)"; FxField { implicitWidth: 100; text: settings.sleepTime; inputMask: "00:00"; font.family: Theme.fontMono; onEditingFinished: { if (acceptableInput) settings.sleepTime = text } } }
                SettingRow { title: "Wake time (HH:MM)"; FxField { implicitWidth: 100; text: settings.wakeTime; inputMask: "00:00"; font.family: Theme.fontMono; onEditingFinished: { if (acceptableInput) settings.wakeTime = text } } }
                SettingRow { title: "Your name"; desc: "Shown on the sleep screen"; FxField { implicitWidth: 160; text: settings.userName; onEditingFinished: settings.userName = text } }
                SettingRow { title: "\"letmein\" last chance"; desc: "Type it during the lock for one short grace period, then the PC shuts down"; FxSwitch { checked: settings.graceEnabled; onToggled: function(v) { settings.graceEnabled = v } } }
                SettingRow { title: "Grace length"; FxStepper { from: 10; to: 300; step: 10; value: settings.graceSec; suffix: " s"; onEdited: function(v) { settings.graceSec = v } } }
                SettingRow { title: "Shut the PC down when the grace ends"; FxSwitch { checked: settings.graceShutdown; onToggled: function(v) { settings.graceShutdown = v } } }
            }

            // ------------------------------------------------ system
            Card {
                Layout.fillWidth: true; title: "SYSTEM"
                SettingRow { title: "Start FocusX when I log in"; FxSwitch { checked: settings.autostart; onToggled: function(v) { settings.autostart = v } } }
                SettingRow { title: "Start minimized to the tray"; FxSwitch { checked: settings.startMinimized; onToggled: function(v) { settings.startMinimized = v } } }
                SettingRow { title: "Closing the window hides it to the tray"; FxSwitch { checked: settings.closeToTray; onToggled: function(v) { settings.closeToTray = v } } }
                SettingRow { title: "Desktop notifications"; FxSwitch { checked: settings.notify; onToggled: function(v) { settings.notify = v } } }
                SettingRow { title: "Global hotkeys (Windows)"; desc: "Ctrl+Alt+F6 start/pause, F7 timer, F8 clock, F9 show app"; FxSwitch { checked: settings.hotkeys; onToggled: function(v) { settings.hotkeys = v } } }
                SettingRow { enabled: !pomo.hardcoreActive; title: "Network time (NTP)"; desc: timeSrc.ntpLabel; FxSwitch { checked: settings.useNtp; onToggled: function(v) { settings.useNtp = v } } }
                SettingRow { enabled: !pomo.hardcoreActive; title: "NTP server"; FxField { implicitWidth: 200; text: settings.ntpServer; onEditingFinished: settings.ntpServer = text } }
                SettingRow { enabled: !pomo.hardcoreActive; title: "Manual clock offset"; desc: "Minutes, added on top"; FxStepper { from: -120; to: 120; value: Math.round(settings.manualOffsetMin); suffix: " m"; onEdited: function(v) { settings.manualOffsetMin = v } } }
                RowLayout { spacing: 8
                    FxButton { text: "Open data folder"; onClicked: sys.openPath(sys.dataDir) }
                    Text { text: settings.mode === "" ? "" : "config: " + sys.configPath; color: Theme.muted; font.pixelSize: 11; elide: Text.ElideMiddle; Layout.fillWidth: true } }
            }
            Item { Layout.preferredHeight: 20 }
        }
    }
}
