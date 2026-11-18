import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: panel
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    signal close()

    readonly property var dayNames: [qsTr("Monday"), qsTr("Tuesday"), qsTr("Wednesday"),
                                     qsTr("Thursday"), qsTr("Friday"), qsTr("Saturday"),
                                     qsTr("Sunday")]

    function saveWeekdays() {
        // Read every spinner before writing: each setWeekday() triggers
        // configChanged, which would otherwise reset unsaved spinners.
        const values = [];
        for (let i = 0; i < 7; i++) {
            const row = weekdays.itemAt(i);
            values.push(row ? row.minutes : 0);
        }
        let ok = true;
        for (let i = 0; i < 7; i++)
            if (!backend.setWeekday(i, values[i], pinField.text))
                ok = false;
        status.text = ok ? qsTr("Saved.") : backend.errorMessage;
    }

    Flickable {
        anchors.fill: parent
        anchors.margins: 22
        clip: true
        contentHeight: content.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: content
            width: parent.width
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Label { text: qsTr("Dad panel"); font.pixelSize: 24; font.weight: Font.DemiBold
                        Layout.fillWidth: true }
                Button { text: qsTr("Close"); onClicked: panel.close() }
            }

            TextField {
                id: pinField
                Layout.fillWidth: true
                placeholderText: qsTr("PIN")
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhSensitiveData
            }

            Label { text: qsTr("Weekday limits (minutes)"); font.pixelSize: 16
                    font.weight: Font.DemiBold; topPadding: 8 }

            Repeater {
                id: weekdays
                model: 7
                delegate: RowLayout {
                    Layout.fillWidth: true
                    property alias minutes: spinner.value
                    Label { text: panel.dayNames[index]; Layout.fillWidth: true }
                    SpinBox {
                        id: spinner
                        from: 0
                        to: 1440
                        stepSize: 15
                        editable: true
                        value: backend.weekdayMinutes.length > index ? backend.weekdayMinutes[index] : 120
                    }
                }
            }

            Button {
                text: qsTr("Save")
                highlighted: true
                onClicked: panel.saveWeekdays()
            }

            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: "#333" }

            Label { text: qsTr("Periods"); font.pixelSize: 16; font.weight: Font.DemiBold
                    topPadding: 8 }

            Repeater {
                model: backend.periods
                delegate: RowLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: modelData.name + "  ·  " + modelData.start + " → " + modelData.end
                              + "  ·  " + modelData.minutes + " " + qsTr("min")
                        elide: Text.ElideRight
                    }
                    Button {
                        text: qsTr("Remove")
                        onClicked: backend.removePeriod(index, pinField.text)
                    }
                }
            }

            Label { text: qsTr("Add period"); font.pixelSize: 14; topPadding: 4 }

            TextField { id: periodName; Layout.fillWidth: true; placeholderText: qsTr("Name") }
            RowLayout {
                Layout.fillWidth: true
                TextField { id: periodFrom; Layout.fillWidth: true
                            placeholderText: qsTr("From") + " (YYYY-MM-DD)" }
                TextField { id: periodTo; Layout.fillWidth: true
                            placeholderText: qsTr("To") + " (YYYY-MM-DD)" }
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: qsTr("Daily limit (minutes)"); Layout.fillWidth: true }
                SpinBox { id: periodMinutes; from: 0; to: 1440; stepSize: 15
                          editable: true; value: 300 }
            }
            Button {
                text: qsTr("Add period")
                onClicked: {
                    if (backend.addPeriod(periodName.text, periodFrom.text, periodTo.text,
                                          periodMinutes.value, pinField.text)) {
                        periodName.text = "";
                        periodFrom.text = "";
                        periodTo.text = "";
                    }
                }
            }

            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: "#333" }

            Label { text: qsTr("Change PIN"); font.pixelSize: 16; font.weight: Font.DemiBold
                    topPadding: 8 }
            Label {
                visible: !backend.pinSet
                text: qsTr("No PIN set yet.")
                opacity: 0.6
                font.pixelSize: 13
            }
            RowLayout {
                Layout.fillWidth: true
                TextField { id: newPin; Layout.fillWidth: true; placeholderText: qsTr("New PIN")
                            echoMode: TextInput.Password }
                Button {
                    text: qsTr("Set PIN")
                    onClicked: {
                        if (backend.changePin(pinField.text, newPin.text)) {
                            newPin.text = "";
                            pinField.text = "";
                            status.text = qsTr("Saved.");
                        } else {
                            status.text = backend.errorMessage;
                        }
                    }
                }
            }

            Label {
                id: status
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: backend.errorMessage !== "" ? "#ff6b6b" : "#9ad29a"
                font.pixelSize: 13
                text: backend.errorMessage
            }
        }
    }
}
