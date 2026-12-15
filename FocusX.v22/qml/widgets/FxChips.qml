import QtQuick
import QtQuick.Layouts
import FocusX

Flow {
    id: root
    property var model: []          // array of strings or {label, value}
    property var current
    signal picked(var value)
    spacing: 8
    Layout.fillWidth: true
    Repeater {
        model: root.model
        delegate: FxButton {
            required property var modelData
            readonly property var val: (typeof modelData === "object") ? modelData.value : modelData
            text: (typeof modelData === "object") ? modelData.label : modelData
            active: root.current === val
            implicitHeight: 34
            fontSize: 13
            onClicked: root.picked(val)
        }
    }
}
