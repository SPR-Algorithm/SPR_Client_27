// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick

Row {
    id: status
    required property string text
    property bool active: false
    property color accent: "#8ce6c2"
    spacing: 9
    Rectangle {
        width: 9
        height: 9
        radius: 5
        anchors.verticalCenter: parent.verticalCenter
        color: status.active ? status.accent : "#627a8b"
    }
    Text {
        text: status.text
        color: status.active ? status.accent : "#abbfce"
        font.pixelSize: 16
    }
}
