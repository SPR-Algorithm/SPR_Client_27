// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Fusion as Fusion
import "Tactical" as Tactical

Fusion.Button {
    id: button
    property color accent: "#96d9ff"
    property bool primary: false
    property bool tab: false
    property bool selected: false
    implicitHeight: 40
    implicitWidth: Math.max(80, label.implicitWidth + 32)
    hoverEnabled: true
    padding: 0
    font.pixelSize: tab ? 19 : 16
    font.bold: primary || selected
    opacity: enabled ? 1 : 0.48

    contentItem: Text {
        id: label
        text: button.text
        color: button.primary ? "#0e1f2b" : button.selected ? button.accent
            : button.tab && !button.hovered ? "#a3b9c8" : "#eaf3fa"
        font: button.font
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        color: button.primary ? (button.down ? Qt.darker(button.accent, 1.23)
            : button.hovered ? Qt.lighter(button.accent, 1.14) : button.accent)
            : button.down ? "#38556a" : button.hovered ? "#2c4355"
            : button.tab ? button.selected ? "#213848" : "transparent" : "#233747"
        border.color: button.visualFocus ? "#ffffff" : button.hovered ? button.accent
            : button.tab || button.primary ? "transparent" : "#4b6476"
        radius: button.tab ? 0 : 3
        Behavior on color { ColorAnimation { duration: 100 } }
        Tactical.SignalRail {
            active: button.enabled && (button.hovered || button.visualFocus)
            accent: button.primary ? "#102533" : button.accent
            duration: 245
        }
        Rectangle {
            visible: button.tab && button.selected
            anchors.bottom: parent.bottom
            width: parent.width
            height: 3
            color: button.accent
        }
    }
}
