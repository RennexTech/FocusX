import QtQuick
import QtQuick.Controls
import FocusX

Slider {
    id: root
    property string suffix: ""
    signal edited(real v)
    implicitWidth: 200
    implicitHeight: 28
    onMoved: edited(value)
    background: Rectangle {
        x: root.leftPadding
        y: root.topPadding + root.availableHeight / 2 - height / 2
        width: root.availableWidth
        height: 6
        radius: 3
        color: Theme.line
        Rectangle { width: root.visualPosition * parent.width; height: parent.height; radius: 3; color: Theme.accent }
    }
    handle: Rectangle {
        x: root.leftPadding + root.visualPosition * (root.availableWidth - width)
        y: root.topPadding + root.availableHeight / 2 - height / 2
        width: 18; height: 18; radius: 9
        color: Theme.accent
        border.color: Theme.bg
        border.width: 3
    }
}
