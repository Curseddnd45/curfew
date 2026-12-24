import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Quickshell
import Quickshell.Io
import Quickshell.Wayland

// Full-screen session lock shown by Curfew when the day's time is used up.
// It talks to the running Curfew app over a local socket to verify the PIN
// and add time; if Curfew goes away it unlocks itself so the screen is never
// left stranded.
ShellRoot {
    id: root

    readonly property color accent: Quickshell.env("CURFEW_ACCENT") || "#FFD60A"
    property int amount: 30
    property int failCount: 0
    property bool finished: false
    property bool everConnected: false
    property bool confirmShutdown: false
    property bool graceAvailable: false
    property bool gracePending: false

    function finish() {
        if (finished)
            return
        finished = true
        lock.locked = false
        Qt.callLater(function () { Qt.quit() })
    }

    function submit(pinText) {
        if (finished || !sock.connected || pinText.trim().length === 0)
            return
        failCount = 0
        sock.write(JSON.stringify({ cmd: "add", minutes: root.amount, pin: pinText }) + "\n")
        sock.flush()
    }

    function useGrace() {
        if (finished || !sock.connected || gracePending || !graceAvailable)
            return
        gracePending = true
        sock.write(JSON.stringify({ cmd: "grace" }) + "\n")
        sock.flush()
    }

    WlSessionLock {
        id: lock
        locked: true

        WlSessionLockSurface {
            color: "#0e0e10"

            Rectangle {
                anchors.fill: parent
                color: "#0e0e10"

                Material.theme: Material.Dark
                Material.accent: root.accent

                ColumnLayout {
                    anchors.centerIn: parent
                    width: Math.min(parent.width - 60, 440)
                    spacing: 16

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: "Time's up"
                        font.pixelSize: 46
                        font.weight: Font.Bold
                        color: root.accent
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: "You're out of time for today."
                        font.pixelSize: 18
                        horizontalAlignment: Text.AlignHCenter
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: "#f5f5f5"
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: "Ask your dad to add time."
                        font.pixelSize: 14
                        opacity: 0.6
                        color: "#f5f5f5"
                    }

                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 10
                        Repeater {
                            model: [15, 30, 60]
                            delegate: Button {
                                text: modelData + " min"
                                highlighted: root.amount === modelData
                                onClicked: root.amount = modelData
                            }
                        }
                    }

                    TextField {
                        id: pinField
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignHCenter
                        placeholderText: "PIN"
                        echoMode: TextInput.Password
                        inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhSensitiveData
                        enabled: !root.finished
                        onAccepted: root.submit(text)
                    }

                    Connections {
                        target: root
                        function onFailCountChanged() {
                            if (root.failCount > 0) {
                                pinField.text = ""
                                pinField.forceActiveFocus()
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: root.failCount > 0
                        text: "Wrong PIN."
                        color: "#ff6b6b"
                        font.pixelSize: 13
                        horizontalAlignment: Text.AlignHCenter
                    }

                    Button {
                        Layout.fillWidth: true
                        text: "Add time"
                        highlighted: true
                        onClicked: root.submit(pinField.text)
                    }

                    Button {
                        Layout.fillWidth: true
                        visible: root.graceAvailable
                        text: "Two more minutes"
                        onClicked: root.useGrace()
                    }

                    Button {
                        Layout.fillWidth: true
                        text: root.confirmShutdown ? "Tap again to shut down" : "Shut down"
                        flat: !root.confirmShutdown
                        onClicked: {
                            if (!root.confirmShutdown) {
                                root.confirmShutdown = true
                                confirmTimer.restart()
                                return
                            }
                            root.confirmShutdown = false
                            poweroff.running = true
                        }
                    }
                }
            }
        }
    }

    Process {
        id: poweroff
        command: ["systemctl", "poweroff"]
    }

    Timer {
        id: confirmTimer
        interval: 4000
        onTriggered: root.confirmShutdown = false
    }

    Socket {
        id: sock
        path: Quickshell.env("CURFEW_SOCKET") || ""
        parser: SplitParser {
            splitMarker: "\n"
            onRead: function (line) {
                var msg = {}
                try {
                    msg = JSON.parse(line)
                } catch (e) {
                    return
                }
                if (msg.graceAvailable !== undefined) {
                    root.graceAvailable = msg.graceAvailable === true
                    return
                }
                if (msg.event === "unlocked" || msg.ok === true) {
                    root.finish()
                } else if (msg.ok === false) {
                    if (root.gracePending) {
                        root.gracePending = false
                        root.graceAvailable = false
                    } else {
                        root.failCount += 1
                    }
                }
            }
        }
        onConnectionStateChanged: {
            if (connected) {
                root.everConnected = true
                connectRetry.stop()
                sock.write(JSON.stringify({ cmd: "status" }) + "\n")
                sock.flush()
            } else if (root.everConnected) {
                // Curfew exited or crashed; never leave the screen locked.
                root.finish()
            }
        }
    }

    Timer {
        id: connectRetry
        interval: 300
        repeat: true
        running: !sock.connected && !root.finished
        triggeredOnStart: true
        onTriggered: sock.connected = true
    }

    Timer {
        interval: 8000
        running: true
        onTriggered: {
            if (!root.everConnected)
                root.finish()
        }
    }
}
