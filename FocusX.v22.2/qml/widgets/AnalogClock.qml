import QtQuick
import QtQuick.Shapes
import FocusX

Item {
    id: root
    property real msOfDay: 0
    property bool live: true
    property string style: "classic"      // classic | minimal | roman | neon | mono
    property bool numbers: true
    property bool ticks: true
    property bool seconds: true
    property bool smooth: true
    property bool showDate: true
    property bool ring: true
    property bool digital: false
    property bool h24: true
    property real ringFrac: 0
    property color ringColor: Theme.accent
    property string bgMode: "solid"       // solid | glass | none
    property real glassAlpha: 0.55
    property string digitalText: ""
    property string dateText: ""

    implicitWidth: 300
    implicitHeight: 300
    readonly property real w: Math.min(width, height)
    readonly property real ringW: ring ? w * 0.028 : 0
    readonly property real rad: w / 2 - (ring ? ringW * 1.9 : w * 0.03)     // radius of the face content
    readonly property real hrs: (msOfDay / 3600000) % 12
    readonly property real mins: (msOfDay / 60000) % 60
    readonly property real secs: smooth ? (msOfDay / 1000) % 60 : Math.floor((msOfDay / 1000) % 60)
    function lum(c) { return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b }
    function custom(v, fallback) { return (v && v.length >= 4) ? v : fallback }
    readonly property color faceBase: custom(settings.clockFaceColor, bgMode === "glass" ? "#0B0D14" : Theme.panel)
    readonly property color fg: bgMode === "none" ? "#FFFFFF" : (lum(faceBase) < 0.55 ? "#F2F2F2" : "#1B1B1B")
    readonly property color dim: Qt.rgba(fg.r, fg.g, fg.b, 0.55)
    readonly property color numCol: custom(settings.clockNumColor, isNeon ? Theme.accent : fg)
    readonly property color handCol: custom(settings.clockHandColor, fg)
    readonly property color minCol: custom(settings.clockHandColor, isNeon ? Theme.accent2 : fg)
    readonly property color secCol: custom(settings.clockSecColor, isNeon ? Theme.accent : Theme.bad)
    readonly property color tickMajor: custom(settings.clockTickColor, isNeon ? Theme.accent : fg)
    readonly property color tickMinor: custom(settings.clockTickColor, dim)
    readonly property real nScale: settings.clockNumScale / 100.0
    readonly property real hScale: settings.clockHandScale / 100.0
    readonly property bool isNeon: style === "neon"
    readonly property var arabic: ["1","2","3","4","5","6","7","8","9","10","11","12"]
    readonly property var roman: ["I","II","III","IV","V","VI","VII","VIII","IX","X","XI","XII"]

    Timer {
        interval: root.smooth ? 33 : 250
        repeat: true
        running: root.live && root.visible
        triggeredOnStart: true
        onTriggered: root.msOfDay = timeSrc.msOfDay()
    }

    Item {
        id: sq
        width: root.w; height: root.w
        anchors.centerIn: parent

        // face
        Rectangle {
            anchors.fill: parent
            anchors.margins: root.ring ? root.ringW * 1.3 : 0
            radius: width / 2
            color: root.bgMode === "none" ? "transparent" : (root.bgMode === "solid" ? root.faceBase : Qt.rgba(root.faceBase.r, root.faceBase.g, root.faceBase.b, root.glassAlpha))
            border.width: root.isNeon ? Math.max(2, root.w * 0.01) : ((root.bgMode === "none" || !settings.clockBorder) ? 0 : 1)
            border.color: root.isNeon ? Theme.accent : Theme.line
        }

        // pomodoro progress ring
        Shape {
            visible: root.ring
            anchors.fill: parent
            layer.enabled: true
            layer.samples: 4
            ShapePath {
                strokeColor: Theme.alpha(root.dim, 0.25)
                strokeWidth: root.ringW
                fillColor: "transparent"
                PathAngleArc { centerX: sq.width / 2; centerY: sq.height / 2; radiusX: sq.width / 2 - root.ringW / 2 - 1; radiusY: radiusX; startAngle: 0; sweepAngle: 360 }
            }
            ShapePath {
                strokeColor: root.ringFrac > 0.004 ? root.ringColor : "transparent"
                strokeWidth: root.ringW
                capStyle: ShapePath.RoundCap
                fillColor: "transparent"
                PathAngleArc {
                    centerX: sq.width / 2; centerY: sq.height / 2
                    radiusX: sq.width / 2 - root.ringW / 2 - 1; radiusY: radiusX
                    startAngle: -90
                    sweepAngle: 360 * Math.max(0.001, Math.min(1, root.ringFrac))
                }
            }
        }

        // tick marks
        Repeater {
            model: root.ticks ? 60 : 0
            delegate: Item {
                required property int index
                readonly property bool major: index % 5 === 0
                width: sq.width; height: sq.height
                rotation: index * 6
                visible: root.style !== "minimal" || major
                Rectangle {
                    readonly property bool dot: root.style === "mono" || root.style === "minimal"
                    width: dot ? (major ? root.w * 0.022 : root.w * 0.01) : (major ? root.w * 0.013 : root.w * 0.006)
                    height: dot ? width : (major ? root.w * 0.05 : root.w * 0.024)
                    radius: dot ? width / 2 : width / 2
                    color: major ? root.tickMajor : root.tickMinor
                    x: sq.width / 2 - width / 2
                    y: sq.height / 2 - root.rad + root.w * 0.005
                }
            }
        }

        // numbers
        Repeater {
            model: root.numbers ? 12 : 0
            delegate: Text {
                required property int index
                readonly property real a: (index + 1) * Math.PI / 6
                readonly property real rad: root.rad * (root.style === "roman" ? 0.74 : 0.73)
                visible: root.style !== "minimal" || (index + 1) % 3 === 0
                text: root.style === "roman" ? root.roman[index] : root.arabic[index]
                color: root.numCol
                font.pixelSize: root.w * (root.style === "roman" ? 0.062 : 0.085) * root.nScale
                font.family: root.style === "roman" ? Theme.fontSerif : (root.style === "mono" ? Theme.fontMono : Theme.fontUi)
                font.bold: root.style !== "roman" && root.style !== "minimal"
                x: sq.width / 2 + Math.sin(a) * rad - implicitWidth / 2
                y: sq.height / 2 - Math.cos(a) * rad - implicitHeight / 2
            }
        }

        Text {
            visible: root.showDate && root.dateText !== ""
            anchors.horizontalCenter: parent.horizontalCenter
            y: sq.height * 0.30
            text: root.dateText
            color: root.dim
            font.pixelSize: root.w * 0.042
            font.family: Theme.fontUi
            font.letterSpacing: 1
        }
        Text {
            visible: root.digital
            anchors.horizontalCenter: parent.horizontalCenter
            y: sq.height * 0.62
            text: root.digitalText
            color: root.fg
            font.pixelSize: root.w * 0.065
            font.family: Theme.fontMono
            font.bold: true
        }

        // hands
        Item {
            width: sq.width; height: sq.height; rotation: root.hrs * 30
            Rectangle { width: root.w * 0.03 * root.hScale; height: root.rad * 0.5; radius: width / 2; color: root.handCol; x: parent.width / 2 - width / 2; y: parent.height / 2 - height }
        }
        Item {
            width: sq.width; height: sq.height; rotation: root.mins * 6
            Rectangle { width: root.w * 0.02 * root.hScale; height: root.rad * 0.76; radius: width / 2; color: root.minCol; x: parent.width / 2 - width / 2; y: parent.height / 2 - height }
        }
        Item {
            visible: root.seconds
            width: sq.width; height: sq.height; rotation: root.secs * 6
            Rectangle { width: Math.max(2, root.w * 0.008 * root.hScale); height: root.rad * 0.84 + root.rad * 0.16; radius: width / 2; color: root.secCol; x: parent.width / 2 - width / 2; y: parent.height / 2 - root.rad * 0.84 }
        }
        Rectangle { width: root.w * 0.045; height: width; radius: width / 2; color: root.seconds ? root.secCol : root.handCol; anchors.centerIn: parent }
        Rectangle { width: root.w * 0.018; height: width; radius: width / 2; color: root.faceBase; anchors.centerIn: parent }
    }
}
