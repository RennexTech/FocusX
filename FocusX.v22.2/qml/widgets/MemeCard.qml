import QtQuick
import QtQuick.Layouts
import FocusX

Rectangle {
    id: root
    property var meme: ({ kind: "classic", a: "", b: "", c: "", d: "" })
    radius: 12
    color: meme.kind === "classic" ? "#101820" : Theme.panel2
    border.color: Theme.line
    implicitHeight: meme.kind === "classic" ? 230 : (meme.kind === "drake" ? 210 : 250)
    clip: true

    // ---- classic top/bottom caption
    Item {
        anchors.fill: parent
        visible: root.meme.kind === "classic"
        Rectangle { anchors.fill: parent; gradient: Gradient { GradientStop { position: 0; color: "#1B2A3A" } GradientStop { position: 1; color: "#0B1119" } } }
        Text { anchors.centerIn: parent; text: "\u2328"; font.pixelSize: 90; color: Theme.alpha("#FFFFFF", 0.08) }
        Text {
            width: parent.width - 24; x: 12; y: 12
            text: root.meme.a; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
            color: "white"; style: Text.Outline; styleColor: "black"
            font.family: "Impact"; font.bold: true; font.pixelSize: 26
        }
        Text {
            width: parent.width - 24; x: 12; anchors.bottom: parent.bottom; anchors.bottomMargin: 12
            text: root.meme.b; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
            color: "white"; style: Text.Outline; styleColor: "black"
            font.family: "Impact"; font.bold: true; font.pixelSize: 26
        }
    }
    // ---- drake: nope / yep
    ColumnLayout {
        anchors.fill: parent
        visible: root.meme.kind === "drake"
        spacing: 0
        Repeater {
            model: [ { t: root.meme.a, ok: false }, { t: root.meme.b, ok: true } ]
            delegate: Rectangle {
                required property var modelData
                Layout.fillWidth: true; Layout.fillHeight: true
                color: modelData.ok ? Theme.alpha(Theme.good, 0.12) : Theme.alpha(Theme.bad, 0.12)
                RowLayout {
                    anchors.fill: parent; anchors.margins: 14; spacing: 16
                    Rectangle {
                        Layout.preferredWidth: 64; Layout.preferredHeight: 64; radius: 32
                        color: modelData.ok ? Theme.good : Theme.bad
                        Text { anchors.centerIn: parent; text: modelData.ok ? "\u2713" : "\u2715"; color: "#08121A"; font.pixelSize: 34; font.bold: true }
                    }
                    Text { Layout.fillWidth: true; text: modelData.t; color: Theme.text; font.pixelSize: 18; font.bold: true; wrapMode: Text.WordWrap; font.family: Theme.fontUi }
                }
            }
        }
    }
    // ---- expanding brain
    ColumnLayout {
        anchors.fill: parent
        visible: root.meme.kind === "brain"
        spacing: 0
        Repeater {
            model: [root.meme.a, root.meme.b, root.meme.c, root.meme.d]
            delegate: Rectangle {
                required property var modelData
                required property int index
                Layout.fillWidth: true; Layout.fillHeight: true
                color: index % 2 ? Theme.alpha(Theme.accent, 0.06) : "transparent"
                RowLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 16
                    Item {
                        Layout.preferredWidth: 60; Layout.fillHeight: true
                        Rectangle {
                            anchors.centerIn: parent
                            width: 20 + index * 11; height: width; radius: width / 2
                            color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.25 + 0.25 * index)
                            border.color: Theme.accent; border.width: 2
                        }
                    }
                    Text { Layout.fillWidth: true; text: modelData || ""; color: Theme.text; font.pixelSize: 15 + index; font.bold: index === 3; wrapMode: Text.WordWrap; font.family: Theme.fontUi }
                }
            }
        }
    }
}
