import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FocusX

Item {
    id: page
    property bool full: false
    signal fullToggled()
    property int curDay: timeSrc.weekday()
    property int curMin: timeSrc.minuteOfDay()
    Timer { interval: 15000; running: page.visible; repeat: true; onTriggered: { page.curDay = timeSrc.weekday(); page.curMin = timeSrc.minuteOfDay() } }

    readonly property int dayW: 84
    readonly property int headH: 56
    readonly property int rowH: 82
    readonly property int nSlots: timetable.timeSlots.length
    readonly property real colW: Math.max(150, (grid.width - dayW - 70) / Math.max(1, nSlots))

    Shortcut { sequence: "Esc"; enabled: page.full && page.visible; onActivated: page.fullToggled() }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 22
        spacing: 14

        // ---------------------------------------------------- toolbar
        Flow {
            Layout.fillWidth: true
            spacing: 10
            Text { text: "Timetable"; color: Theme.text; font.pixelSize: 26; font.bold: true; font.family: Theme.fontUi; height: 40; verticalAlignment: Text.AlignVCenter; rightPadding: 8 }
            FxButton {
                primary: !timetable.running; danger: timetable.running
                text: timetable.running ? "Stop timetable" : "Start timetable"
                onClicked: timetable.running ? timetable.stop() : timetable.start()
            }
            FxChips {
                model: [{label: "Follow the clock", value: "clock"}, {label: "Run in sequence", value: "sequence"}]
                current: settings.ttMode
                onPicked: function(v) { if (!timetable.running) settings.ttMode = v }
            }
            FxButton { text: page.full ? "Exit fullscreen (Esc)" : "Fullscreen"; onClicked: page.fullToggled() }
            FxButton { text: "+ Time slot"; onClicked: { var i = timetable.addSlot("", ""); slotEdit.openFor(i) } }
            FxButton { text: "Presets"; onClicked: presetMenu.popup() }
            FxButton { text: "Clear all cells"; flat: true; onClicked: timetable.clearAll() }
            Menu {
                id: presetMenu
                Repeater { model: timetable.presets(); delegate: MenuItem { required property string modelData; text: modelData; onTriggered: timetable.loadPreset(modelData) } }
            }
        }
        Text {
            Layout.fillWidth: true
            visible: timetable.message !== ""
            text: timetable.message; color: Theme.accent; font.pixelSize: 13
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.muted; font.pixelSize: 12
            text: settings.ttMode === "clock"
                  ? "Follow the clock: each cell runs at its real time of day. The bar fills as the slot passes, then the next activity takes over and the pomodoro starts on it."
                  : "Run in sequence: starts at the first cell left on today's row and plays them back to back from now, each for its slot length."
        }

        // ---------------------------------------------------- grid
        Rectangle {
            id: gridBox
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: Theme.panel; radius: 14; border.color: Theme.line; clip: true

            Flickable {
                id: grid
                anchors.fill: parent
                anchors.margins: 12
                contentWidth: Math.max(width, page.dayW + page.nSlots * page.colW + 70)
                contentHeight: page.headH + settings.ttDays * page.rowH + 20
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.horizontal: ScrollBar { }
                ScrollBar.vertical: ScrollBar { }

                // header: time slots
                Repeater {
                    model: timetable.timeSlots
                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                        x: page.dayW + index * page.colW + 4; y: 0
                        width: page.colW - 8; height: page.headH - 6
                        radius: 10
                        readonly property bool nowIn: page.curMin >= modelData.startMin && page.curMin < modelData.endMin
                        color: nowIn ? Theme.alpha(Theme.accent, 0.18) : Theme.panel2
                        border.color: nowIn ? Theme.accent : Theme.line
                        Text { anchors.centerIn: parent; text: modelData.label; color: nowIn ? Theme.accent : Theme.text; font.pixelSize: 15; font.bold: true; font.family: Theme.fontMono }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: slotEdit.openFor(index) }
                    }
                }
                // day labels + cells
                Repeater {
                    model: settings.ttDays
                    delegate: Item {
                        id: row
                        required property int index
                        readonly property int day: index
                        y: page.headH + index * page.rowH
                        width: grid.contentWidth; height: page.rowH
                        Rectangle {
                            x: 0; y: 3; width: page.dayW - 6; height: page.rowH - 8; radius: 10
                            color: row.day === page.curDay ? Theme.alpha(Theme.accent, 0.18) : Theme.panel2
                            border.color: row.day === page.curDay ? Theme.accent : Theme.line
                            Text { anchors.centerIn: parent; text: timeSrc.dayName(row.day); color: row.day === page.curDay ? Theme.accent : Theme.text; font.pixelSize: 16; font.bold: true; font.family: Theme.fontUi }
                            MouseArea { anchors.fill: parent; acceptedButtons: Qt.RightButton; onClicked: dayMenu.popup() }
                            Menu {
                                id: dayMenu
                                Repeater { model: 7; delegate: MenuItem { required property int index; text: "Copy this day to " + timeSrc.dayName(index); enabled: index !== row.day; onTriggered: timetable.copyDay(row.day, index) } }
                            }
                        }
                        Repeater {
                            model: timetable.timeSlots
                            delegate: Rectangle {
                                id: cellRect
                                required property int index
                                readonly property int slot: index
                                property var c: { timetable.rev; return timetable.cell(row.day, slot) }
                                property real prog: { timetable.progress; timetable.activeSlot; timetable.running; return timetable.cellProgress(row.day, slot) }
                                property int st: { timetable.progress; timetable.activeSlot; timetable.running; return timetable.cellState(row.day, slot) }
                                readonly property color base: c.color !== "" ? c.color : Theme.accent
                                x: page.dayW + slot * page.colW + 4; y: 3
                                width: page.colW - 8; height: page.rowH - 8
                                radius: 10
                                clip: true
                                color: c.empty ? (cma.containsMouse ? Theme.panel2 : "transparent") : Theme.alpha(base, 0.16)
                                border.color: st === 1 ? "#FFFFFF" : (c.empty ? Theme.line : base)
                                border.width: st === 1 ? 3 : 1
                                Rectangle {   // progress fill
                                    visible: !cellRect.c.empty && cellRect.prog > 0
                                    width: parent.width * cellRect.prog; height: parent.height
                                    color: cellRect.st === 1 ? settings.ttProgressColor : Theme.alpha(settings.ttProgressColor, 0.35)
                                    opacity: cellRect.st === 1 ? 0.85 : 1
                                    Behavior on width { NumberAnimation { duration: 400 } }
                                }
                                Column {
                                    anchors.centerIn: parent
                                    width: parent.width - 16
                                    spacing: 2
                                    visible: !cellRect.c.empty
                                    Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: cellRect.c.title; color: "#FFFFFF"; font.pixelSize: 17; font.bold: true; font.family: Theme.fontUi; elide: Text.ElideRight; style: Text.Outline; styleColor: Theme.alpha("#000000", 0.55) }
                                    Text { visible: cellRect.st === 1; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: timetable.remainingText + " left"; color: "#FFFFFF"; font.pixelSize: 12; font.family: Theme.fontMono; style: Text.Outline; styleColor: "#000000" }
                                    Text { visible: cellRect.st === 2; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: "done \u2713"; color: Theme.good; font.pixelSize: 12; font.bold: true }
                                }
                                Text { visible: cellRect.c.empty && cma.containsMouse; anchors.centerIn: parent; text: "+"; color: Theme.muted; font.pixelSize: 26 }
                                MouseArea { id: cma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: editor.openFor(row.day, cellRect.slot) }
                            }
                        }
                    }
                }
            }
        }
    }

    CellEditor { id: editor }

    // time-slot editor
    Popup {
        id: slotEdit
        property int idx: 0
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 360; padding: 22
        background: Rectangle { color: Theme.panel; radius: 16; border.color: Theme.line }
        function openFor(i) {
            idx = i
            var s = timetable.timeSlots[i]
            from.text = s ? s.start : "09:00"
            to.text = s ? s.end : "10:00"
            open()
        }
        ColumnLayout {
            anchors.fill: parent
            spacing: 12
            Text { text: "Time slot"; color: Theme.text; font.pixelSize: 20; font.bold: true }
            RowLayout {
                spacing: 10
                FxField { id: from; Layout.fillWidth: true; inputMask: "00:00"; placeholderText: "11:20"; font.family: Theme.fontMono }
                Text { text: "to"; color: Theme.muted }
                FxField { id: to; Layout.fillWidth: true; inputMask: "00:00"; placeholderText: "12:30"; font.family: Theme.fontMono }
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8
                FxButton { text: "Delete slot"; danger: true; onClicked: { timetable.removeSlot(slotEdit.idx); slotEdit.close() } }
                FxButton { text: "Cancel"; onClicked: slotEdit.close() }
                FxButton { text: "Save"; primary: true; onClicked: { timetable.editSlot(slotEdit.idx, from.text, to.text); slotEdit.close() } }
            }
        }
    }
}
