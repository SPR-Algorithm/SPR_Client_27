// SPDX-License-Identifier: MIT
// Copyright (c) 2025 Fudan University EGA Team (复旦大学星云 EGA 机器人战队).
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Fusion as Fusion
import QtQuick.Layouts
import QtQuick.Controls as Controls
import "Tactical/DashboardFormat.js" as Format
import "Tactical" as Tactical

Rectangle {
    id: root
    width: 1280
    height: 632
    color: "#0e1b26"
    border.color: "#577285"
    property bool isVideoConnected: false
    property string selectedRobotType: ""
    property string activeRobotLabel: ""
    property var controllerLink: null
    property bool controllerSetupVisible: false
    property bool interfaceAudioAvailable: false
    signal interfaceCue(string name)
    signal seatPreview(string seat)
    signal interfaceAudioChanged(bool enabled)
    property string chassisSelectionText: "初始设置"
    property string shooterSelectionText: "初始设置"
    readonly property bool hasActiveRobot: activeRobotLabel !== ""
    readonly property bool currentSelectionActive: selectedRobotType !== "" && selectedRobotType === currentRobotSelection
    readonly property string currentRobotSelection: robotOptions[selection] ?? ""
    property int selection: 0
    property int matchProfileIndex: 0
    property var robotOptions: ["R1 - Hero", "R2 - Engineer", "R3 - Standard",
        "R4 - Standard", "R6 - Aerial", "R7 - Sentry",
        "B1 - Hero", "B2 - Engineer", "B3 - Standard",
        "B4 - Standard", "B6 - Aerial", "B7 - Sentry"]
    property bool robotShortcutPending: false
    readonly property color accent: "#94d8ff"
    readonly property color seatColor: Format.heavyAccent(currentRobotSelection.startsWith("B"))

    onSelectedRobotTypeChanged: syncSelection()
    onRobotOptionsChanged: syncSelection()
    onControllerSetupVisibleChanged: {
        clearRobotShortcutSelection()
        if (controllerSetupVisible && controllerLink)
            controllerLink.refreshPorts()
        enterPage.restart()
        if (setupRail) setupRail.sweep()
    }
    onVisibleChanged: {
        if (!visible) {
            clearRobotShortcutSelection()
        } else {
            if (controllerSetupVisible && controllerLink)
                controllerLink.refreshPorts()
            enterPage.restart()
        }
    }

    function syncSelection() {
        clearRobotShortcutSelection()
        selection = Math.max(0, robotOptions.indexOf(selectedRobotType))
    }

    function keyFor(label) {
        const index = [1, 2, 3, 4, 6].indexOf(Number(label.charAt(1)))
        return index < 0 ? "" : String((index + (label.charAt(0) === "B" ? 6 : 1)) % 10)
    }

    function seatTitle(label) {
        if (!label)
            return "未登录车位"
        const role = label.split(" - ")[1]
        const names = {"Hero": "英雄", "Engineer": "工程", "Standard": "步兵",
                       "Aerial": "空中", "Sentry": "哨兵", "空中系统": "空中"}
        return label.slice(0, 2) + "  " + (names[role] ?? role)
    }

    function selectRobotByShortcut(robotType) {
        clearRobotShortcutSelection()
        const index = robotOptions.indexOf(robotType)
        if (controllerSetupVisible || index < 0 || !keyFor(robotType))
            return false
        if (selection !== index || !robotShortcutPending) {
            interfaceCue("select")
            seatPreview(robotType.slice(0, 2))
        }
        selection = index
        robotShortcutPending = true
        return true
    }

    function confirmRobotShortcutLogin() {
        if (!robotShortcutPending || controllerSetupVisible || !currentRobotSelection)
            return false
        clearRobotShortcutSelection()
        loginRequested(currentRobotSelection)
        return true
    }

    function clearRobotShortcutSelection() {
        robotShortcutPending = false
    }

    signal matchProfileRequested(int index)
    signal loginRequested(string robotType)
    signal logoutRequested()
    signal vtChanged(string vtType)
    signal vtDirectionChanged(string direction)
    signal performanceSelectionChanged(int shooter, int chassis, int sentryControl)
    signal sensitivityChanged(int value)
    signal volumeChanged(int value)
    signal bgmChanged(int value)
    signal fpsChanged(string fps)
    signal uiVisibilityChanged(string type)
    signal crosshairVisibilityChanged(bool visible)
    signal miniMapVisibilityChanged(bool visible)
    signal displayModeChanged(string mode)
    signal closed

    // Only a user activation submits the existing selection. Incoming state just updates the labels.
    function applyPerformanceSelection() {
        if (launchTypeCombo.currentIndex > 0 || chassisTypeCombo.currentIndex > 0)
            performanceSelectionChanged(launchTypeCombo.currentIndex, chassisTypeCombo.currentIndex,
                                        operationComboBox.currentIndex)
    }

    component SeatRow: ColumnLayout {
        id: row
        required property bool blue
        readonly property color tint: Format.heavyAccent(blue)
        readonly property int total: root.robotOptions.length / 2
        Layout.fillWidth: true
        spacing: 6
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: row.blue ? "蓝方" : "红方"
                color: row.tint
                font.pixelSize: 16
                font.bold: true
            }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Qt.alpha(row.tint, 0.34) }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: row.total
                delegate: Controls.AbstractButton {
                    id: tile
                    required property int index
                    readonly property int seatIndex: index + (row.blue ? row.total : 0)
                    readonly property string seat: root.robotOptions[seatIndex] ?? ""
                    readonly property int number: Number(seat.charAt(1))
                    readonly property bool chosen: root.selection === seatIndex
                    property real lockPhase: 1
                    onChosenChanged: {
                        if (chosen && visible) lockIn.restart()
                        else { lockIn.stop(); lockPhase = 1 }
                    }
                    NumberAnimation {
                        id: lockIn
                        target: tile
                        property: "lockPhase"
                        from: 0; to: 1
                        duration: 1130
                    }
                    objectName: "seat" + seat.slice(0, 2)
                    text: root.seatTitle(seat)
                    Accessible.name: text
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 91
                    hoverEnabled: true
                    onClicked: {
                        root.clearRobotShortcutSelection()
                        if (!tile.chosen)
                            root.interfaceCue("select")
                        root.seatPreview(tile.seat.slice(0, 2))
                        root.selection = seatIndex
                    }
                    background: Rectangle {
                        color: Qt.tint("#101f29", Qt.alpha(row.tint, tile.chosen ? 0.25 : tile.hovered ? 0.15 : 0.06))
                        border.color: tile.visualFocus ? "#ffffff" : Qt.alpha(row.tint, tile.chosen ? 1 : 0.32)
                        border.width: tile.chosen ? 2 : 1
                        radius: 3
                        clip: true
                        Behavior on color { ColorAnimation { duration: 100 } }
                        // Optical pass behind the portrait. Never delay the selected state.
                        Rectangle {
                            visible: tile.chosen && tile.lockPhase < 1
                            height: parent.height * 1.6
                            width: parent.width * .66
                            anchors.verticalCenter: parent.verticalCenter
                            x: (parent.width + 2 * width) * (row.blue ? 1 - tile.lockPhase : tile.lockPhase) - width * 1.5
                            rotation: row.blue ? -21 : 21
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0; color: "transparent" }
                                GradientStop { position: .66; color: Qt.alpha(row.tint, .25) }
                                GradientStop { position: .70; color: Qt.alpha("#effaff", .54) }
                                GradientStop { position: .74; color: Qt.alpha(row.tint, .16) }
                                GradientStop { position: 1; color: "transparent" }
                            }
                        }
                        Tactical.SignalRail {
                            active: tile.chosen
                            accent: row.tint
                            reverse: row.blue
                        }
                        Rectangle {
                            x: -parent.width * .38
                            y: -20
                            width: parent.width
                            height: parent.height + 40
                            rotation: 23
                            gradient: Gradient {
                                GradientStop { position: 0; color: Qt.alpha(row.tint, tile.chosen ? .29 : .12) }
                                GradientStop { position: 1; color: "transparent" }
                            }
                        }
                        Rectangle {
                            visible: tile.chosen
                            width: parent.width - 2
                            height: 4
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: row.tint
                        }
                    }
                    contentItem: Item {
                        Image {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 12
                            scale: 1 + .095 * Math.sin(Math.min(1, tile.lockPhase * 1.48) * Math.PI)
                            width: Math.min(90, parent.width - 4)
                            height: 49
                            sourceSize.width: 180
                            fillMode: Image.PreserveAspectFit
                            source: tile.number === 2 ? Format.portrait(row.blue, 1, false)
                                : Format.portrait(row.blue, tile.number,
                                    root.matchProfileIndex === 0 && tile.number === 1 ? true : undefined)
                        }
                        Repeater {
                            model: tile.chosen ? 4 : 0
                            Item {
                                required property int index
                                readonly property real pad: 6 + 10 * Math.pow(1 - tile.lockPhase, 4)
                                x: index % 2 ? parent.width - pad : pad
                                y: index < 2 ? pad + 2 : parent.height - pad
                                rotation: [0, 90, 270, 180][index]
                                opacity: .52 + .45 * Math.sin(tile.lockPhase * Math.PI)
                                Rectangle { width: 8; height: 1; color: row.tint }
                                Rectangle { width: 1; height: 8; color: row.tint }
                            }
                        }
                        Rectangle {
                            x: 5
                            y: 6
                            width: 19
                            height: 19
                            visible: key.text !== ""
                            color: "#e010202b"
                            border.color: Qt.alpha(row.tint, .7)
                            Text {
                                id: key
                                anchors.centerIn: parent
                                text: root.keyFor(tile.seat)
                                font.pixelSize: 13
                                font.bold: true
                                color: row.tint
                            }
                        }
                        Text {
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 7
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: tile.text
                            color: tile.chosen ? "#ffffff" : "#c1d3df"
                            font.pixelSize: row.total > 4 ? 14 : 16
                            font.bold: tile.chosen
                        }
                    }
                }
            }
        }
    }

    component Option: RowLayout {
        id: field
        required property string label
        Layout.fillWidth: true
        Text { text: field.label; font.pixelSize: 16; color: "#c4d6e3" }
        Item { Layout.fillWidth: true }
    }

    component Level: ColumnLayout {
        id: level
        required property string title
        signal adjusted(int amount)
        Layout.fillWidth: true
        spacing: 1
        RowLayout {
            Layout.fillWidth: true
            Text { text: level.title; font.pixelSize: 16; color: "#c4d6e3" }
            Item { Layout.fillWidth: true }
            Text { text: slider.value.toFixed(0) + "%"; font.pixelSize: 16; color: root.accent; font.bold: true }
        }
        Fusion.Slider {
            id: slider
            Layout.fillWidth: true
            implicitHeight: 26
            padding: 0
            from: 0
            to: 100
            value: 50
            stepSize: 1
            Accessible.name: level.title
            onMoved: level.adjusted(value)
            onPressedChanged: if (!pressed && root.visible) root.interfaceCue("select")
            background: Rectangle {
                x: 7
                width: slider.width - 14
                height: 5
                color: "#354b5c"
                anchors.verticalCenter: parent.verticalCenter
                Rectangle { height: parent.height; width: slider.visualPosition * parent.width; color: root.accent }
            }
            handle: Rectangle {
                width: 14
                height: 14
                radius: 7
                x: slider.visualPosition * (slider.width - width)
                anchors.verticalCenter: parent.verticalCenter
                color: slider.pressed || slider.visualFocus ? "#ffffff" : root.accent
                border.color: "#142c40"
            }
        }
    }

    Rectangle {
        x: 1
        y: 1
        width: parent.width - 2
        height: 76
        Tactical.SignalRail {
            id: setupRail
            objectName: "settingsPulse"
            ambient: true
            accent: root.controllerSetupVisible ? root.accent : root.seatColor
            reverse: root.controllerSetupVisible
        }
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "#243e52" }
            GradientStop { position: 0.68; color: "#172c3d" }
            GradientStop { position: 1; color: "#172632" }
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 22
            spacing: 8
            Text {
                text: "SPR"
                color: root.accent
                font.pixelSize: 28
                font.italic: true
                font.bold: true
            }
            Text {
                text: "终端设置"
                color: "#f1f7fb"
                font.pixelSize: 24
                font.bold: true
                Layout.leftMargin: 7
                Layout.rightMargin: 38
            }
            TerminalButton {
                objectName: "playerSettingsButton"
                tab: true
                selected: !root.controllerSetupVisible
                Layout.fillHeight: true
                Layout.preferredWidth: 155
                text: "选手端设置"
                onClicked: {
                    if (!selected)
                        root.interfaceCue("switch")
                    root.controllerSetupVisible = false
                }
            }
            TerminalButton {
                objectName: "controllerSettingsButton"
                tab: true
                visible: root.controllerLink !== null
                selected: root.controllerSetupVisible
                Layout.fillHeight: true
                Layout.preferredWidth: 170
                text: "自定义控制器"
                onClicked: {
                    if (!selected)
                        root.interfaceCue("switch")
                    root.controllerSetupVisible = true
                }
            }
            Item { Layout.fillWidth: true }
            TerminalStatus {
                text: root.hasActiveRobot ? "已登录   " + root.seatTitle(root.activeRobotLabel) : "未登录车位"
                active: root.hasActiveRobot
                accent: Format.heavyAccent(root.activeRobotLabel.startsWith("B"))
                Layout.rightMargin: 18
            }
            TerminalButton {
                objectName: "settingsClose"
                text: "关闭   P"
                onClicked: root.closed()
            }
        }
    }

    Item {
        id: pages
        anchors.fill: parent
        anchors.margins: 20
        anchors.topMargin: 96
        anchors.bottomMargin: 66
        NumberAnimation {
            id: enterPage
            target: pages
            property: "opacity"
            from: 0.66
            to: 1
            duration: 145
            easing.type: Easing.OutCubic
        }
        ControllerSetup {
            objectName: "controllerSetup"
            onInteraction: root.interfaceCue("select")
            anchors.fill: parent
            visible: root.controllerSetupVisible
            link: root.controllerLink
            profile: root.matchProfileIndex
        }
        RowLayout {
            visible: !root.controllerSetupVisible
            anchors.fill: parent
            spacing: 16
            TerminalSection {
                title: "赛项与车位"
                glyph: "squad"
                hint: root.matchProfileIndex === 0 ? "兼容联调" : "2027 赛季"
                Layout.preferredWidth: 458
                Layout.fillHeight: true
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8
                    TerminalSelect {
                        objectName: "matchProfileSelector"
                        Layout.fillWidth: true
                        model: ["2026 联调", "2027 超级对抗赛", "2027 联盟赛 3V3", "2027 联盟赛 1V1"]
                        currentIndex: root.matchProfileIndex
                        onActivated: index => {
                            root.matchProfileRequested(index)
                            root.interfaceCue("select")
                        }
                    }
                    SeatRow { blue: false }
                    SeatRow { blue: true }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 9
                        TerminalButton {
                            objectName: "loginButton"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 46
                            primary: true
                            accent: root.seatColor
                            enabled: root.currentRobotSelection !== "" && root.currentRobotSelection !== root.activeRobotLabel
                            text: (root.currentRobotSelection === root.activeRobotLabel ? "已登录   "
                                    : root.hasActiveRobot ? "切换到   " : "登录   ") + root.seatTitle(root.currentRobotSelection)
                            onClicked: {
                                root.clearRobotShortcutSelection()
                                root.loginRequested(root.currentRobotSelection)
                            }
                        }
                        TerminalButton {
                            objectName: "logoutButton"
                            visible: root.hasActiveRobot
                            text: "退出车位"
                            Layout.preferredHeight: 46
                            onClicked: {
                                root.clearRobotShortcutSelection()
                                root.logoutRequested()
                            }
                        }
                    }
                }
            }
            TerminalSection {
                title: "画面与图传"
                glyph: "camera"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8
                    Option {
                        label: "图传来源"
                        TerminalSelect {
                            model: ["新图传", "外部通道"]
                            onActivated: {
                                root.interfaceCue("select")
                                root.vtChanged(currentText)
                            }
                        }
                    }
                    Option {
                        label: "图传方向"
                        TerminalSelect {
                            model: ["正向", "反向"]
                            onActivated: {
                                root.interfaceCue("select")
                                root.vtDirectionChanged(currentText)
                            }
                        }
                    }
                    Option {
                        label: "帧率上限"
                        TerminalSelect {
                            model: ["60 FPS", "120 FPS", "144 FPS"]
                            onActivated: {
                                root.interfaceCue("select")
                                root.fpsChanged(currentText)
                            }
                        }
                    }
                    Option {
                        label: "显示模式"
                        TerminalSelect {
                            model: ["全屏", "窗口化"]
                            onActivated: {
                                root.interfaceCue("select")
                                root.displayModeChanged(currentText)
                            }
                        }
                    }
                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#3b5263" }
                    Option {
                        label: "自定义 UI"
                        TerminalSelect {
                            model: ["显示", "隐藏", "清除"]
                            onActivated: {
                                root.interfaceCue("select")
                                root.uiVisibilityChanged(currentText)
                            }
                        }
                    }
                    Option {
                        label: "小地图"
                        TerminalSelect {
                            model: ["显示", "隐藏"]
                            onActivated: {
                                root.interfaceCue("select")
                                root.miniMapVisibilityChanged(currentIndex === 0)
                            }
                        }
                    }
                    Option {
                        label: "准心显示"
                        TerminalSelect {
                            model: ["显示", "隐藏"]
                            onActivated: {
                                root.interfaceCue("select")
                                root.crosshairVisibilityChanged(currentIndex === 0)
                            }
                        }
                    }
                }
            }
            TerminalSection {
                title: "声音与操作"
                glyph: "mixer"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 9
                    Level { title: "主音量"; onAdjusted: amount => root.volumeChanged(amount) }
                    Level { title: "背景音乐"; onAdjusted: amount => root.bgmChanged(amount) }
                    Level { title: "控制灵敏度"; onAdjusted: amount => root.sensitivityChanged(amount) }
                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#3b5263" }
                    Option {
                        label: "底盘类型"
                        TerminalSelect {
                            id: chassisTypeCombo
                            model: ["初始设置", "血量优先", "功率优先", "英雄近战优先", "英雄远程优先"]
                            currentIndex: Math.max(0, model.indexOf(root.chassisSelectionText))
                            onActivated: {
                                root.interfaceCue("select")
                                root.chassisSelectionText = currentText
                                root.applyPerformanceSelection()
                            }
                        }
                    }
                    Option {
                        label: "17mm 发射机构"
                        TerminalSelect {
                            id: launchTypeCombo
                            model: ["初始设置", "冷却优先", "爆发优先", "英雄近战优先", "英雄远程优先"]
                            currentIndex: Math.max(0, model.indexOf(root.shooterSelectionText))
                            onActivated: {
                                root.interfaceCue("select")
                                root.shooterSelectionText = currentText
                                root.applyPerformanceSelection()
                            }
                        }
                    }
                    Option {
                        label: "操作方式"
                        TerminalSelect {
                            id: operationComboBox
                            model: ["自动", "半自动"]
                            onActivated: {
                                root.interfaceCue("select")
                                root.applyPerformanceSelection()
                            }
                        }
                    }
                }
            }
        }
    }

    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 24
        anchors.bottomMargin: 18
        spacing: 25
        Text {
            visible: !root.controllerSetupVisible
            text: root.robotShortcutPending ? "按 Enter 确认登录   " + root.seatTitle(root.currentRobotSelection)
                : "按车位左上角的数字键选车，再按 Enter 登录"
            color: root.robotShortcutPending ? root.seatColor : "#b0c6d5"
            font.pixelSize: 16
        }
        Text {
            visible: root.controllerSetupVisible
            text: "SPRA   /   v1     ·     输入超时 200 ms     ·     回传超时 300 ms"
            color: "#a8bfce"
            font.pixelSize: 16
        }
        Item { Layout.fillWidth: true }
        TerminalButton {
            objectName: "interfaceAudioToggle"
            Layout.preferredHeight: 32
            checkable: true
            enabled: root.interfaceAudioAvailable
            selected: enabled && !checked
            text: !enabled ? "音效未加载" : selected ? "界面音效  开" : "界面音效  关"
            onClicked: root.interfaceAudioChanged(!checked)
        }
        TerminalStatus {
            text: root.controllerLink?.status.forwarding ? "机械臂转发中"
                : root.controllerLink?.status.previewPort ? "本机联调" : root.controllerLink?.status.inputFresh ? "控制器在线" : "控制器未接入"
            active: !!root.controllerLink?.status.inputFresh
        }
        TerminalStatus { text: root.isVideoConnected ? "图传在线" : "等待图传"; active: root.isVideoConnected }
    }
}
