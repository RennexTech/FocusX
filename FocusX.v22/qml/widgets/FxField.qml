import QtQuick
import QtQuick.Controls
import FocusX

TextField {
    id: root
    implicitHeight: 38
    color: Theme.text
    placeholderTextColor: Theme.muted
    selectionColor: Theme.accent
    selectedTextColor: Theme.light ? "#FFFFFF" : "#08121A"
    font.pixelSize: 14
    font.family: Theme.fontUi
    leftPadding: 12
    rightPadding: 12
    background: Rectangle {
        radius: 10
        color: Theme.bg
        border.color: root.activeFocus ? Theme.accent : Theme.line
        border.width: 1
    }
}
