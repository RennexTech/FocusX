import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FocusX

Popup {
    id: pop
    property int day: 0
    property int slot: 0
    property string pickedColor: "#2979FF"
    property int focusMin: 0
    property int breakSec: 0
    modal: true
    anchors.centerIn: Overlay.overlay
    width: 440
    padding: 22
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { color: Theme.panel; radius: 16; border.color: Theme.line }

    function openFor(d, s) {
        day = d; slot = s
        var c = timetable.cell(d, s)
        title.text = c.title
        notes.text = c.notes
        pickedColor = c.color !== "" ? c.color : timetable.palette()[s % 8]
        focusMin = c.focusMin
        breakSec = c.breakSec
        open()
        title.forceActiveFocus()
    }
    function save() {
        timetable.setCell(day, slot, { title: title.text, color: pickedColor, focusMin: focusMin, breakSec: breakSec, notes: notes.text })
        close()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12
        Text { text: timeSrc.dayName(pop.day) + "  \u00B7  " + (timetable.timeSlots[pop.slot] ? timetable.timeSlots[pop.slot].label : ""); color: Theme.muted; font.pixelSize: 13; font.bold: true; font.letterSpacing: 1 }
        FxField { id: title; Layout.fillWidth: true; placeholderText: "Activity (e.g. Django ORM)"; onAccepted: pop.save() }
        Text { text: "COLOR"; color: Theme.muted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.5 }
        Flow {
            Layout.fillWidth: true; spacing: 8
            Repeater {
                model: timetable.palette()
                delegate: Rectangle {
                    required property string modelData
                    width: 30; height: 30; radius: 15; color: modelData
                    border.width: pop.pickedColor === modelData ? 3 : 0; border.color: Theme.text
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: pop.pickedColor = modelData }
                }
            }
        }
        SettingRow { title: "Focus length"; desc: "0 = use the default from Settings"
            FxStepper { from: 0; to: 240; step: 5; value: pop.focusMin; suffix: " min"; onEdited: function(v) { pop.focusMin = v } } }
        SettingRow { title: "Break length"; desc: "0 = use the default from Settings"
            FxStepper { from: 0; to: 3600; step: 15; value: pop.breakSec; suffix: " s"; onEdited: function(v) { pop.breakSec = v } } }
        FxField { id: notes; Layout.fillWidth: true; placeholderText: "Notes (optional)" }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8
            FxButton { text: "Clear cell"; flat: true; onClicked: { timetable.clearCell(pop.day, pop.slot); pop.close() } }
            FxButton { text: "Cancel"; onClicked: pop.close() }
            FxButton { text: "Save"; primary: true; onClicked: pop.save() }
        }
    }
}
