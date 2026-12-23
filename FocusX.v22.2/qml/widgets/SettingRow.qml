import QtQuick
import QtQuick.Layouts
import FocusX

RowLayout {
    id: root
    property string title: ""
    property string desc: ""
    default property alias content: slot.data
    Layout.fillWidth: true
    spacing: 16
    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignVCenter
        spacing: 2
        Text { text: root.title; color: Theme.text; font.pixelSize: 14; font.family: Theme.fontUi; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Text { visible: root.desc !== ""; text: root.desc; color: Theme.muted; font.pixelSize: 12; font.family: Theme.fontUi; Layout.fillWidth: true; wrapMode: Text.WordWrap }
    }
    RowLayout { id: slot; Layout.alignment: Qt.AlignVCenter | Qt.AlignRight; spacing: 8 }
}
