// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Fusion as Fusion

Fusion.ComboBox {
    id: box
    implicitHeight: 39
    implicitWidth: 170
    leftPadding: 13
    rightPadding: 32
    hoverEnabled: true
    font.pixelSize: 16
    palette.window: "#192b3a"
    palette.button: "#1b3445"
    palette.buttonText: "#e2f0fa"
    palette.base: "#142634"
    palette.text: "#e2f0fa"
    palette.windowText: "#e2f0fa"
    palette.highlight: "#305873"
    palette.highlightedText: "#f3faff"

    contentItem: Text {
        text: box.displayText
        font: box.font
        color: box.enabled ? "#e2f0fa" : "#8ba2b1"
        textFormat: Text.PlainText
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Item {
        x: box.width - 26
        y: (box.height - height) / 2
        width: 14
        height: 10
        rotation: box.down ? 180 : 0
        Repeater {
            model: 2
            Rectangle {
                required property int index
                x: index * 5
                y: 4
                width: 8
                height: 2
                rotation: index ? -42 : 42
                color: "#9ec1d7"
            }
        }
    }
    background: Rectangle {
        color: box.down ? "#233e50" : "#101f2c"
        border.color: box.hovered || box.down || box.visualFocus ? "#90d3fd" : "#405769"
        radius: 3
    }
}
