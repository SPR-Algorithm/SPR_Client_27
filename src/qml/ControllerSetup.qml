// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Fusion as Fusion
import QtQuick.Layouts

Item {
    id: root
    signal interaction()
    required property var link
    required property int profile
    readonly property var snapshot: link?.status ?? ({})
    readonly property var ports: link?.ports ?? []
    readonly property bool preview: !!snapshot.previewPort
    readonly property bool armed: !!snapshot.requested
    readonly property color muted: "#a9becd"
    readonly property color inputColor: "#96d7ff"
    readonly property color feedbackColor: "#8ce6c2"
    readonly property color warning: "#ffb087"
    readonly property string seat: snapshot.seat ? (snapshot.seat >= 100 ? "蓝方 " : "红方 ")
        + snapshot.seat % 100 + " 号" : "未登录车位"
    readonly property string guidance: {
        if (preview)
            return "仅在本机模拟输入，不向车端发送数据"
        if (armed || snapshot.fault)
            return snapshot.note
        if (profile !== 1 && profile !== 2)
            return "请选择 2027 超级对抗赛或联盟赛 3V3"
        if (snapshot.seat !== 1 && snapshot.seat !== 101)
            return "请在选手端设置中登录本队 1 号重装"
        if (!snapshot.inputFresh)
            return "等待串口接收到有效的控制器输入"
        if (!snapshot.refereeConnected)
            return "等待当前重装车位连接裁判系统"
        if (!snapshot.canForward)
            return "当前比赛阶段不可连接"
        return "连接后，按页面提示操作使能键"
    }

    component Caption: Text {
        font.pixelSize: 16
        color: root.muted
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    component SampleBar: RowLayout {
        id: meter
        required property bool remote
        required property int axis
        readonly property bool gripper: axis === 6
        readonly property bool fresh: Boolean(remote ? root.snapshot.feedbackFresh : root.snapshot.inputFresh)
        readonly property real normalized: !fresh ? 0 : (gripper
            ? (remote ? root.snapshot.robotGripper : root.snapshot.inputGripper)
            : (remote ? root.snapshot.robotJoints : root.snapshot.inputJoints)?.[axis] ?? 0) / 10000
        readonly property color tint: remote ? root.feedbackColor : root.inputColor
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        spacing: 12
        Rectangle {
            id: track
            Layout.fillWidth: true
            Layout.preferredHeight: 10
            color: meter.fresh ? "#344e61" : "#253d4e"
            Rectangle {
                x: meter.gripper ? 0 : Math.min(0.5, (1 + meter.normalized) / 2) * track.width
                width: track.width * Math.abs(meter.normalized) * (meter.gripper ? 1 : 0.5)
                height: parent.height
                color: meter.tint
            }
            Rectangle {
                visible: !meter.gripper
                x: Math.floor(parent.width / 2)
                y: -3
                height: parent.height + 6
                width: 1
                color: meter.fresh ? "#ffffff" : "#5a7486"
            }
        }
        Caption {
            objectName: (meter.remote ? "feedbackValue" : "inputValue") + meter.axis
            Layout.preferredWidth: 80
            text: meter.fresh ? (meter.normalized * 100).toFixed(1) + "%" : "—"
            color: meter.fresh ? meter.tint : "#829cac"
            font.pixelSize: 17
            font.bold: meter.fresh
            horizontalAlignment: Text.AlignRight
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 16
        ColumnLayout {
            Layout.fillHeight: true
            Layout.fillWidth: false
            Layout.preferredWidth: 484
            spacing: 14
            TerminalSection {
                Layout.fillWidth: true
                Layout.preferredHeight: 261
                title: "控制器接入"
                glyph: "cable"
                hint: root.preview ? "本机端口  " + root.snapshot.previewPort : "USB 串口    /    8N1"
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 10
                    RowLayout {
                        Layout.fillWidth: true
                        visible: !root.preview
                        spacing: 10
                        TerminalSelect {
                            onActivated: root.interaction()
                            id: serialPort
                            objectName: "controllerSerialPort"
                            Layout.fillWidth: true
                            model: root.ports
                            textRole: "label"
                            valueRole: "name"
                            displayText: count ? currentText : "未发现串口"
                            enabled: !root.snapshot.open && count > 0
                        }
                        TerminalButton {
                            text: "刷新"
                            enabled: !root.snapshot.open
                            onClicked: {
                                root.interaction()
                                root.link.refreshPorts()
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: !root.preview
                        spacing: 12
                        Caption { text: "波特率" }
                        TerminalSelect {
                            onActivated: root.interaction()
                            id: baudRate
                            Layout.fillWidth: true
                            model: [115200, 230400, 460800]
                            enabled: !root.snapshot.open
                        }
                    }
                    Caption {
                        visible: root.preview
                        text: "在项目文件夹打开 CMD，粘贴并运行"
                    }
                    RowLayout {
                        visible: root.preview
                        Layout.fillWidth: true
                        spacing: 9
                        Fusion.TextField {
                            id: command
                            objectName: "controllerPreviewCommand"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 40
                            readOnly: true
                            selectByMouse: true
                            text: root.preview ? "python tools/controller_demo.py " + root.snapshot.previewPort : ""
                            font.family: "Consolas"
                            font.pixelSize: 15
                            color: root.inputColor
                            background: Rectangle { color: "#0e1d29"; border.color: "#405d72"; radius: 3 }
                        }
                        TerminalButton {
                            text: copyTimer.running ? "已复制" : "复制"
                            onClicked: {
                                root.interaction()
                                command.selectAll()
                                command.copy()
                                command.deselect()
                                copyTimer.restart()
                            }
                            Timer { id: copyTimer; interval: 1600 }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        TerminalButton {
                            Layout.fillWidth: true
                            visible: !root.snapshot.open
                            primary: serialPort.currentIndex >= 0
                            text: "打开串口"
                            enabled: serialPort.currentIndex >= 0 && !root.snapshot.open
                            onClicked: {
                                root.interaction()
                                root.link.openSerial(String(serialPort.currentValue), Number(baudRate.currentText))
                            }
                        }
                        TerminalButton {
                            objectName: "localPreviewButton"
                            Layout.fillWidth: true
                            text: root.preview ? "结束本机联调" : root.snapshot.open ? "断开串口" : "本机联调"
                            primary: !root.snapshot.open && serialPort.currentIndex < 0
                            onClicked: {
                                root.interaction()
                                root.snapshot.open ? root.link.closeLink() : root.link.startLocalPreview()
                            }
                        }
                    }
                    Caption {
                        Layout.fillWidth: true
                        text: root.snapshot.note || (root.ports.length ? "选择控制器端口，确认波特率后打开串口" : "插入控制器后刷新，或直接体验本机联调")
                        color: root.snapshot.fault ? root.warning : root.muted
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                    }
                }
            }
            TerminalSection {
                Layout.fillWidth: true
                Layout.fillHeight: true
                title: "车端机械臂"
                glyph: "arm"
                hint: root.seat
                hintColor: !root.snapshot.seat ? root.muted : root.snapshot.seat >= 100 ? "#8bcdff" : "#fa9284"
                accent: root.feedbackColor
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 7
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 20
                        TerminalStatus { text: "控制器"; active: !!root.snapshot.inputFresh }
                        TerminalStatus { text: "重装车位"; active: !!root.snapshot.refereeConnected }
                        TerminalStatus { text: "车端回传"; active: !!root.snapshot.feedbackFresh }
                    }
                    Caption {
                        objectName: "controllerGuidance"
                        Layout.fillWidth: true
                        text: root.guidance
                        color: root.snapshot.fault ? root.warning : root.armed ? root.feedbackColor : root.muted
                    }
                    TerminalButton {
                        Layout.fillWidth: true
                        objectName: "forwardArmButton"
                        primary: enabled
                        accent: root.armed ? root.warning : root.feedbackColor
                        enabled: root.armed || !!root.snapshot.canForward
                        text: root.armed ? "停止转发" : "连接车端机械臂"
                        onClicked: {
                            root.interaction()
                            root.link.setForwarding(!root.armed)
                        }
                    }
                }
            }
        }
        TerminalSection {
            Layout.fillHeight: true
            Layout.fillWidth: true
            Layout.preferredWidth: 740
            objectName: "jointMonitor"
            title: "关节监视"
            glyph: "analysis"
            hint: !root.snapshot.inputFresh ? "等待输入" : root.snapshot.held ? "使能键按下" : "使能键松开"
            hintColor: root.snapshot.held ? "#ffce85" : root.muted
            ColumnLayout {
                anchors.fill: parent
                spacing: 3
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 25
                    Caption { Layout.preferredWidth: 46; text: "通道" }
                    Repeater {
                        model: 2
                        delegate: RowLayout {
                            id: labels
                            required property int index
                            readonly property bool remote: index === 1
                            readonly property bool live: !!(remote ? root.snapshot.feedbackFresh : root.snapshot.inputFresh)
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Caption {
                                text: labels.remote ? "车端回传" : "控制器输入"
                                color: labels.remote ? root.feedbackColor : root.inputColor
                                font.bold: true
                            }
                            Item { Layout.fillWidth: true }
                            Caption {
                                text: labels.live ? "距上帧 " + (labels.remote ? root.snapshot.feedbackAge : root.snapshot.inputAge)
                                    + " ms" : "未收到"
                                font.pixelSize: 14
                            }
                        }
                    }
                }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#40596a" }
                Repeater {
                    model: 7
                    delegate: RowLayout {
                        id: line
                        required property int index
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 25
                        Caption {
                            Layout.preferredWidth: 46
                            text: line.index === 6 ? "夹爪" : "J" + (line.index + 1)
                            font.bold: true
                            color: "#e1edf4"
                        }
                        SampleBar { remote: false; axis: line.index }
                        SampleBar { remote: true; axis: line.index }
                    }
                }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#40596a" }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 39
                    spacing: 22
                    Caption { text: "有效输入   " + (root.snapshot.inputCount || 0) }
                    Caption { text: "车端发送   " + (root.snapshot.sent || 0) }
                    Caption { text: "丢弃   " + (root.snapshot.discarded || 0); color: root.snapshot.discarded ? root.warning : root.muted }
                    Item { Layout.fillWidth: true }
                    Caption { text: "故障码   " + (root.snapshot.fault || "—"); color: root.snapshot.fault ? root.warning : root.muted }
                }
            }
        }
    }
}
