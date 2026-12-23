import QtQuick
import QtQuick.Window
import QtQuick.Controls
import FocusX

// Floating analog clock: frameless, always-on-top, adjustable transparency, optional click-through.
Window {
    id: w
    visible: settings.fcOn
    width: settings.fcSize
    height: settings.fcSize
    color: "transparent"
    opacity: settings.fcOpacity / 100.0
    flags: Qt.FramelessWindowHint | Qt.Tool | (settings.fcOnTop ? Qt.WindowStaysOnTopHint : 0)
               | (settings.fcClickThrough ? Qt.WindowTransparentForInput : 0)
    title: "FocusX clock"
    property bool placed: false

    Component.onCompleted: {
        if (settings.fcX >= 0 && settings.fcY >= 0) { x = settings.fcX; y = settings.fcY }
        else { x = Screen.width - width - 40; y = 60 }
        placed = true
    }
    // changing window flags can drop the native window on some platforms: show it again
    Connections {
        target: settings
        function onKeyChanged(key) {
            if ((key === "fcOnTop" || key === "fcClickThrough") && settings.fcOn)
                Qt.callLater(function() { w.visible = false; w.visible = true })
        }
    }
    Timer { id: save; interval: 600; onTriggered: { settings.fcX = w.x; settings.fcY = w.y } }
    onXChanged: if (placed) save.restart()
    onYChanged: if (placed) save.restart()

    AnalogClock {
        anchors.fill: parent
        anchors.margins: 4
        style: settings.clockStyle
        numbers: settings.clockNumbers
        ticks: settings.clockTicks
        seconds: settings.clockSeconds
        smooth: settings.clockSmooth
        showDate: settings.clockDate
        ring: settings.clockRing
        digital: settings.clockDigital
        bgMode: settings.fcBg
        glassAlpha: settings.fcGlassAlpha / 100.0
        ringFrac: pomo.state === 0 ? 0 : pomo.elapsedFrac
        ringColor: Theme.stateColor(pomo.state, pomo.warning)
        dateText: timeSrc.dateText()
        digitalText: timeSrc.timeText(false, settings.clock24h)
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: function(m) { if (m.button === Qt.LeftButton) w.startSystemMove() }
        onClicked: function(m) { if (m.button === Qt.RightButton) menu.popup() }
        onWheel: function(e) {
            if (e.modifiers & Qt.ControlModifier) settings.fcSize = settings.fcSize + (e.angleDelta.y > 0 ? 20 : -20)
            else settings.fcOpacity = settings.fcOpacity + (e.angleDelta.y > 0 ? 5 : -5)
        }
    }
    Menu {
        id: menu
        MenuItem { text: settings.fcOnTop ? "Unpin (not always on top)" : "Pin on top"; onTriggered: settings.fcOnTop = !settings.fcOnTop }
        MenuItem { text: "Click-through (turn off from the main window)"; onTriggered: settings.fcClickThrough = true }
        MenuItem { text: "Background: solid"; onTriggered: settings.fcBg = "solid" }
        MenuItem { text: "Background: glass"; onTriggered: settings.fcBg = "glass" }
        MenuItem { text: "Background: none (hands only)"; onTriggered: settings.fcBg = "none" }
        MenuItem { text: "More see-through glass"; onTriggered: settings.fcGlassAlpha = settings.fcGlassAlpha - 10 }
        MenuItem { text: "More solid glass"; onTriggered: settings.fcGlassAlpha = settings.fcGlassAlpha + 10 }
        MenuItem { text: "Bigger"; onTriggered: settings.fcSize = settings.fcSize + 40 }
        MenuItem { text: "Smaller"; onTriggered: settings.fcSize = settings.fcSize - 40 }
        MenuItem { text: "Hide clock"; onTriggered: settings.fcOn = false }
    }
}
