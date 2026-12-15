import QtQuick
import QtQuick.Layouts
import FocusX

Rectangle {
    id: root
    property string text: ""
    property bool primary: false
    property bool danger: false
    property bool flat: false
    property bool active: false
    property int fontSize: 14
    signal clicked()
    implicitWidth: label.implicitWidth + 32
    implicitHeight: 38
    radius: 10
    opacity: enabled ? 1 : 0.4
    color: primary ? (ma.pressed ? Qt.darker(Theme.accent, 1.2) : ma.containsMouse ? Qt.lighter(Theme.accent, 1.12) : Theme.accent)
         : danger ? (ma.containsMouse ? Theme.bad : Theme.alpha(Theme.bad, 0.85))
         : active ? Theme.alpha(Theme.accent, 0.18)
         : flat ? (ma.containsMouse ? Theme.panel2 : "transparent")
         : (ma.containsMouse ? Theme.line : Theme.panel2)
    border.width: (primary || danger || flat) ? 0 : 1
    border.color: active ? Theme.accent : Theme.line
    Behavior on color { ColorAnimation { duration: 120 } }
    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        font.pixelSize: root.fontSize
        font.bold: true
        font.family: Theme.fontUi
        color: root.primary ? (Theme.light ? "#FFFFFF" : "#08121A") : root.danger ? "#FFFFFF" : root.active ? Theme.accent : Theme.text
    }
    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
