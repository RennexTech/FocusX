import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FocusX

Item {
    id: page
    property string joke: fun.joke()
    property var meme: fun.meme()
    property string tip: fun.tip()
    property string quote: fun.quote()
    property string duckSays: "Quack? (Explain your bug to me.)"

    Flickable {
        anchors.fill: parent
        contentWidth: width; contentHeight: grid.implicitHeight + 56
        clip: true; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }
        ColumnLayout {
            id: grid
            x: 28; y: 28; width: parent.width - 56; spacing: 18
            Text { text: "Lounge"; color: Theme.text; font.pixelSize: 26; font.bold: true; font.family: Theme.fontUi }
            Text { text: page.quote; color: Theme.accent; font.pixelSize: 18; font.bold: true; font.family: Theme.fontUi }

            RowLayout {
                Layout.fillWidth: true; spacing: 18
                Card {
                    Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
                    title: "DEV JOKE"
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: page.joke; color: Theme.text; font.pixelSize: 17; font.family: Theme.fontUi }
                    Text { text: fun.jokeCount() + " jokes in rotation, no repeats until you have seen them all"; color: Theme.muted; font.pixelSize: 12 }
                    RowLayout { spacing: 8
                        FxButton { text: "Another one"; primary: true; onClicked: page.joke = fun.joke() }
                        FxButton { text: "Copy"; onClicked: sys.copyText(page.joke) } }
                    Item { Layout.preferredHeight: 6 }
                    Text { text: "BREAK TIP"; color: Theme.muted; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.5 }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: page.tip; color: Theme.text; font.pixelSize: 15 }
                    FxButton { text: "New tip"; onClicked: page.tip = fun.tip() }
                }
                Card {
                    Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
                    title: "MEME GENERATOR  (" + fun.memeCount() + " built in)"
                    MemeCard { Layout.fillWidth: true; meme: page.meme }
                    FxButton { text: "Fresh meme"; primary: true; onClicked: page.meme = fun.meme() }
                }
            }

            Card {
                Layout.fillWidth: true
                title: "RUBBER DUCK DEBUGGER"
                RowLayout {
                    Layout.fillWidth: true; spacing: 14
                    Text { text: "\uD83E\uDD86"; font.pixelSize: 54 }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 8
                        FxField { id: bug; Layout.fillWidth: true; placeholderText: "Explain your bug to the duck..."
                            onAccepted: { page.duckSays = fun.duck(text); sounds.play("quack") } }
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: page.duckSays; color: Theme.accent; font.pixelSize: 15; font.italic: true }
                    }
                    FxButton { text: "Explain"; primary: true; onClicked: { page.duckSays = fun.duck(bug.text); sounds.play("quack") } }
                }
            }

            Card {
                Layout.fillWidth: true
                title: "SHORTCUTS"
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pixelSize: 13; lineHeight: 1.4
                    text: "Windows global hotkeys (Settings > System):\nCtrl+Alt+F6  start / pause focus\nCtrl+Alt+F7  show / hide floating timer\nCtrl+Alt+F8  show / hide floating clock\nCtrl+Alt+F9  show FocusX\n\nOn the floating windows: drag to move, right-click for the menu, mouse wheel = opacity, Ctrl+wheel = size, double-click the timer to start / pause." }
            }
        }
    }
}
