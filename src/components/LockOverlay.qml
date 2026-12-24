import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: lock
    color: Qt.rgba(0.02, 0.02, 0.03, 0.95)

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property int amount: 30

    function submit() {
        if (backend.addTime(lock.amount, pinField.text)) {
            pinField.text = ""
            backend.clearError()
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 60, 440)
        spacing: 16

        Label {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Time's up")
            font.pixelSize: 46
            font.weight: Font.Bold
            color: theme.accent
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("You're out of time for today.")
            font.pixelSize: 18
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Ask your dad to add time.")
            font.pixelSize: 14
            opacity: 0.6
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 10
            Repeater {
                model: [15, 30, 60]
                delegate: Button {
                    text: modelData + " " + qsTr("min")
                    highlighted: lock.amount === modelData
                    onClicked: lock.amount = modelData
                }
            }
        }

        TextField {
            id: pinField
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignHCenter
            placeholderText: qsTr("PIN")
            echoMode: TextInput.Password
            inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhSensitiveData
            onAccepted: lock.submit()
        }

        Label {
            Layout.fillWidth: true
            visible: backend.errorMessage !== ""
            text: backend.errorMessage
            color: "#ff6b6b"
            font.pixelSize: 13
            horizontalAlignment: Text.AlignHCenter
        }

        Button {
            Layout.fillWidth: true
            text: qsTr("Add time")
            highlighted: true
            onClicked: lock.submit()
        }

        Button {
            Layout.fillWidth: true
            visible: backend.graceAvailable
            text: qsTr("Two more minutes")
            onClicked: backend.useGrace()
        }
    }
}
