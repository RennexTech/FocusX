import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQml
import FocusX

// One fullscreen blackout window per monitor while a break (or the sleep lock) is on.
Instantiator {
    model: Qt.application.screens
    delegate: Window {
        id: w
        required property var modelData
        screen: modelData
        flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
        color: Theme.overlay
        visibility: pomo.overlayVisible ? Window.FullScreen : Window.Hidden
        readonly property bool sleeping: pomo.state === 3
        readonly property real sc: settings.overlayScale / 100.0
        readonly property color sc1: (settings.overlayTint && settings.overlayTint.length >= 4) ? settings.overlayTint : (sleeping ? Theme.accent2 : Theme.bad)
        readonly property color fgc: Theme.overlayDark ? "#F2F2F2" : "#1B1B1B"
        readonly property color mutedc: Theme.overlayDark ? "#9A9A9A" : "#5A5A5A"
        readonly property color trackc: Theme.overlayDark ? "#262626" : "#D6D6D6"
        property real held: 0

        onVisibilityChanged: function(v) { if (v === Window.FullScreen) {
            raise(); requestActivate()
            if (!locker.hardLockSupported && (settings.lockKeyboard || settings.lockMouse || sleeping)) locker.grabWindow(w, true)
        } else locker.grabWindow(w, false) }

        Timer { interval: 1500; repeat: true; running: w.visible; onTriggered: { w.raise(); w.requestActivate() } }

        Item {
            anchors.fill: parent
            focus: true
            Keys.onPressed: function(e) { if (e.text.length > 0) pomo.typedText(e.text) }

            // soft glow that follows state colour
            Rectangle { anchors.fill: parent; color: "transparent"; border.width: 6; border.color: Theme.alpha(w.sc1, 0.55) }

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width * 0.86, 1100 * w.sc)
                spacing: 14 * w.sc

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: w.sleeping ? "SLEEP LOCK" : (pomo.slotMode && pomo.task !== "" ? "BREAK  -  " + pomo.task.toUpperCase() : "BREAK")
                    color: w.sc1; font.pixelSize: 24 * w.sc; font.bold: true; font.letterSpacing: 6; font.family: Theme.fontUi
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    visible: pomo.hardcoreActive
                    text: "HARDCORE DAY  -  " + pomo.hardcoreLeft + " left"
                    color: w.mutedc; font.pixelSize: 15 * w.sc; font.letterSpacing: 3; font.family: Theme.fontUi
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: w.sleeping ? pomo.sleepLine : (pomo.card.line || "")
                    color: w.fgc; font.pixelSize: 34 * w.sc; font.bold: true; font.family: Theme.fontUi
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: pomo.timeText
                    color: w.sc1; font.pixelSize: 120 * w.sc; font.bold: true; font.family: Theme.fontMono
                }
                // progress bar
                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 520 * w.sc; Layout.preferredHeight: 8
                    radius: 4; color: w.trackc; visible: !w.sleeping
                    Rectangle { width: parent.width * (1 - pomo.elapsedFrac); height: parent.height; radius: 4; color: w.sc1 }
                }

                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 40 * w.sc
                    // breathing guide (box breathing, 4s phases)
                    Item {
                        visible: settings.breathing && !w.sleeping
                        Layout.preferredWidth: 190 * w.sc; Layout.preferredHeight: 190 * w.sc
                        Rectangle {
                            id: breath
                            anchors.centerIn: parent
                            width: 70 * w.sc; height: width; radius: width / 2
                            color: Theme.alpha(w.sc1, 0.25); border.color: w.sc1; border.width: 3
                            SequentialAnimation on width {
                                loops: Animation.Infinite; running: w.visible && settings.breathing
                                NumberAnimation { to: 180 * w.sc; duration: 4000; easing.type: Easing.InOutSine }
                                PauseAnimation { duration: 4000 }
                                NumberAnimation { to: 70 * w.sc; duration: 4000; easing.type: Easing.InOutSine }
                                PauseAnimation { duration: 4000 }
                            }
                        }
                        Text { anchors.centerIn: parent; text: "breathe"; color: w.fgc; font.pixelSize: 15 * w.sc; font.family: Theme.fontUi }
                    }
                    ColumnLayout {
                        Layout.preferredWidth: 520 * w.sc
                        spacing: 10 * w.sc
                        visible: settings.funOn
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: pomo.card.tip || ""; color: w.sc1; font.pixelSize: 19 * w.sc; font.family: Theme.fontUi }
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: pomo.card.joke || ""; color: w.mutedc; font.pixelSize: 16 * w.sc; font.family: Theme.fontUi }
                    }
                    MemeCard {
                        visible: settings.funOn && !w.sleeping && w.width > 1100
                        Layout.preferredWidth: 340 * w.sc
                        Layout.preferredHeight: implicitHeight * w.sc
                        meme: pomo.card.meme || ({ kind: "classic", a: "", b: "" })
                    }
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: timeSrc.timeText(true, settings.clock24h) + "   |   " + timeSrc.dateText()
                    color: w.mutedc; font.pixelSize: 20 * w.sc; font.family: Theme.fontMono
                }

                // chill mode: hold to skip
                Rectangle {
                    id: skip
                    visible: pomo.canSkip
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 260; Layout.preferredHeight: 44
                    radius: 10; color: Theme.overlayDark ? "#1A1A1A" : "#E4E4E4"; border.color: w.trackc
                    Rectangle { width: parent.width * (w.held / (settings.skipHoldSec * 1000)); height: parent.height; radius: 10; color: Theme.alpha(w.sc1, 0.35) }
                    Text { anchors.centerIn: parent; text: "hold to skip break"; color: w.fgc; font.pixelSize: 15; font.family: Theme.fontUi }
                    MouseArea {
                        anchors.fill: parent
                        onPressed: holdTimer.restart()
                        onReleased: { holdTimer.stop(); w.held = 0 }
                        onCanceled: { holdTimer.stop(); w.held = 0 }
                    }
                    Timer {
                        id: holdTimer; interval: 50; repeat: true
                        onTriggered: { w.held += 50; if (w.held >= settings.skipHoldSec * 1000) { stop(); w.held = 0; pomo.skipBreak() } }
                    }
                }
            }
        }
    }
}
