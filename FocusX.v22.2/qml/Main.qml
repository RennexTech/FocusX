import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import FocusX

ApplicationWindow {
    id: win
    objectName: "mainWindow"
    width: 1180
    height: 760
    minimumWidth: 940
    minimumHeight: 620
    visible: !startHidden
    title: "FocusX - Deep Work Protocol"
    color: Theme.bg

    property int page: 0
    property bool tableFull: false
    readonly property var nav: [
        { label: "Focus", icon: "\u25F7" }, { label: "Timetable", icon: "\u25A6" }, { label: "Tasks", icon: "\u2611" },
        { label: "Stats", icon: "\u2593" }, { label: "Settings", icon: "\u2699" }, { label: "Lounge", icon: "\u263A" }
    ]

    function showMain() { show(); raise(); requestActivate() }
    function goPage(i) { page = i }
    function quitApp() { Qt.quit() }
    function requestClose() {
        if (pomo.hardcoreActive) { showMinimized(); return }   // Hardcore Day: the X only minimizes
        if (!pomo.canQuit()) return
        if (settings.closeToTray) { hide(); return }
        if (pomo.quitNeedsConfirm()) confirm.open(); else quitApp()
    }
    onClosing: function(close) { close.accepted = false; requestClose() }
    onTableFullChanged: visibility = tableFull ? Window.FullScreen : Window.Windowed

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ------------------------------------------------ sidebar
        Rectangle {
            visible: !win.tableFull
            Layout.fillHeight: true
            Layout.preferredWidth: 208
            color: Theme.panel
            Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.line }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 6
                RowLayout {
                    Layout.bottomMargin: 10
                    Rectangle {
                        Layout.preferredWidth: 38; Layout.preferredHeight: 38; radius: 19; color: Theme.bg; border.color: Theme.accent; border.width: 3
                        Rectangle { width: 3; height: 13; radius: 1.5; color: Theme.text; x: 17.5; y: 7 }
                        Rectangle { width: 3; height: 10; radius: 1.5; color: Theme.accent; x: 17.5; y: 17.5; rotation: -50; transformOrigin: Item.Top }
                    }
                    ColumnLayout {
                        spacing: 0
                        Text { text: "FocusX"; color: Theme.text; font.pixelSize: 22; font.bold: true; font.family: Theme.fontUi }
                        Text { text: "v" + sys.version + "  \u00B7  Qt"; color: Theme.muted; font.pixelSize: 11; font.family: Theme.fontUi }
                    }
                }
                // live timer pill
                Rectangle {
                    Layout.fillWidth: true; Layout.preferredHeight: 62; radius: 12
                    color: Theme.bg; border.color: Theme.alpha(Theme.stateColor(pomo.state, pomo.warning), 0.7)
                    Column {
                        anchors.centerIn: parent
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: pomo.label; color: Theme.stateColor(pomo.state, pomo.warning); font.pixelSize: 11; font.bold: true; font.letterSpacing: 2 }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: pomo.timeText; color: Theme.text; font.pixelSize: 26; font.bold: true; font.family: Theme.fontMono }
                    }
                }
                Rectangle {
                    visible: pomo.hardcoreActive
                    Layout.fillWidth: true; Layout.preferredHeight: 44; radius: 10
                    color: Theme.alpha(Theme.bad, 0.18); border.color: Theme.bad
                    Column { anchors.centerIn: parent
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "HARDCORE DAY"; color: Theme.bad; font.pixelSize: 12; font.bold: true; font.letterSpacing: 2 }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: pomo.hardcoreLeft + " left"; color: Theme.text; font.pixelSize: 12; font.family: Theme.fontMono } }
                }
                Item { Layout.preferredHeight: 8 }
                Repeater {
                    model: win.nav
                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true; Layout.preferredHeight: 42; radius: 10
                        color: win.page === index ? Theme.alpha(Theme.accent, 0.16) : (ma.containsMouse ? Theme.panel2 : "transparent")
                        Rectangle { visible: win.page === index; width: 3; height: 20; radius: 1.5; color: Theme.accent; anchors.verticalCenter: parent.verticalCenter }
                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 14; spacing: 12
                            Text { text: modelData.icon; color: win.page === index ? Theme.accent : Theme.muted; font.pixelSize: 18; Layout.preferredWidth: 22; horizontalAlignment: Text.AlignHCenter }
                            Text { text: modelData.label; color: win.page === index ? Theme.text : Theme.muted; font.pixelSize: 15; font.bold: win.page === index; font.family: Theme.fontUi }
                        }
                        MouseArea { id: ma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: win.page = index }
                    }
                }
                Item { Layout.fillHeight: true }
                // level badge
                Rectangle {
                    Layout.fillWidth: true; Layout.preferredHeight: 64; radius: 12; color: Theme.bg; border.color: Theme.line
                    readonly property var lv: { stats.rev; return stats.level() }
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 10; spacing: 4
                        Text { text: "LV " + parent.parent.lv.level + "  " + parent.parent.lv.title; color: Theme.text; font.pixelSize: 13; font.bold: true; font.family: Theme.fontUi; elide: Text.ElideRight; Layout.fillWidth: true }
                        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 6; radius: 3; color: Theme.line
                            Rectangle { width: parent.width * Math.max(0.02, parent.parent.parent.lv.frac); height: parent.height; radius: 3; color: Theme.accent } }
                        Text { text: timeSrc.ntpLabel; color: Theme.muted; font.pixelSize: 10; elide: Text.ElideRight; Layout.fillWidth: true }
                    }
                }
            }
        }

        // ------------------------------------------------ pages
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: win.page
            FocusPage {}
            TimetablePage { onFullToggled: win.tableFull = !win.tableFull; full: win.tableFull }
            TasksPage {}
            StatsPage {}
            SettingsPage {}
            LoungePage {}
        }
    }

    Popup {
        id: confirm
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 380; padding: 20
        background: Rectangle { color: Theme.panel; radius: 14; border.color: Theme.line }
        ColumnLayout {
            anchors.fill: parent
            spacing: 14
            Text { text: "Quit FocusX?"; color: Theme.text; font.pixelSize: 20; font.bold: true }
            Text { text: "A focus session is running. Quitting now wilts your tree."; color: Theme.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true; font.pixelSize: 14 }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                FxButton { text: "Keep focusing"; primary: true; onClicked: confirm.close() }
                FxButton { text: "Quit"; danger: true; onClicked: { pomo.abandon(); win.quitApp() } }
            }
        }
    }
}
