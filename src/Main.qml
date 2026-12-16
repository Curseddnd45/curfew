import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "components"

ApplicationWindow {
    id: win
    width: 720
    height: 580
    minimumWidth: 520
    minimumHeight: 460
    visible: true
    title: backend.locked ? qsTr("Time's up") + " · Curfew"
                          : "Curfew · " + backend.remainingText
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    property bool dadVisible: false

    // The lock only means something if the window can't simply be closed.
    onClosing: function (close) {
        if (backend.locked)
            close.accepted = false
    }

    Shortcut { sequence: "F1"; context: Qt.ApplicationShortcut
        onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Ctrl+D"; context: Qt.ApplicationShortcut
        onActivated: if (!backend.locked) win.dadVisible = true }
    Shortcut { sequence: "Ctrl+Q"; context: Qt.ApplicationShortcut
        onActivated: if (!backend.locked) Qt.quit() }
    Shortcut { sequence: "Escape"; context: Qt.ApplicationShortcut
        onActivated: {
            win.helpVisible = false
            win.dadVisible = false
            backend.clearWarning()
        } }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 30
            spacing: 16

            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    spacing: 2
                    Label {
                        text: qsTr("Today")
                        font.pixelSize: 13
                        opacity: 0.6
                    }
                    Label {
                        text: backend.todayText
                        font.pixelSize: 20
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
                Item { Layout.fillWidth: true }
                Label {
                    visible: backend.activePeriodName !== ""
                    text: qsTr("Period: %1").arg(backend.activePeriodName)
                    padding: 8
                    color: theme.accent
                    font.pixelSize: 13
                }
            }

            Label {
                Layout.alignment: Qt.AlignHCenter
                text: backend.remainingText
                font.pixelSize: 84
                font.weight: Font.Light
                color: backend.locked ? theme.accent : "#f5f5f5"
            }

            ProgressBar {
                Layout.fillWidth: true
                from: 0
                to: Math.max(1, backend.limitSeconds)
                value: backend.usedSeconds
            }

            Label {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Used") + " " + backend.usedText + " / " + backend.limitText
                opacity: 0.7
                font.pixelSize: 15
            }

            Label {
                Layout.alignment: Qt.AlignHCenter
                text: backend.statusText
                font.pixelSize: 15
                font.weight: Font.DemiBold
                color: backend.locked ? theme.accent : "#9ad29a"
            }

            Rectangle {
                Layout.fillWidth: true
                visible: backend.warningActive
                radius: Math.min(6, theme.radius)
                color: Qt.rgba(0.0, 0.0, 0.0, 0.35)
                border.color: theme.accent
                border.width: 1
                implicitHeight: warningRow.implicitHeight + 20
                RowLayout {
                    id: warningRow
                    anchors.fill: parent
                    anchors.margins: 10
                    Label {
                        text: backend.warningText
                        font.pixelSize: 18
                        font.weight: Font.DemiBold
                        color: theme.accent
                        Layout.fillWidth: true
                    }
                    Button {
                        text: qsTr("Close")
                        onClicked: backend.clearWarning()
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                visible: !backend.idleAvailable
                wrapMode: Text.WordWrap
                opacity: 0.55
                font.pixelSize: 12
                text: qsTr("Idle detection unavailable — counting all time the app is open.")
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 10
                Label {
                    text: qsTr("Counting:") + " "
                          + (backend.allTime || !backend.idleAvailable
                             ? qsTr("All the time") : qsTr("Only when input"))
                    opacity: 0.7
                    font.pixelSize: 14
                }
                Button {
                    enabled: backend.idleAvailable
                    text: backend.allTime ? qsTr("Count only when input")
                                          : qsTr("Count all the time")
                    onClicked: backend.setAllTime(!backend.allTime)
                }
            }

            Item { Layout.fillHeight: true }

            RowLayout {
                Layout.fillWidth: true
                Button {
                    text: qsTr("Dad panel")
                    enabled: !backend.locked
                    onClicked: win.dadVisible = true
                }
                Button {
                    text: qsTr("Help")
                    onClicked: win.helpVisible = !win.helpVisible
                }
                Item { Layout.fillWidth: true }
                Button {
                    text: qsTr("Quit")
                    enabled: !backend.locked
                    onClicked: Qt.quit()
                }
            }
        }

        Rectangle {
            anchors.fill: parent
            visible: win.helpVisible
            color: Qt.rgba(0, 0, 0, 0.82)
            z: 5
            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width - 60, 460)
                spacing: 10
                Label { text: qsTr("Shortcuts"); font.pixelSize: 22; font.weight: Font.DemiBold }
                Label { text: "F1        " + qsTr("Help") }
                Label { text: "Ctrl+D    " + qsTr("Dad panel") }
                Label { text: "Esc       " + qsTr("Close") }
                Label { text: "Ctrl+Q    " + qsTr("Quit") }
                Item { implicitHeight: 10 }
                Button { text: qsTr("Close"); onClicked: win.helpVisible = false }
            }
        }

        DadPanel {
            anchors.fill: parent
            visible: win.dadVisible
            z: 6
            onClose: win.dadVisible = false
        }

        LockOverlay {
            anchors.fill: parent
            visible: backend.locked
            z: 10
        }
    }
}
