pragma ComponentBehavior: Bound

import QtQuick 2.15
import "DashboardFormat.js" as Format

Item {
    id: root

    required property bool blue
    required property string teamName
    required property bool structures
    required property var stats
    property bool compact: false
    property real baseEntrance: 1
    property real outpostEntrance: 1
    readonly property string side: blue ? "blue" : "red"
    readonly property color accent: blue ? "#85c6f2" : "#fa9083"
    readonly property var controller: stats.controllerRed ?? stats.outpostOwnerRed
    readonly property color outpostAccent: controller === undefined ? accent
        : (controller ? "#ff9d90" : "#8cc8ff")
    readonly property string outpostState: {
        const destroyed = stats.outpostHp === 0
        const team = stats.controllerRed ? "红方" : "蓝方"
        if (stats.controllerRed === undefined)
            return destroyed ? "已摧毁" : ""
        const temporary = stats.outpostControl === 2 || stats.outpostControl === 3
        return (destroyed ? "已摧毁 · " : "") + team + (temporary ? "临时控制" : "完全控制")
    }
    readonly property int leagueMax: stats.duel ? 200 : 600
    readonly property real unit: bars.height / 58
    readonly property int flagSize: compact ? 26 : 33

    function rowShift(entrance: real): real {
        return -(width + 8) * (1 - entrance)
    }

    Row {
        id: teamTitle
        anchors.left: parent.left
        anchors.right: parent.right
        height: root.flagSize
        layoutDirection: root.blue ? Qt.RightToLeft : Qt.LeftToRight
        spacing: 8

        Image {
            width: root.flagSize
            height: root.flagSize
            anchors.verticalCenter: parent.verticalCenter
            source: "qrc:/images/top_mid/" + root.side + "_team_logo.png"
            fillMode: Image.PreserveAspectFit
        }
        Text {
            width: Math.max(0, parent.width - root.flagSize - 45)
            anchors.verticalCenter: parent.verticalCenter
            text: root.teamName
            horizontalAlignment: root.blue ? Text.AlignRight : Text.AlignLeft
            elide: Text.ElideRight
            color: "#f1f5f9"
            font.pixelSize: Math.max(14, Math.min(23, width / 22))
            font.weight: Font.Bold
            style: Text.Raised
            styleColor: "#393238"
        }
        Text {
            width: 29
            anchors.verticalCenter: teamTitle.verticalCenter
            text: root.blue ? "蓝方" : "红方"
            color: root.accent
            font.pixelSize: 11
            horizontalAlignment: root.blue ? Text.AlignLeft : Text.AlignRight
        }
    }

    // Only the lost section lingers. The live bar and label always show the latest packet.
    component DamageTrace: QtObject {
        id: trace
        property var hp
        property var previous
        property real fromHp: 0
        property real fade: 1
        property NumberAnimation release: NumberAnimation {
            target: trace; property: "fade"
            from: 0; to: 1
            duration: 1150
            onRunningChanged: if (!running && bars) bars.requestPaint()
        }
        onHpChanged: {
            if (release && root.visible && root.structures && typeof hp === "number"
                    && typeof previous === "number" && hp < previous) {
                fromHp = Math.max(previous, hp + (fromHp - hp) * (1 - fade))
                release.restart()
            } else if (release) {
                release.stop()
                fade = 1
            }
            previous = hp
        }
        onFadeChanged: if (bars) bars.requestPaint()
    }
    DamageTrace { id: baseLoss; hp: root.stats.baseHp }
    DamageTrace { id: postLoss; hp: root.stats.outpostHp }

    Canvas {
        id: bars
        x: 0
        y: teamTitle.height + 4
        width: parent.width
        height: root.structures ? (root.compact ? 49 : 58) : Math.max(28, root.height - y)
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        function plate(top, bottom, hp, maxHp, isBlue, outlineColor, loss) {
            const ctx = getContext("2d")
            const slope = width * 2.66 / 480
            const upper = width - 1 - slope * top
            const lower = width - 1 - slope * bottom
            const ratio = hp === undefined ? 0 : Math.max(0, Math.min(1, hp / maxHp))
            const y1 = top * root.unit
            const y2 = bottom * root.unit
            ctx.beginPath()
            ctx.moveTo(1, y1)
            ctx.lineTo(upper, y1)
            ctx.lineTo(lower, y2)
            ctx.lineTo(1, y2)
            ctx.closePath()
            ctx.fillStyle = isBlue ? "#283f50" : "#423a3e"
            ctx.fill()
            ctx.strokeStyle = outlineColor
            ctx.lineWidth = 0.7
            ctx.stroke()
            if (loss && loss.fade < 1 && loss.fromHp > hp) {
                const fraction = 1 - Math.pow(loss.fade, 2)
                const end = Math.min(1, ratio + (loss.fromHp - hp) / maxHp * fraction)
                ctx.beginPath()
                ctx.moveTo(1 + (upper - 1) * ratio, y1)
                ctx.lineTo(1 + (upper - 1) * end, y1)
                ctx.lineTo(1 + (lower - 1) * end, y2)
                ctx.lineTo(1 + (lower - 1) * ratio, y2)
                ctx.closePath()
                ctx.fillStyle = Qt.alpha("#ffd998", .78 * fraction)
                ctx.fill()
            }
            if (!ratio)
                return
            const gradient = ctx.createLinearGradient(0, y1, 0, y2)
            gradient.addColorStop(0, isBlue ? "#529dcc" : "#d76455")
            gradient.addColorStop(0.55, isBlue ? "#326987" : "#a74237")
            gradient.addColorStop(1, isBlue ? "#275470" : "#85372f")
            ctx.beginPath()
            ctx.moveTo(1, y1)
            ctx.lineTo(1 + (upper - 1) * ratio, y1)
            ctx.lineTo(1 + (lower - 1) * ratio, y2)
            ctx.lineTo(1, y2)
            ctx.closePath()
            ctx.fillStyle = gradient
            ctx.fill()
        }

        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.save()
            if (root.blue) {
                ctx.translate(width, 0)
                ctx.scale(-1, 1)
            }
            ctx.save()
            ctx.translate(root.rowShift(root.baseEntrance), 0)
            if (!root.structures) {
                plate(2, 53, root.stats.value, root.leagueMax, root.blue, root.accent, null)
                const n = root.stats.duel ? 10 : 12
                for (let i = 1; i < n; ++i) {
                    ctx.beginPath()
                    ctx.moveTo(width * .985 * i / n, height * .05)
                    ctx.lineTo(width * .712 * i / n, height * .90)
                    ctx.lineWidth = i % 4 === 0 ? 2 : 1
                    ctx.strokeStyle = "rgba(12,25,35,0.28)"
                    ctx.stroke()
                }
                ctx.restore()
                ctx.restore()
                return
            }
            plate(4, 27, root.stats.baseHp, 10000, root.blue, root.accent, baseLoss)
            ctx.restore()
            ctx.translate(root.rowShift(root.outpostEntrance), 0)
            plate(34, 51, root.stats.outpostHp, 1000,
                  root.controller === undefined ? root.blue : !root.controller, root.outpostAccent, postLoss)
            ctx.restore()
        }
        Connections {
            target: root
            function onStructuresChanged() { bars.requestPaint() }
            function onStatsChanged() { bars.requestPaint() }
            function onBaseEntranceChanged() { bars.requestPaint() }
            function onOutpostEntranceChanged() { bars.requestPaint() }
        }
    }

    Row {
        id: league
        visible: !root.structures
        objectName: root.side + "LeagueStrip"
        x: root.blue ? root.width - width - 9 : 9
        y: bars.y
        height: bars.height * .94
        spacing: root.compact ? 7 : 11
        layoutDirection: root.blue ? Qt.RightToLeft : Qt.LeftToRight
        opacity: Math.min(1, root.baseEntrance * 3)
        transform: Translate { x: (root.blue ? -1 : 1) * root.rowShift(root.baseEntrance) }

        DashboardGlyph {
            anchors.verticalCenter: parent.verticalCenter
            kind: root.stats.duel ? "recovery" : "control"
            tint: "#ecf6ff"
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.stats.duel ? "步兵血量" : "控制度"
            color: "#f1f7fa"
            font.pixelSize: root.compact ? 11 : 13
            font.bold: true
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: Format.number(root.stats.value)
            color: "white"
            font.family: "Bahnschrift"
            font.pixelSize: root.compact ? 20 : 26
            font.bold: true
            style: Text.Raised
            styleColor: "#7113202b"
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "/ " + root.leagueMax
            color: "#d5e2ea"
            font.family: "Bahnschrift"
            font.pixelSize: root.compact ? 12 : 15
        }
        Rectangle {
            visible: root.stats.gap != null && root.stats.gap !== 0
            anchors.verticalCenter: parent.verticalCenter
            width: hint.implicitWidth + 14
            height: root.compact ? 19 : 23
            color: "#b010202d"
            radius: 2
            Text {
                id: hint
                objectName: root.side + "LeagueHint"
                anchors.centerIn: parent
                text: root.stats.relief ? ("复活读条 −" + root.stats.relief + "%"
                    + (root.width >= 510 ? "   补给回血 " + root.stats.relief + "%/s" : ""))
                    : root.stats.gap > 0 ? "领先 " + root.stats.gap : "落后 " + Math.abs(root.stats.gap)
                color: root.stats.relief ? "#92f0d2" : "#f7fbff"
                font.pixelSize: root.compact ? 10 : 12
                font.bold: true
            }
        }
    }

    Repeater {
        model: root.structures ? [
            { label:"基地", hp:root.stats.baseHp, max:10000, top:4, bottom:27,
              state:root.stats.baseHp === 0 ? "已摧毁"
                    : (["防御 +100%", "装甲闭合", "装甲展开"][root.stats.baseStatus] || "")
                      + (root.stats.baseControl === 2 ? (root.blue ? " · 红方临控" : " · 蓝方临控") : "") },
            { label:root.blue ? "B 前哨" : "R 前哨", hp:root.stats.outpostHp, max:1000, top:34, bottom:51,
              state:root.outpostState }
        ] : []

        Row {
            id: labelRow
            required property var modelData
            required property int index
            readonly property real entrance: index === 0 ? root.baseEntrance : root.outpostEntrance
            x: root.blue ? root.width - width - 8 : 8
            opacity: Math.min(1, entrance * 3)
            transform: Translate {
                x: (root.blue ? -1 : 1) * root.rowShift(labelRow.entrance)
            }
            y: bars.y + modelData.top * root.unit
            height: (modelData.bottom - modelData.top) * root.unit
            layoutDirection: root.blue ? Qt.RightToLeft : Qt.LeftToRight
            spacing: root.compact ? 6 : 9

            Row {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 3
                layoutDirection: root.blue ? Qt.RightToLeft : Qt.LeftToRight
                DashboardGlyph {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 12; height: 12
                    kind: labelRow.index === 0 ? "base" : "outpost"
                    tint: "#e8edf1"
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: labelRow.modelData.label
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    color: "#ffffff"
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.RichText
                text: "<b>" + Format.number(labelRow.modelData.hp) + "</b> <span style='font-size:10px'>/ "
                    + Format.number(labelRow.modelData.max) + "</span>"
                font.family: "Bahnschrift"
                font.pixelSize: labelRow.index === 0 ? (root.compact ? 16 : 18) : 14
                color: "#ffffff"
                style: Text.Raised
                styleColor: "#5a1b2530"
            }
            Row {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 3
                DashboardGlyph {
                    visible: labelRow.index === 0 && root.stats.baseHp !== 0 && root.stats.baseStatus === 0
                    kind: "shield"; tint: "#eaf2f5"; width: 12; height: 12
                    anchors.verticalCenter: parent.verticalCenter
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: labelRow.modelData.state
                    font.pixelSize: 10
                    color: labelRow.index === 1 ? root.outpostAccent : "#ffffff"
                    style: Text.Outline
                    styleColor: "#8911202c"
                }
            }
        }
    }
}
