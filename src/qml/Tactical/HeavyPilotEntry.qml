// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import "DashboardFormat.js" as Format

// A short, non-interactive arrival ribbon. It never mutates the reported form.
Item {
    id: entry
    property int seatId: 1
    readonly property bool blue: seatId >= 100
    readonly property int number: seatId % 100
    readonly property bool heavy: number === 1
    readonly property string title: (blue ? "蓝方 B" : "红方 R") + number + "  /  "
        + (heavy ? "重装操作台" : number === 6 ? "空中系统" : "步兵")
    visible: phase < 1
    property var deck: null
    readonly property bool hero: (deck?.heavy?.installedAt ?? 0) > 0
    readonly property string form: hero ? "英雄形态"
                                        : typeof deck?.heavy?.allowed === "boolean" ? "工程形态" : "形态待同步"
    property real phase: 1
    readonly property color team: Format.heavyAccent(blue)
    readonly property real reveal: Math.min(1, phase * 3.4)
    readonly property real retreat: Math.max(0, (phase - 0.70) / 0.30)
    readonly property real extent: (1 - Math.pow(1 - reveal, 3)) * (1 - retreat * retreat)
    signal finished()

    function cancel() {
        arrival.stop()
        phase = 1
    }

    function play() {
        arrival.stop()
        phase = 0
        arrival.start()
    }

    NumberAnimation {
        id: arrival
        target: entry
        property: "phase"
        to: 1
        duration: 1480
        onFinished: entry.finished()
    }
    Item {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: entry.heavy ? 0 : -entry.height * .11
        clip: true
        width: 850
        height: 160
        scale: entry.heavy ? Math.min(entry.width / width, entry.height / height)
                           : Math.min(entry.width / 2120, entry.height / 1200)
        opacity: Math.min(1, entry.phase * 9) * (1 - entry.retreat)
        Canvas {
            id: aura
            anchors.fill: parent
            Connections {
                target: entry
                function onPhaseChanged() { aura.requestPaint() }
            }
            onPaint: {
                const ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                const t = entry.phase
                const reach = entry.extent
                if (reach <= 0)
                    return
                ctx.save()
                ctx.translate(425, 80)
                for (let side = 0; side < 2; side++) {
                    ctx.save()
                    ctx.scale(side === 1 ? 1 : -1, 1)
                    const span = 408 * reach
                    const gradient = ctx.createLinearGradient(0, 0, span, 0)
                    gradient.addColorStop(0, "#f5101f2a")
                    gradient.addColorStop(.56, Qt.tint("#ed182430", Qt.alpha(entry.team, .22)))
                    gradient.addColorStop(1, Qt.alpha(entry.team, 0))
                    ctx.fillStyle = gradient
                    ctx.beginPath()
                    ctx.moveTo(-1, -48)
                    ctx.lineTo(span, -48)
                    ctx.lineTo(span - 52, 48)
                    ctx.lineTo(-1, 48)
                    ctx.closePath()
                    ctx.fill()
                    ctx.strokeStyle = entry.team
                    ctx.lineWidth = 2
                    ctx.beginPath()
                    ctx.moveTo(0, -48)
                    ctx.lineTo(span * .68, -48)
                    ctx.lineTo(span * .73, -60)
                    ctx.lineTo(span * .92, -60)
                    ctx.moveTo(0, 48)
                    ctx.lineTo(span * .57, 48)
                    ctx.lineTo(span * .64, 39)
                    ctx.lineTo(span * .82, 39)
                    ctx.stroke()
                    for (let i = 0; i < 6; ++i) {
                        const x = span * .71 + i * 13 + 9 * Math.sin(6 * t - i * .45)
                        ctx.globalAlpha = (.92 - i * .14) * reach
                        ctx.strokeStyle = t > .45 ? "#ffe3a4" : entry.team
                        ctx.lineWidth = 5
                        ctx.beginPath()
                        ctx.moveTo(x - 14, -18)
                        ctx.lineTo(x, 0)
                        ctx.lineTo(x - 14, 18)
                        ctx.stroke()
                    }
                    ctx.lineWidth = 1.5
                    for (let j = 0; j < 27; ++j) {
                        const xi = 18 + j * 13
                        if (xi > span * .92) break
                        const glow = Math.max(0, 1 - Math.abs(xi - (t * 620 - 60)) / 74)
                        ctx.globalAlpha = .3 + glow * .7
                        ctx.strokeStyle = glow > .65 ? "#fff4dc" : entry.team
                        for (const dir of [-1, 1]) {
                            ctx.beginPath()
                            ctx.moveTo(xi, dir * 66)
                            ctx.lineTo(xi, dir * (69 + (j % 4 === 0 ? 4 : 0) + 6 * glow))
                            ctx.stroke()
                        }
                    }
                    ctx.restore()
                }
                ctx.translate(-146, 0)
                for (let k = 0; k < 3; k++) {
                    const start = t * 5.2 + k * 2.0944
                    ctx.strokeStyle = k === 0 ? "#ffe2a5" : entry.team
                    ctx.lineWidth = k === 0 ? 3 : 1.4
                    ctx.beginPath()
                    ctx.arc(0, 0, 57 * reach, start, start + 1.55)
                    ctx.stroke()
                }
                ctx.restore()
            }
        }
        Image {
            x: 226
            y: 38
            width: 106
            height: 84
            fillMode: Image.PreserveAspectFit
            scale: entry.extent
            opacity: entry.extent
            source: Format.portrait(entry.blue, entry.number, entry.hero)
        }
        Column {
            x: 358 + (1 - entry.extent) * 55
            anchors.verticalCenter: parent.verticalCenter
            opacity: entry.extent
            spacing: 2
            Text {
                text: entry.title
                font.pixelSize: 24
                font.bold: true
                color: "#f6fbff"
            }
            Text {
                text: entry.heavy ? entry.form : "战术总览"
                font.pixelSize: 18
                color: entry.hero ? Format.heavyGold() : entry.team
                font.bold: true
            }
        }
        Rectangle {
            width: 146
            height: 94
            y: 33
            x: -width + (parent.width + width) * Math.min(1, entry.phase / .72)
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "transparent" }
                GradientStop { position: .9; color: Qt.alpha(entry.phase < .36 ? entry.team : Format.heavyGold(), .37) }
                GradientStop { position: 1; color: "transparent" }
            }
        }
    }
}
