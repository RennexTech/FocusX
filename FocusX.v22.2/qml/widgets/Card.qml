import QtQuick
import QtQuick.Layouts
import FocusX

Rectangle {
    id: root
    property string title: ""
    property int pad: 16
    default property alias content: body.data
    color: Theme.panel
    radius: 14
    border.color: Theme.line
    border.width: 1
    implicitWidth: 300
    implicitHeight: col.implicitHeight + pad * 2
    ColumnLayout {
        id: col
        anchors.fill: parent
        anchors.margins: root.pad
        spacing: 10
        Text {
            visible: root.title !== ""
            text: root.title
            color: Theme.muted
            font.pixelSize: 12
            font.bold: true
            font.letterSpacing: 1.2
            font.family: Theme.fontUi
        }
        ColumnLayout { id: body; Layout.fillWidth: true; spacing: 10 }
    }
}
