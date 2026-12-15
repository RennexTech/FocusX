import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FocusX

Item {
    id: page
    readonly property var today: { stats.rev; return stats.today() }
    readonly property var totals: { stats.rev; return stats.totals() }
    readonly property var week: { stats.rev; return stats.week() }
    readonly property var lv: { stats.rev; return stats.level() }
    readonly property var heat: { stats.rev; return stats.heatmap(20) }
    readonly property var garden: { stats.rev; return stats.garden(48) }
    readonly property var topList: { stats.rev; return stats.topTasks(6) }
    readonly property var ach: { stats.rev; return stats.achievements() }
    property string exported: ""
    function heatColor(m, future) {
        if (future) return "transparent"
        if (m <= 0) return Theme.line
        var a = m < 30 ? 0.3 : m < 90 ? 0.55 : m < 180 ? 0.8 : 1.0
        return Theme.alpha(Theme.accent, a)
    }

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: col.implicitHeight + 56
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }
        ColumnLayout {
            id: col
            x: 28; y: 28; width: parent.width - 56
            spacing: 18
            Text { text: "Stats"; color: Theme.text; font.pixelSize: 26; font.bold: true; font.family: Theme.fontUi }

            // headline numbers
            RowLayout {
                Layout.fillWidth: true
                spacing: 14
                Repeater {
                    model: [
                        { k: "TODAY", v: page.today.minutes + " min", s: page.today.sessions + " / " + settings.dailyGoal + " sessions" },
                        { k: "STREAK", v: stats.rev >= 0 ? stats.streak() + " days" : "", s: "best " + stats.bestStreak() },
                        { k: "ALL TIME", v: page.totals.hours + " h", s: page.totals.sessions + " sessions" },
                        { k: "LEVEL " + page.lv.level, v: page.lv.title, s: page.lv.into + " / " + page.lv.need + " xp" }
                    ]
                    delegate: Card {
                        required property var modelData
                        Layout.fillWidth: true; Layout.preferredWidth: 1
                        ColumnLayout {
                            spacing: 2
                            Text { text: modelData.k; color: Theme.muted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.5 }
                            Text { text: modelData.v; color: Theme.accent; font.pixelSize: 26; font.bold: true; font.family: Theme.fontUi; elide: Text.ElideRight; Layout.fillWidth: true }
                            Text { text: modelData.s; color: Theme.muted; font.pixelSize: 12 }
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14
                Card {
                    Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
                    title: "LAST 7 DAYS (MINUTES)"
                    RowLayout {
                        Layout.fillWidth: true; Layout.preferredHeight: 170
                        spacing: 10
                        readonly property real mx: { var m = 30; for (var i = 0; i < page.week.length; i++) m = Math.max(m, page.week[i].minutes); return m }
                        Repeater {
                            model: page.week
                            delegate: ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true; Layout.fillHeight: true; spacing: 4
                                Item { Layout.fillHeight: true; Layout.fillWidth: true
                                    Text { anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: bar.top; text: modelData.minutes > 0 ? modelData.minutes : ""; color: Theme.muted; font.pixelSize: 11 }
                                    Rectangle { id: bar; anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter
                                        width: Math.min(40, parent.width - 6); height: Math.max(3, (parent.height - 18) * modelData.minutes / parent.parent.parent.mx)
                                        radius: 6; color: modelData.today ? Theme.accent : Theme.alpha(Theme.accent, 0.45) } }
                                Text { Layout.alignment: Qt.AlignHCenter; text: modelData.label; color: modelData.today ? Theme.text : Theme.muted; font.pixelSize: 12 }
                            }
                        }
                    }
                }
                Card {
                    Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
                    title: "TOP TASKS"
                    Repeater {
                        model: page.topList
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Text { Layout.fillWidth: true; text: modelData.task; color: Theme.text; font.pixelSize: 14; elide: Text.ElideRight }
                            Text { text: modelData.minutes + " min"; color: Theme.accent; font.pixelSize: 13; font.family: Theme.fontMono }
                        }
                    }
                    Text { visible: page.topList.length === 0; text: "Finish a session to see your top tasks."; color: Theme.muted; font.pixelSize: 13 }
                }
            }

            // GitHub-style heatmap
            Card {
                Layout.fillWidth: true
                title: "FOCUS HEATMAP (20 WEEKS)"
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 7 * 18
                    Repeater {
                        model: page.heat
                        delegate: Rectangle {
                            required property var modelData
                            x: modelData.col * 19; y: modelData.row * 18
                            width: 15; height: 15; radius: 4
                            color: page.heatColor(modelData.minutes, modelData.future)
                            ToolTip.visible: hm.containsMouse && !modelData.future
                            ToolTip.text: modelData.date + ": " + modelData.minutes + " min"
                            MouseArea { id: hm; anchors.fill: parent; hoverEnabled: true }
                        }
                    }
                }
            }

            // garden
            Card {
                Layout.fillWidth: true
                title: "FOCUS GARDEN  (finished = grows, given up = wilts)"
                Flow {
                    Layout.fillWidth: true
                    spacing: 4
                    Repeater {
                        model: page.garden
                        delegate: Text {
                            required property var modelData
                            text: modelData.icon; font.pixelSize: 30
                            ToolTip.visible: gm.containsMouse
                            ToolTip.text: (modelData.task || "(no task)") + "  -  " + modelData.minutes + " min  -  " + modelData.when
                            MouseArea { id: gm; anchors.fill: parent; hoverEnabled: true }
                        }
                    }
                }
                Text { visible: page.garden.length === 0; text: "Your garden is empty. Finish a focus session to plant your first sprout."; color: Theme.muted; font.pixelSize: 13 }
            }

            Card {
                Layout.fillWidth: true
                title: "ACHIEVEMENTS"
                GridLayout {
                    Layout.fillWidth: true
                    columns: 3; columnSpacing: 10; rowSpacing: 10
                    Repeater {
                        model: page.ach
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 62
                            radius: 10; color: modelData.unlocked ? Theme.alpha(Theme.accent, 0.12) : Theme.bg
                            border.color: modelData.unlocked ? Theme.accent : Theme.line
                            opacity: modelData.unlocked ? 1 : 0.55
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 10
                                Text { text: modelData.unlocked ? modelData.icon : "\uD83D\uDD12"; font.pixelSize: 26 }
                                ColumnLayout { spacing: 0; Layout.fillWidth: true
                                    Text { text: modelData.name; color: Theme.text; font.pixelSize: 14; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                    Text { text: modelData.desc; color: Theme.muted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true } }
                            }
                        }
                    }
                }
            }

            Card {
                Layout.fillWidth: true
                title: "EXPORT"
                RowLayout {
                    spacing: 8
                    FxButton { text: "CSV"; onClicked: page.exported = stats.exportAs("csv") }
                    FxButton { text: "Markdown"; onClicked: page.exported = stats.exportAs("md") }
                    FxButton { text: "JSON"; onClicked: page.exported = stats.exportAs("json") }
                    FxButton { text: "Open folder"; onClicked: sys.openPath(sys.dataDir) }
                    Item { Layout.fillWidth: true }
                    FxButton { text: "Wipe history"; danger: true; onClicked: wipe.open() }
                }
                Text { visible: page.exported !== ""; text: "Saved: " + page.exported; color: Theme.accent; font.pixelSize: 12; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere }
            }
        }
    }

    Popup {
        id: wipe
        modal: true; anchors.centerIn: Overlay.overlay; width: 360; padding: 20
        background: Rectangle { color: Theme.panel; radius: 14; border.color: Theme.line }
        ColumnLayout {
            anchors.fill: parent; spacing: 14
            Text { text: "Wipe all history?"; color: Theme.text; font.pixelSize: 20; font.bold: true }
            Text { text: "This deletes every session, your streak and achievements."; color: Theme.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            RowLayout { Layout.alignment: Qt.AlignRight
                FxButton { text: "Cancel"; onClicked: wipe.close() }
                FxButton { text: "Wipe"; danger: true; onClicked: { stats.clearAll(); wipe.close() } } }
        }
    }
}
