pragma Singleton
import QtQuick

QtObject {
    readonly property var themes: ({
        "Cyber Blue": { bg: "#121212", panel: "#1A1A1A", panel2: "#232323", line: "#2E2E2E", text: "#F2F2F2", muted: "#8A8A8A", accent: "#00E5FF", accent2: "#448AFF", good: "#00E676", bad: "#FF1744" },
        "Matrix":     { bg: "#070B07", panel: "#0C130C", panel2: "#131D13", line: "#1E2E1E", text: "#D6FFD6", muted: "#6F9A6F", accent: "#00FF66", accent2: "#00C853", good: "#00E676", bad: "#FF1744" },
        "Dracula":    { bg: "#1E1F29", panel: "#282A36", panel2: "#323442", line: "#44475A", text: "#F8F8F2", muted: "#8F93B5", accent: "#BD93F9", accent2: "#8BE9FD", good: "#50FA7B", bad: "#FF5555" },
        "Nord":       { bg: "#242933", panel: "#2E3440", panel2: "#3B4252", line: "#434C5E", text: "#ECEFF4", muted: "#8E9BB3", accent: "#88C0D0", accent2: "#81A1C1", good: "#A3BE8C", bad: "#BF616A" },
        "Synthwave":  { bg: "#171227", panel: "#211A3A", panel2: "#2B2250", line: "#3C2F6B", text: "#F5F0FF", muted: "#9C8FC8", accent: "#FF4FD8", accent2: "#36F1FF", good: "#3DFFB0", bad: "#FF3D6E" },
        "Midnight":   { bg: "#0B1020", panel: "#111832", panel2: "#18224A", line: "#25306A", text: "#E8ECFF", muted: "#7F8BBF", accent: "#6C8CFF", accent2: "#B388FF", good: "#4DFFB4", bad: "#FF5C7A" },
        "Mono":       { bg: "#0D0D0D", panel: "#161616", panel2: "#202020", line: "#303030", text: "#FFFFFF", muted: "#8C8C8C", accent: "#FFFFFF", accent2: "#BDBDBD", good: "#00E676", bad: "#FF1744" },
        "Light":      { light: true, bg: "#F3F5F8", panel: "#FFFFFF", panel2: "#EDF0F5", line: "#D5DAE3", text: "#1B2230", muted: "#6B7588", accent: "#0B6EFD", accent2: "#00A3A3", good: "#1E9E54", bad: "#D8283B" },
        "Cream":      { light: true, bg: "#F6EFDF", panel: "#FFF9EC", panel2: "#F0E6CF", line: "#DACFB4", text: "#33291A", muted: "#8A7B5E", accent: "#0D7C86", accent2: "#3558A8", good: "#3A8F4B", bad: "#BF3A2B" },
        "Mint":       { light: true, bg: "#EAF5EF", panel: "#F8FFFB", panel2: "#DDEFE5", line: "#BFDCCB", text: "#17352A", muted: "#5E8473", accent: "#00875A", accent2: "#1565C0", good: "#2E9E5B", bad: "#C62828" },
        "Paper":      { light: true, bg: "#F4EFE6", panel: "#FBF8F2", panel2: "#EFE8DA", line: "#D8CFBD", text: "#2B2A27", muted: "#85806F", accent: "#0277BD", accent2: "#3949AB", good: "#2E7D32", bad: "#C62828" }
    })
    readonly property var t: themes[settings.theme] !== undefined ? themes[settings.theme] : themes["Cyber Blue"]
    readonly property color bg: t.bg
    readonly property color panel: t.panel
    readonly property color panel2: t.panel2
    readonly property color line: t.line
    readonly property color text: t.text
    readonly property color muted: t.muted
    readonly property color accent: (settings.accent && settings.accent.length >= 4) ? settings.accent : t.accent
    readonly property color accent2: t.accent2
    readonly property color good: t.good
    readonly property color bad: t.bad
    readonly property bool light: t.light === true
    readonly property color overlay: (settings.overlayBg && settings.overlayBg.length >= 4) ? settings.overlayBg : "#0A0A0A"
    function lum(c) { return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b }
    readonly property bool overlayDark: lum(overlay) < 0.55

    readonly property string fontUi: Qt.platform.os === "windows" ? "Segoe UI" : (Qt.platform.os === "osx" ? "Helvetica Neue" : "Sans Serif")
    readonly property string fontMono: Qt.platform.os === "windows" ? "Consolas" : (Qt.platform.os === "osx" ? "Menlo" : "DejaVu Sans Mono")
    readonly property string fontSerif: Qt.platform.os === "windows" ? "Georgia" : (Qt.platform.os === "osx" ? "Times New Roman" : "Serif")
    readonly property real ui: settings.uiScale / 100.0

    function stateColor(state, warning) {
        if (state === 1) return warning ? bad : accent
        if (state === 2) return bad
        if (state === 3) return accent2
        return muted
    }
    function alpha(c, a) { return Qt.rgba(c.r, c.g, c.b, a) }
}
