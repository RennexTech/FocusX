import QtQuick
import QtQuick.Layouts
import FocusX

RowLayout {
    id: root
    property int value: 0
    property int from: 0
    property int to: 100
    property int step: 1
    property string suffix: ""
    signal edited(int v)
    spacing: 6
    function bump(d) { edited(Math.max(from, Math.min(to, value + d * step))) }
    FxButton { text: "\u2212"; implicitWidth: 34; implicitHeight: 34; onClicked: root.bump(-1) }
    Rectangle {
        implicitWidth: 78; implicitHeight: 34; radius: 8; color: Theme.bg; border.color: Theme.line
        Text { anchors.centerIn: parent; text: root.value + root.suffix; color: Theme.text; font.pixelSize: 14; font.bold: true; font.family: Theme.fontMono }
    }
    FxButton { text: "+"; implicitWidth: 34; implicitHeight: 34; onClicked: root.bump(1) }
}
