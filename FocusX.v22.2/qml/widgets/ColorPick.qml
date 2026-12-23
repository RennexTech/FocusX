import QtQuick
import QtQuick.Layouts
import FocusX

// Swatches + hex field. value "" means "automatic / follow the theme".
ColumnLayout {
    id: root
    property string title: ""
    property string value: ""
    property bool allowAuto: true
    property var presets: ["#FFFFFF", "#F2F2F2", "#8A8A8A", "#1B1B1B", "#00E5FF", "#448AFF", "#00E676", "#FF1744", "#BD93F9", "#FF4FD8", "#FFD54F", "#0A0A0A"]
    signal picked(string v)
    Layout.fillWidth: true
    spacing: 6
    Text { visible: root.title !== ""; text: root.title; color: Theme.text; font.pixelSize: 14; font.family: Theme.fontUi }
    Flow {
        Layout.fillWidth: true
        spacing: 7
        Rectangle {
            visible: root.allowAuto
            width: 30; height: 30; radius: 15
            color: Theme.panel2
            border.width: root.value === "" ? 3 : 1; border.color: root.value === "" ? Theme.accent : Theme.line
            Text { anchors.centerIn: parent; text: "auto"; font.pixelSize: 9; color: Theme.muted }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.picked("") }
        }
        Repeater {
            model: root.presets
            delegate: Rectangle {
                required property string modelData
                width: 30; height: 30; radius: 15
                color: modelData
                readonly property bool on: root.value.toLowerCase() === modelData.toLowerCase()
                border.width: on ? 3 : 1; border.color: on ? Theme.accent : Theme.line
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.picked(modelData) }
            }
        }
        FxField {
            implicitWidth: 104; implicitHeight: 30
            placeholderText: "#RRGGBB"
            font.family: Theme.fontMono; font.pixelSize: 12
            text: root.value
            onEditingFinished: { if (/^#[0-9a-fA-F]{6}$/.test(text)) root.picked(text) }
        }
    }
}
