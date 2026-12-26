// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick

// Follow a panel seam. No shader, texture grab, hit target or video overlay.
Item {
    id: rail
    property color accent: "#8ed1fc"
    property bool reverse: false
    property bool ambient: false
    property int delay: 0
    property int duration: Math.min(2050, Math.max(810, Math.round(650 + width * 1.18)))
    property real travel: 1
    property bool active: true
    readonly property bool ready: visible && active && width > 1
    readonly property bool awake: ready && ambient && Application.state === Qt.ApplicationActive
    readonly property real intensity: Math.max(0, Math.min(1, travel * 7, (1 - travel) * 6))

    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    height: 7
    clip: true
    opacity: active ? 1 : 0
    z: 3
    enabled: false
    function sweep() {
        if (ready)
            motion.restart()
    }
    onReadyChanged: {
        if (ready) sweep()
        else {
            motion.stop()
            travel = 1
        }
    }
    Component.onCompleted: sweep()
    SequentialAnimation {
        id: motion
        PauseAnimation { duration: rail.delay }
        NumberAnimation {
            target: rail
            property: "travel"
            from: 0
            to: 1
            duration: rail.duration
            easing.type: Easing.InOutQuad
        }
    }
    Timer {
        // No per-frame updates while the rail is at rest.
        running: rail.awake
        repeat: true
        interval: 6100
        onTriggered: if (!motion.running) rail.sweep()
    }
    Item {
        id: strip
        anchors.fill: parent
        transform: Scale { origin.x: strip.width / 2; xScale: rail.reverse ? -1 : 1 }
        readonly property real reach: Math.min(width * .42, 265)
        Rectangle {
            anchors.bottom: parent.bottom
            height: 2
            width: Math.min(35, strip.width * .1)
            color: rail.accent
            opacity: .56
        }
        Item {
            visible: rail.intensity > 0
            opacity: rail.intensity
            anchors.bottom: parent.bottom
            x: (strip.width + 20 + strip.reach * .46) * rail.travel
            width: 1
            height: parent.height
            // A soft leading edge and two fine traces run inside the panel seam.
            Rectangle {
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 7
                width: strip.reach * .82
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.alpha(rail.accent, 0) }
                    GradientStop { position: .78; color: Qt.alpha(rail.accent, .16) }
                    GradientStop { position: 1; color: Qt.alpha(rail.accent, .48) }
                }
            }
            Repeater {
                model: 2
                Rectangle {
                    required property int index
                    x: -strip.reach * (.76 + .21 * index) * (.65 + rail.travel * .55)
                    y: index === 0 ? 2 : 4
                    height: 1
                    width: strip.reach * (index === 0 ? .42 : .21)
                    color: rail.accent
                    opacity: .65 - index * .28
                }
            }
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                width: strip.reach
                height: 2
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.alpha(rail.accent, 0) }
                    GradientStop { position: .72; color: Qt.alpha(rail.accent, .72) }
                    GradientStop { position: 1; color: "#effaff" }
                }
            }
            Repeater {
                model: 3
                Rectangle {
                    required property int index
                    x: -4 - index * 6
                    y: 1
                    width: 3
                    height: 6
                    rotation: 28
                    antialiasing: true
                    color: index === 0 ? "#effaff" : rail.accent
                    opacity: 1 - index * .23
                }
            }
        }
    }
}
