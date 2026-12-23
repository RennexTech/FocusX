import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FocusX

Item {
    id: page
    readonly property color sc: Theme.stateColor(pomo.state, pomo.warning)
    property int hcWork: 40
    property int hcBreak: 120
    property bool hcSleep: false
    property string hcBed: "23:00"
    property string hcWake: "06:00"
    property int hcHours: 24
    readonly property var today: { stats.rev; return stats.today() }

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: grid.implicitHeight + 56
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }

        GridLayout {
            id: grid
            x: 28; y: 28
            width: parent.width - 56
            columns: width > 900 ? 2 : 1
            columnSpacing: 20
            rowSpacing: 20

            // ---------------- analog clock + ring
            Card {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                title: "CLOCK"
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    AnalogClock {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: Math.min(420, grid.width / (grid.columns) - 40)
                        Layout.preferredHeight: Layout.preferredWidth
                        style: settings.clockStyle
                        numbers: settings.clockNumbers
                        ticks: settings.clockTicks
                        seconds: settings.clockSeconds
                        smooth: settings.clockSmooth
                        showDate: settings.clockDate
                        ring: settings.clockRing
                        digital: settings.clockDigital
                        bgMode: "solid"
                        ringFrac: pomo.state === 0 ? 0 : pomo.elapsedFrac
                        ringColor: page.sc
                        dateText: timeSrc.dateText()
                        digitalText: timeSrc.timeText(false, settings.clock24h)
                    }
                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 8
                        FxButton { text: settings.fcOn ? "Hide floating clock" : "Float this clock"; active: settings.fcOn; onClicked: settings.fcOn = !settings.fcOn }
                        FxButton { text: settings.ftOn ? "Hide floating timer" : "Float the timer"; active: settings.ftOn; onClicked: settings.ftOn = !settings.ftOn }
                    }
                    FxChips {
                        Layout.alignment: Qt.AlignHCenter
                        model: [{label: "Classic", value: "classic"}, {label: "Minimal", value: "minimal"}, {label: "Roman", value: "roman"}, {label: "Neon", value: "neon"}, {label: "Mono", value: "mono"}]
                        current: settings.clockStyle
                        onPicked: function(v) { settings.clockStyle = v }
                    }
                }
            }

            // ---------------- timer + controls
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                spacing: 20

                Card {
                    Layout.fillWidth: true
                    title: pomo.slotMode ? "TIMETABLE SLOT" : "POMODORO"
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Text { Layout.alignment: Qt.AlignHCenter; text: pomo.label; color: page.sc; font.pixelSize: 16; font.bold: true; font.letterSpacing: 4 }
                        Text { Layout.alignment: Qt.AlignHCenter; text: pomo.timeText; color: pomo.state === 0 ? Theme.muted : Theme.text; font.pixelSize: 92; font.bold: true; font.family: Theme.fontMono }
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 8; radius: 4; color: Theme.line
                            Rectangle { width: parent.width * (pomo.state === 0 ? 0 : 1 - pomo.elapsedFrac); height: parent.height; radius: 4; color: page.sc }
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            visible: pomo.autoCountdown >= 0
                            text: "auto-starting in " + pomo.autoCountdown + "s  (press Start to go now)"
                            color: Theme.muted; font.pixelSize: 12
                        }
                        FxField {
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            placeholderText: "What are you shipping this session?"
                            text: tasks.activeText
                            enabled: !pomo.slotMode
                            onEditingFinished: tasks.setActiveText(text)
                        }
                        Text { visible: pomo.slotMode; text: "Task comes from the timetable: " + pomo.task; color: Theme.accent; font.pixelSize: 13 }
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 4
                            spacing: 8
                            FxButton { Layout.fillWidth: true; primary: true; implicitHeight: 46; fontSize: 16
                                text: pomo.state === 0 ? "Start focus" : pomo.state === 1 ? (pomo.paused ? "Resume" : "Pause") : "Locked"
                                enabled: pomo.state <= 1 && !(pomo.hardcoreActive && pomo.state === 1)
                                onClicked: pomo.startPause() }
                            FxButton { text: "Give up"; implicitHeight: 46; enabled: pomo.state === 1 && !pomo.hardcoreActive; onClicked: pomo.abandon() }
                            FxButton { text: "Reset"; implicitHeight: 46; enabled: pomo.state <= 1 && !pomo.hardcoreActive; onClicked: pomo.reset() }
                        }
                        // daily goal dots
                        RowLayout {
                            Layout.topMargin: 6
                            spacing: 6
                            Text { text: "TODAY"; color: Theme.muted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.5 }
                            Repeater {
                                model: settings.dailyGoal
                                delegate: Rectangle {
                                    required property int index
                                    width: 14; height: 14; radius: 7
                                    color: index < page.today.sessions ? Theme.good : "transparent"
                                    border.color: index < page.today.sessions ? Theme.good : Theme.line
                                    border.width: 2
                                }
                            }
                            Item { Layout.fillWidth: true }
                            Text { text: page.today.minutes + " min  \u00B7  " + page.today.sessions + "/" + settings.dailyGoal; color: Theme.muted; font.pixelSize: 12; font.family: Theme.fontMono }
                        }
                    }
                }

                // ---------------- Hardcore Day
                Card {
                    Layout.fillWidth: true
                    title: "HARDCORE DAY"
                    border.color: pomo.hardcoreActive ? Theme.bad : Theme.line
                    ColumnLayout {
                        visible: pomo.hardcoreActive
                        Layout.fillWidth: true
                        spacing: 4
                        Text { text: "LOCKED IN  -  " + pomo.hardcoreLeft + " left"; color: Theme.bad; font.pixelSize: 20; font.bold: true; font.family: Theme.fontUi }
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pixelSize: 13
                            text: settings.workMin + " min focus / " + settings.breakSec + " s break, nonstop. No pausing, giving up, skipping breaks, changing the timer or locks, or quitting. The X button only minimizes." }
                    }
                    ColumnLayout {
                        visible: !pomo.hardcoreActive
                        Layout.fillWidth: true
                        spacing: 8
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pixelSize: 13
                            text: "For when you keep cancelling your breaks (or your focus). Pick your cycle, lock in, and you run it nonstop for the whole stretch with keyboard + mouse locked on every break. No cancelling." }
                        SettingRow { title: "Focus"; FxStepper { from: 5; to: 120; step: 5; value: page.hcWork; suffix: " min"; onEdited: function(v) { page.hcWork = v } } }
                        SettingRow { title: "Break"; FxStepper { from: 30; to: 1800; step: 30; value: page.hcBreak; suffix: " s"; onEdited: function(v) { page.hcBreak = v } } }
                        SettingRow { title: "Also lock for sleep"; desc: "Locks the PC from bedtime to wake time"; FxSwitch { checked: page.hcSleep; onToggled: function(v) { page.hcSleep = v } } }
                        SettingRow { visible: page.hcSleep; title: "Bedtime / wake time"
                            FxField { implicitWidth: 84; text: page.hcBed; inputMask: "00:00"; font.family: Theme.fontMono; onEditingFinished: { if (acceptableInput) page.hcBed = text } }
                            FxField { implicitWidth: 84; text: page.hcWake; inputMask: "00:00"; font.family: Theme.fontMono; onEditingFinished: { if (acceptableInput) page.hcWake = text } } }
                        SettingRow { title: "Lock in for"
                            FxChips { model: [{label: "8 hours", value: 8}, {label: "12 hours", value: 12}, {label: "24 hours", value: 24}]; current: page.hcHours; onPicked: function(v) { page.hcHours = v } } }
                        FxButton { Layout.fillWidth: true; danger: true; implicitHeight: 44; text: "Lock me in"; onClicked: hcConfirm.open() }
                    }
                }

                // timetable now-playing
                Card {
                    Layout.fillWidth: true
                    visible: timetable.running
                    title: "TIMETABLE"
                    ColumnLayout {
                        Layout.fillWidth: true
                        Text { text: timetable.activeTitle !== "" ? timetable.activeTitle : "Free time"; color: Theme.text; font.pixelSize: 20; font.bold: true }
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 26; radius: 8; color: Theme.bg; border.color: Theme.line; clip: true
                            Rectangle { width: parent.width * timetable.progress; height: parent.height; color: settings.ttProgressColor }
                            Text { anchors.centerIn: parent; text: timetable.activeSlot >= 0 ? timetable.remainingText + " left" : "waiting for the next slot"; color: "white"; font.bold: true; font.pixelSize: 13; style: Text.Outline; styleColor: "#000000" }
                        }
                        Text { visible: timetable.nextText !== ""; text: "up next: " + timetable.nextText; color: Theme.muted; font.pixelSize: 13 }
                    }
                }

                // modes
                Card {
                    Layout.fillWidth: true
                    enabled: !pomo.hardcoreActive
                    opacity: enabled ? 1 : 0.5
                    title: "DISCIPLINE MODE"
                    FxChips {
                        model: [{label: "Hardcore (locks)", value: "hardcore"}, {label: "Chill (blackout only)", value: "chill"}, {label: "Zen (no blackout)", value: "zen"}]
                        current: settings.mode
                        onPicked: function(v) { settings.applyMode(v) }
                    }
                    SettingRow { title: "Lock keyboard during breaks"; FxSwitch { checked: settings.lockKeyboard; onToggled: function(v) { settings.lockKeyboard = v } } }
                    SettingRow { title: "Lock mouse during breaks"; FxSwitch { checked: settings.lockMouse; onToggled: function(v) { settings.lockMouse = v } } }
                    SettingRow { title: "Black screen on breaks"; desc: "Covers every monitor so you know it's break time"; FxSwitch { checked: settings.blackout; onToggled: function(v) { settings.blackout = v } } }
                    Text { visible: !locker.hardLockSupported; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pixelSize: 12
                        text: "On Linux the lock is a fullscreen input grab (X11 works best, Wayland can't block other apps)." }
                }

                Card {
                    Layout.fillWidth: true
                    enabled: !pomo.hardcoreActive
                    opacity: enabled ? 1 : 0.5
                    title: "PRESETS"
                    FxChips {
                        model: [{label: "25 / 5", value: "25,300"}, {label: "40 / 2", value: "40,120"}, {label: "50 / 10", value: "50,600"}, {label: "52 / 17", value: "52,1020"}, {label: "90 / 20", value: "90,1200"}]
                        current: settings.workMin + "," + settings.breakSec
                        onPicked: function(v) { var p = v.split(","); settings.applyPreset(parseInt(p[0]), parseInt(p[1])) }
                    }
                    RowLayout {
                        spacing: 14
                        Text { text: "focus"; color: Theme.muted }
                        FxStepper { from: 1; to: 240; step: 5; value: settings.workMin; suffix: " min"; onEdited: function(v) { settings.workMin = v } }
                        Text { text: "break"; color: Theme.muted }
                        FxStepper { from: 5; to: 3600; step: 15; value: settings.breakSec; suffix: " s"; onEdited: function(v) { settings.breakSec = v } }
                    }
                }
            }
        }
    }

    Popup {
        id: hcConfirm
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 420; padding: 22
        background: Rectangle { color: Theme.panel; radius: 16; border.color: Theme.bad; border.width: 2 }
        ColumnLayout {
            anchors.fill: parent
            spacing: 12
            Text { text: "Lock in for " + page.hcHours + " hours?"; color: Theme.text; font.pixelSize: 22; font.bold: true }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pixelSize: 14
                text: page.hcWork + " min focus / " + page.hcBreak + " s break, nonstop" + (page.hcSleep ? ", sleep lock " + page.hcBed + " to " + page.hcWake : "") + ".\n\nFor the whole time you cannot pause, give up, skip a break, change these settings or quit. Breaks lock your keyboard and mouse. The X button only minimizes. It survives restarting the app.\n\nYou really sure?" }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8
                FxButton { text: "Not today"; onClicked: hcConfirm.close() }
                FxButton { text: "Lock me in"; danger: true; onClicked: { pomo.startHardcoreDay(page.hcWork, page.hcBreak, page.hcSleep, page.hcBed, page.hcWake, page.hcHours); hcConfirm.close() } }
            }
        }
    }
}
