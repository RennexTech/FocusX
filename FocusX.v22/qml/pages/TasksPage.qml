import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FocusX

Item {
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 28
        spacing: 16
        Text { text: "Tasks"; color: Theme.text; font.pixelSize: 26; font.bold: true; font.family: Theme.fontUi }
        Text { text: "Pick the active task and every finished pomodoro is logged against it."; color: Theme.muted; font.pixelSize: 13 }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            FxField { id: input; Layout.fillWidth: true; placeholderText: "Add a task and press Enter"; onAccepted: { tasks.add(text, est.value); text = "" } }
            FxStepper { id: est; from: 0; to: 20; value: 0; suffix: " \uD83C\uDF45"; onEdited: function(v) { est.value = v } }
            FxButton { text: "Add"; primary: true; onClicked: { tasks.add(input.text, est.value); input.text = "" } }
            FxButton { text: "Clear done"; onClicked: tasks.clearDone() }
        }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: { tasks.rev; return tasks.items }
            ScrollBar.vertical: ScrollBar { }
            delegate: Rectangle {
                required property var modelData
                required property int index
                width: list.width; height: 56; radius: 12
                color: Theme.panel
                border.color: tasks.active === index ? Theme.accent : Theme.line
                border.width: tasks.active === index ? 2 : 1
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 14; anchors.rightMargin: 12; spacing: 12
                    Rectangle {
                        Layout.preferredWidth: 24; Layout.preferredHeight: 24; radius: 7
                        color: modelData.done ? Theme.good : "transparent"; border.color: modelData.done ? Theme.good : Theme.muted; border.width: 2
                        Text { anchors.centerIn: parent; visible: modelData.done; text: "\u2713"; color: "#08121A"; font.bold: true }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: tasks.toggleDone(index) }
                    }
                    Text { Layout.fillWidth: true; text: modelData.text; color: modelData.done ? Theme.muted : Theme.text; font.strikeout: modelData.done; font.pixelSize: 16; elide: Text.ElideRight; font.family: Theme.fontUi }
                    Text { text: modelData.pomos + (modelData.est > 0 ? " / " + modelData.est : "") + " \uD83C\uDF45"; color: Theme.muted; font.pixelSize: 14; font.family: Theme.fontMono }
                    FxButton { text: tasks.active === index ? "Active" : "Work on this"; active: tasks.active === index; implicitHeight: 32; fontSize: 12; onClicked: tasks.setActive(tasks.active === index ? -1 : index) }
                    FxButton { text: "\u2715"; flat: true; implicitHeight: 32; implicitWidth: 36; onClicked: tasks.remove(index) }
                }
            }
            Text { anchors.centerIn: parent; visible: list.count === 0; text: "No tasks yet. Add one above."; color: Theme.muted; font.pixelSize: 15 }
        }
    }
}
