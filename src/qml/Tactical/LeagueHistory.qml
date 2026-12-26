pragma ComponentBehavior: Bound

import QtQuick

Rectangle {
    id: root

    required property var samples
    required property bool blue
    required property bool duel
    required property bool fresh
    required property int cursorAge
    signal inspect(int age)

    readonly property color accent: blue ? "#91cfff" : "#ff998a"
    readonly property string side: blue ? "blue" : "red"
    readonly property int last: samples.length - 1
    readonly property int now: last < 0 ? 0 : samples[last].time
    readonly property int at: cursorAge < 0 ? last : samples.findIndex(s => s.time === now + cursorAge)
    readonly property int span: last < 0 ? 0 : samples[0].time - now
    readonly property int delta: last < 0 ? 0 : samples[last][side] - samples[0][side]
    readonly property var bounds: {
        let lo = duel ? 200 : 600
        let hi = 0
        for (const s of samples) {
            hi = Math.max(hi, s.red, s.blue)
            lo = Math.min(lo, s.red, s.blue)
        }
        const step = duel ? 20 : 50
        const bottom = Math.max(0, Math.floor(lo / step) * step - step)
        return [bottom, Math.max(bottom + 2 * step, Math.ceil(hi / step) * step)]
    }

    objectName: side + "LeagueHistory"
    color: "#d8101d28"
    border.color: Qt.alpha(accent, .42)
    radius: 2
    onVisibleChanged: if (!visible && hover.hovered) inspect(-1)
    onSamplesChanged: chart.requestPaint()

    DashboardTitleBar {
        x: 1; y: 1
        width: parent.width - 2
        icon: "analysis"
        title: root.duel ? "血量走势" : "控制度走势"
        titleSize: 12
        tint: root.accent
        topColor: Qt.tint("#243342", Qt.alpha(root.accent, .16))
        trailing: root.cursorAge >= 0 ? root.cursorAge + "s 前"
                  : root.fresh ? "近 " + root.span + " s" : "上次记录"
    }

    Row {
        x: 11; y: 29
        spacing: 7
        Text {
            text: root.at >= 0 ? root.samples[root.at][root.side] : "—"
            color: "#f6faff"
            font.family: "Bahnschrift"
            font.pixelSize: root.height < 140 ? 16 : 21
            font.bold: true
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.cursorAge >= 0 ? (root.at < 0 ? "未上报" : "历史读数")
                  : "净变化 " + (root.delta > 0 ? "+" : "") + root.delta
            color: root.cursorAge >= 0 ? "#d4e2ef" : root.accent
            font.pixelSize: 11
        }
    }

    Canvas {
        id: chart
        anchors.fill: parent
        anchors.margins: 12
        anchors.topMargin: root.height < 140 ? 55 : 62
        anchors.bottomMargin: 23
        opacity: root.fresh ? 1 : .6
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        function px(age) { return 4 + (width - 8) * (1 - age / 60) }
        function py(value) {
            return height - 4 - (height - 8) * (value - root.bounds[0]) / (root.bounds[1] - root.bounds[0])
        }
        onPaint: {
            const c = getContext("2d")
            c.clearRect(0, 0, width, height)
            if (width < 10 || height < 10 || root.last < 1)
                return
            c.lineWidth = 1
            c.strokeStyle = "#364a59"
            c.beginPath()
            for (let i = 0; i <= 4; ++i) {
                const x = px(i * 15)
                c.moveTo(x, 0)
                c.lineTo(x, height)
            }
            for (let j = 0; j <= 2; ++j) {
                c.moveTo(4, j * height / 2)
                c.lineTo(width - 4, j * height / 2)
            }
            c.stroke()
            const fill = c.createLinearGradient(0, 0, 0, height)
            fill.addColorStop(0, Qt.alpha(root.accent, .44))
            fill.addColorStop(1, Qt.alpha(root.accent, .03))
            c.lineWidth = 2
            c.strokeStyle = root.accent
            // Draw each uninterrupted run independently, without bridging missing reports.
            let first = 0
            for (let i = 0; i <= root.last; ++i) {
                const s = root.samples[i]
                const x = px(s.time - root.now)
                const y = py(s[root.side])
                if (first === i) {
                    c.beginPath()
                    c.moveTo(x, y)
                } else {
                    c.lineTo(x, y)
                }
                if (i === root.last || s.time - root.samples[i+1].time > 1) {
                    c.stroke()
                    c.lineTo(x, height)
                    c.lineTo(px(root.samples[first].time - root.now), height)
                    c.closePath()
                    c.fillStyle = fill
                    c.fill()
                    c.fillStyle = root.accent
                    c.fillRect(x - 2, y - 2, 4, 4)
                    first = i + 1
                }
            }
        }
        HoverHandler {
            id: hover
            cursorShape: Qt.CrossCursor
            onPointChanged: if (hovered)
                root.inspect(Math.round(60 * Math.max(0, Math.min(1, (chart.width - 4 - point.position.x) / (chart.width - 8)))))
            onHoveredChanged: if (!hovered) root.inspect(-1)
        }
        Rectangle {
            x: chart.px(root.cursorAge)
            width: 1; height: parent.height
            color: "#dfefff"
            visible: root.cursorAge >= 0
        }
        Rectangle {
            visible: root.at >= 0
            x: chart.px(Math.max(0, root.cursorAge)) - 4
            y: root.at < 0 ? 0 : chart.py(root.samples[root.at][root.side]) - 4
            width: 8; height: 8; radius: 4
            color: "#ffffff"; border.color: root.accent; border.width: 2
        }
    }

    Row {
        x: chart.x
        y: parent.height - 18
        width: chart.width
        Repeater {
            model: ["−60s", "−30s", root.fresh ? "现在" : "末次"]
            Text {
                required property int index
                required property string modelData
                width: chart.width / 3
                text: modelData
                font.pixelSize: 10
                color: "#9eb3c5"
                horizontalAlignment: index === 0 ? Text.AlignLeft : index === 1 ? Text.AlignHCenter : Text.AlignRight
            }
        }
    }
}
