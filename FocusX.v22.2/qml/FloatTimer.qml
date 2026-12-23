import QtQuick
import QtQuick.Window
import QtQuick.Controls
import FocusX

// Floating digital pomodoro timer (port of the original floating window).
Window {
    id: w
    visible: settings.ftOn
    readonly property real sc: settings.ftScale / 100.0
    width: 280 * sc
    height: (settings.ftShowClock ? 120 : 96) * sc
    color: "transparent"
    opacity: settings.ftOpacity / 100.0
    flags: Qt.FramelessWindowHint | Qt.Tool | (settings.ftOnTop ? Qt.WindowStaysOnTopHint : 0)
               | (settings.ftClickThrough ? Qt.WindowTransparentForInput : 0)
    title: "FocusX timer"
    property bool placed: false
    function lum(c) { return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b }
    readonly property color baseBg: (settings.ftBgColor && settings.ftBgColor.length >= 4) ? settings.ftBgColor : Theme.bg
    readonly property color autoText: settings.ftBg === "none" ? "#FFFFFF" : (lum(baseBg) < 0.55 ? "#F2F2F2" : "#1B1B1B")
    readonly property color txt: (settings.ftTextColor && settings.ftTextColor.length >= 4) ? settings.ftTextColor : autoText
    readonly property string digitFont: settings.ftFont === "ui" ? Theme.fontUi : Theme.fontMono
    readonly property color acc: Theme.stateColor(pomo.state, pomo.warning)

    Component.onCompleted: {
        if (settings.ftX >= 0 && settings.ftY >= 0) { x = settings.ftX; y = settings.ftY }
        else { x = Screen.width - width - 40; y = Screen.height - height - 120 }
        placed = true
    }
    // changing window flags can drop the native window on some platforms: show it again
    Connections {
        target: settings
        function onKeyChanged(key) {
            if ((key === "ftOnTop" || key === "ftClickThrough") && settings.ftOn)
                Qt.callLater(function() { w.visible = false; w.visible = true })
        }
    }
    Timer { id: save; interval: 600; onTriggered: { settings.ftX = w.x; settings.ftY = w.y } }
    onXChanged: if (placed) save.restart()
    onYChanged: if (placed) save.restart()

    Rectangle {
        anchors.fill: parent
        radius: settings.ftRadius * w.sc
        color: settings.ftBg === "solid" ? w.baseBg : settings.ftBg === "glass" ? Qt.rgba(w.baseBg.r, w.baseBg.g, w.baseBg.b, settings.ftGlassAlpha / 100.0) : "transparent"
        border.color: settings.ftBg === "none" ? "transparent" : Theme.line
        clip: true
        // progress bar along the top
        Rectangle { width: parent.width; height: Math.max(3, 4 * w.sc); color: "#262626"; visible: settings.ftBg !== "none"
            Rectangle { width: parent.width * (pomo.state === 0 ? 0 : 1 - pomo.elapsedFrac); height: parent.height; color: w.acc } }
        Column {
            anchors.centerIn: parent
            spacing: 2 * w.sc
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: pomo.label + (pomo.task !== "" && pomo.state === 1 ? "  \u00B7  " + pomo.task : ""); color: w.acc; font.pixelSize: 14 * w.sc; font.bold: true; font.letterSpacing: 2; font.family: Theme.fontUi; elide: Text.ElideRight; width: w.width - 24 * w.sc; horizontalAlignment: Text.AlignHCenter }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: pomo.timeText; color: pomo.state === 0 ? Qt.rgba(w.txt.r, w.txt.g, w.txt.b, 0.55) : w.txt; font.pixelSize: 46 * w.sc; font.bold: true; font.family: w.digitFont }
            Text { visible: settings.ftShowClock; anchors.horizontalCenter: parent.horizontalCenter; text: timeSrc.timeText(true, settings.clock24h) + "  |  " + timeSrc.dateText(); color: Qt.rgba(w.txt.r, w.txt.g, w.txt.b, 0.6); font.pixelSize: 12 * w.sc; font.family: w.digitFont }
        }
    }
    // keeps the clock text ticking every second
    Timer { interval: 1000; repeat: true; running: w.visible; onTriggered: w.title = "FocusX timer" }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: function(m) { if (m.button === Qt.LeftButton) w.startSystemMove() }
        onClicked: function(m) { if (m.button === Qt.RightButton) menu.popup() }
        onDoubleClicked: pomo.startPause()
        onWheel: function(e) {
            if (e.modifiers & Qt.ControlModifier) settings.ftScale = settings.ftScale + (e.angleDelta.y > 0 ? 10 : -10)
            else settings.ftOpacity = settings.ftOpacity + (e.angleDelta.y > 0 ? 5 : -5)
        }
    }
    Menu {
        id: menu
        MenuItem { text: pomo.state === 0 ? "Start focus" : "Start / pause"; onTriggered: pomo.startPause() }
        MenuItem { text: settings.ftOnTop ? "Unpin (not always on top)" : "Pin on top"; onTriggered: settings.ftOnTop = !settings.ftOnTop }
        MenuItem { text: "Click-through (turn off from the main window)"; onTriggered: settings.ftClickThrough = true }
        MenuItem { text: "Background: solid"; onTriggered: settings.ftBg = "solid" }
        MenuItem { text: "Background: glass"; onTriggered: settings.ftBg = "glass" }
        MenuItem { text: "Background: none"; onTriggered: settings.ftBg = "none" }
        MenuItem { text: settings.ftShowClock ? "Hide clock line" : "Show clock line"; onTriggered: settings.ftShowClock = !settings.ftShowClock }
        MenuItem { text: "More see-through glass"; onTriggered: settings.ftGlassAlpha = settings.ftGlassAlpha - 10 }
        MenuItem { text: "More solid glass"; onTriggered: settings.ftGlassAlpha = settings.ftGlassAlpha + 10 }
        MenuItem { text: "Bigger"; onTriggered: settings.ftScale = settings.ftScale + 20 }
        MenuItem { text: "Smaller"; onTriggered: settings.ftScale = settings.ftScale - 20 }
        MenuItem { text: "Hide timer"; onTriggered: settings.ftOn = false }
    }
}
