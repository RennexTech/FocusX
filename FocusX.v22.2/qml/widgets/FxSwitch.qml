import QtQuick
import FocusX

Item {
    id: root
    property bool checked: false
    signal toggled(bool value)
    implicitWidth: 46
    implicitHeight: 26
    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: root.checked ? Theme.accent : Theme.line
        Behavior on color { ColorAnimation { duration: 120 } }
        Rectangle {
            width: parent.height - 6
            height: width
            radius: width / 2
            y: 3
            x: root.checked ? parent.width - width - 3 : 3
            color: root.checked ? (Theme.light ? "#FFFFFF" : "#08121A") : Theme.muted
            Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
        }
    }
    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.toggled(!root.checked) }
}
