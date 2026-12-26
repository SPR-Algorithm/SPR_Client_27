// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import "DashboardFormat.js" as Format

Item {
    id: root
    property var controller: null
    property var game: null
    property var analyzer: null
    property bool transforming: false
    property bool active: false
    property bool exchangeAvailable: false
    readonly property int seat: active ? (game?.currentRobotId ?? 0) : 0
    readonly property bool blue: seat === 101
    readonly property var link: active ? (controller?.status ?? ({})) : ({})
    readonly property var dashboard: active ? (analyzer?.dashboardData ?? ({})) : ({})
    readonly property var robot: active ? (game?.myRobot ?? ({})) : ({})
    readonly property var heavy: robot.heavy ?? ({})
    readonly property color accent: Format.heavyAccent(blue)
    readonly property color gold: Format.heavyGold()
    readonly property color mint: "#92e6be"
    readonly property color sky: "#91d7ff"
    readonly property string message: {
        if (link.previewPort)
            return "本机联调 · 禁止转发"
        if (link.fault || link.requested)
            return link.note
        if (!link.open)
            return "按 P 接入控制器"
        if (!link.inputFresh)
            return "等待控制器输入"
        if (!link.refereeConnected)
            return "等待重装车位连接"
        return link.canForward ? "按 P 连接车端机械臂" : "当前阶段不可连接"
    }
    readonly property string changes: {
        const own = ((blue ? dashboard.blueRobots : dashboard.redRobots) || []).find(car => car.id === seat)
        const events = (own?.effects || []).map(effect => effect.label + " " + effect.left + "s")
        for (const hit of (dashboard.injury || []))
            events.push(hit.label + " " + hit.value)
        if (dashboard.economyDelta)
            events.push("己方金币 " + (dashboard.economyDelta > 0 ? "+" : "") + dashboard.economyDelta)
        return events.join("  ·  ") || (robot.isClientConnected ? "暂无新变化" : "等待车况数据")
    }
    property real progress: 1
    function play() { entrance.restart() }
    NumberAnimation {
        id: entrance
        target: root
        property: "progress"
        from: 0
        to: 1
        duration: 1050
        easing.type: Easing.OutQuad
    }
    onActiveChanged: if (!active) entrance.stop()

    component Label: Text {
        font.pixelSize: 13
        color: "#cadde9"
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }
    component Axis: Column {
        id: axis
        required property int index
        readonly property bool gripper: index === 6
        readonly property bool fresh: !!root.link.inputFresh
        readonly property bool reported: !!root.link.feedbackFresh
        readonly property real input: !fresh ? 0 : gripper ? root.link.inputGripper : root.link.inputJoints[index]
        readonly property real feedback: !reported ? 0 : gripper ? root.link.robotGripper : root.link.robotJoints[index]
        spacing: 4
        readonly property real unfold: Math.min(1, Math.max(0,
            (root.progress - .15 - .09 * Math.abs(index - 3)) * 3.2))
        opacity: unfold
        transform: Translate {
            x: (3 - axis.index) * 23 * (1 - axis.unfold)
            y: -12 * (1 - axis.unfold)
        }
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: axis.gripper ? "夹爪" : "J" + (axis.index + 1)
            font.bold: true
        }
        Rectangle {
            width: parent.width - 6
            anchors.horizontalCenter: parent.horizontalCenter
            height: 5
            color: "#465b69"
            Rectangle {
                visible: axis.fresh
                x: axis.gripper ? 0 : Math.min(0.5, (1 + axis.input / 10000) * .5) * parent.width
                width: Math.abs(axis.input) / (axis.gripper ? 10000 : 20000) * parent.width
                height: parent.height
                color: root.sky
            }
            Rectangle {
                visible: axis.reported
                x: (axis.gripper ? axis.feedback / 10000 : 0.5 + axis.feedback / 20000) * (parent.width - 3)
                y: -2
                width: 3
                height: 9
                color: root.mint
            }
        }
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: axis.fresh ? Math.round(axis.input / 100) + "%" : "—"
            color: root.sky
        }
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: axis.reported ? Math.round(axis.feedback / 100) + "%" : "—"
            color: root.mint
        }
    }

    Item {
        anchors.centerIn: parent
        width: 508
        height: 200
        scale: Math.min(root.width / width, root.height / height)
        opacity: Math.min(1, root.progress * 3)
        transform: Translate { y: 52 * Math.pow(1 - root.progress, 3) }
        Rectangle {
            x: 6
            y: 8
            width: 496
            height: 158
            color: "#ed132330"
            border.color: Qt.alpha(root.accent, .65)
            clip: true
            Rectangle {
                width: parent.width - 2
                height: 32
                SignalRail {
                    active: root.active
                    accent: root.heavy.installedAt > 0 ? root.gold : root.accent
                    reverse: root.blue
                    onAccentChanged: sweep()
                }
                x: 1
                y: 1
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.alpha(root.accent, .33) }
                    GradientStop { position: 1; color: Qt.alpha(root.accent, .03) }
                }
            }
            RowLayout {
                x: 12
                width: 472
                height: 34
                spacing: 12
                Label {
                    text: (root.blue ? "B1" : "R1") + "   机械臂"
                    color: root.accent
                    font.pixelSize: 15
                    font.bold: true
                }
                Label {
                    objectName: "pilotHeavyFormStatus"
                    text: root.transforming ? "变形中" : Format.heavyStatus(root.heavy)
                    color: !root.transforming && root.heavy.installedAt > 0 ? root.gold
                        : root.transforming || root.heavy.allowed === true ? root.accent : "#dfedf6"
                }
                Item { Layout.fillWidth: true }
                Label {
                    Layout.maximumWidth: 224
                    text: root.message
                    font.bold: true
                    color: root.link.fault ? "#ff997f" : root.link.forwarding ? root.mint : root.gold
                }
            }
            Column {
                x: 12
                y: 42
                spacing: 3
                Label { text: "通道"; font.bold: true }
                Item { height: 8; width: 1 }
                Label { text: "输入"; color: root.sky }
                Label { text: "回传"; color: root.mint }
            }
            Row {
                x: 55
                y: 42
                spacing: 3
                Repeater {
                    model: 7
                    Axis { width: 59 }
                }
            }
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 123; width: 472 * Math.min(1, root.progress * 2)
                height: 1; color: "#435865"
            }
            Repeater {
                model: 2
                Rectangle {
                    required property int index
                    visible: root.progress < 1
                    x: 248 + (index ? 1 : -1) * root.progress * 240
                    y: 2; width: 2; height: 121
                    color: root.accent
                    opacity: Math.sin(root.progress * Math.PI) * .77
                }
            }
            RowLayout {
                x: 12
                y: 124
                opacity: Math.max(0, Math.min(1, (root.progress - .46) * 3))
                height: 32
                width: 472
                spacing: 11
                Label { text: "车况"; font.bold: true; color: root.accent }
                Label { Layout.fillWidth: true; text: root.changes }
                Label {
                    text: root.link.inputFresh ? (root.link.held ? "使能键按下" : "使能键松开") : "无输入"
                    color: root.link.held ? root.gold : "#b2c6d3"
                }
            }
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 169
            height: 24
            width: 496
            color: "#d913222e"
            Label {
                anchors.centerIn: parent
                font.pixelSize: 12
                text: "P 设置   ·   Ctrl+T 指挥屏   ·   Tab 战况   ·   M 地图   ·   "
                     + (root.exchangeAvailable ? "H 兑换" : "H 兑换未开放")
            }
        }
    }
}
