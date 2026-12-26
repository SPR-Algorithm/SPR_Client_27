// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import "Tactical" as Tactical

Rectangle {
    id: section
    required property string title
    required property string glyph
    property string hint
    property color accent: "#8ed1fc"
    property color hintColor: "#a9bdcb"
    default property alias body: content.data
    color: "#182836"
    border.color: "#3c5263"
    Item {
        id: content
        anchors.fill: parent
        anchors.margins: 18
        anchors.topMargin: 63
    }
    Rectangle {
        x: 1
        y: 1
        height: 46
        width: section.width - 2
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Qt.tint("#1b2b38", Qt.alpha(section.accent, 0.16)) }
            GradientStop { position: 1; color: "#1a2d3d" }
        }
        Rectangle { width: 4; height: parent.height; color: section.accent }
        Tactical.SignalRail { accent: section.accent; delay: 90 }
        Tactical.DashboardGlyph {
            x: 16
            anchors.verticalCenter: parent.verticalCenter
            kind: section.glyph
            width: 23
            height: 23
            tint: section.accent
        }
        Text {
            x: 47
            anchors.verticalCenter: parent.verticalCenter
            text: section.title
            font.pixelSize: 19
            font.bold: true
            color: "#f2f7fb"
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 17
            anchors.verticalCenter: parent.verticalCenter
            text: section.hint
            font.pixelSize: 15
            color: section.hintColor
        }
    }
}
