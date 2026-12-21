// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick

// Only a vehicle report changes the reading. A missing report is distinct from OFF.
Rectangle {
    id: badge
    required property int reading
    property bool compact: false
    readonly property string label: ["关闭", "搜索", "识别", "锁定", "故障"][reading] ?? (compact ? "—" : "未上报")
    readonly property color ink: ["#afbdca", "#85cdfb", "#ffd284", "#92f1c4", "#ff9287"][reading] ?? "#9aaebb"
    implicitWidth: Math.ceil(caption.implicitWidth) + (compact ? 7 : 25)
    implicitHeight: compact ? 14 : 17
    radius: 2
    color: Qt.tint("#eb0d1d2a", Qt.alpha(ink, .07 + pulse * .24))
    border.color: Qt.alpha(ink, .29 + pulse * .65)
    property real pulse: 0
    onReadingChanged: {
        if (visible && reading > 0)
            ping.restart()
        else {
            ping.stop()
            pulse = 0
        }
    }
    NumberAnimation {
        id: ping
        target: badge
        property: "pulse"
        from: 1; to: 0; duration: 420
        easing.type: Easing.OutCubic
    }
    Item {
        x: 5
        anchors.verticalCenter: parent.verticalCenter
        width: 10; height: 10
        visible: !badge.compact
        rotation: 45 * badge.pulse
        scale: 1 + badge.pulse * .35
        Repeater {
            model: 4
            Item {
                required property int index
                anchors.fill: parent
                rotation: index * 90
                Rectangle { width: 4; height: 1; color: badge.ink }
                Rectangle { width: 1; height: 4; color: badge.ink }
            }
        }
        Rectangle {
            anchors.centerIn: parent
            width: 4; height: 4; radius: 2
            visible: badge.reading >= 2
            color: badge.ink
        }
    }
    Text {
        id: caption
        anchors.verticalCenter: parent.verticalCenter
        x: badge.compact ? 3 : 19
        text: "自瞄 " + badge.label
        color: badge.ink
        font.pixelSize: badge.compact ? 9 : 11
        font.bold: badge.reading > 0
    }
}
