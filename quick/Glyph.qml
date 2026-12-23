import QtQuick
Image {
    Accessible.ignored: true
    property string role: "storage"
    property color ink: "white"
    property bool dark: true
    source: role ? "image://glyph/" + role + "/" + ink.toString().replace("#", "") + "/" + (dark ? "dark" : "light") : ""
    sourceSize: Qt.size(96, 96)
    fillMode: Image.PreserveAspectFit
    smooth: true
    asynchronous: false
}
