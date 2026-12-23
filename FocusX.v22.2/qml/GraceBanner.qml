import QtQuick
import QtQuick.Window
import FocusX

// "Let me in" last-chance banner: save your work, the PC shuts down when this hits zero.
Window {
    id: w
    visible: pomo.graceActive
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
    width: 620; height: 150
    x: (Screen.width - width) / 2
    y: 40
    color: "#00000000"
    Rectangle {
        anchors.fill: parent
        radius: 16
        color: "#141414"
        border.color: Theme.bad
        border.width: 3
        Column {
            anchors.centerIn: parent
            spacing: 8
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: "LAST CHANCE: SAVE YOUR WORK"; color: Theme.bad; font.pixelSize: 22; font.bold: true; font.family: Theme.fontUi }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: pomo.graceLeft + "s"; color: "white"; font.pixelSize: 54; font.bold: true; font.family: Theme.fontMono }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: settings.graceShutdown ? "then this PC shuts down" : "then the lock comes back"; color: Theme.muted; font.pixelSize: 14; font.family: Theme.fontUi }
        }
    }
}
