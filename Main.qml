pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    width: 620
    height: 480
    minimumWidth: 380
    minimumHeight: 440
    visible: true
    title: "XX-STM32 Speedometer"
    color: "#101b21"

    Telemetry { id: telemetry }

    component Caption: Label {
        color: "#b5c8cf"
        font.family: "Inter"
        font.pixelSize: 15
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: "XX-STM32"
                color: "#f0f6f6"
                font.family: "Inter"
                font.bold: true
                font.pixelSize: 27
            }
            Button {
                id: connection
                text: telemetry.active ? "Disconnect" : "Connect"
                onClicked: telemetry.toggle()
                contentItem: Label {
                    text: connection.text
                    color: "#102526"
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    implicitWidth: 110
                    implicitHeight: 42
                    radius: 8
                    color: connection.down ? "#64b7ae" : "#9be2d6"
                    border.width: connection.visualFocus ? 3 : 0
                    border.color: "white"
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Rectangle {
                implicitWidth: 9
                implicitHeight: 9
                radius: 5
                color: telemetry.live ? "#80dfbd" : telemetry.active ? "#f6c67c" : "#87999e"
            }
            Caption {
                Layout.fillWidth: true
                text: telemetry.status
                wrapMode: Text.Wrap
                font.pixelSize: 14
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 120
            color: "#1b3038"
            radius: 14
            Column {
                anchors.left: parent.left
                anchors.leftMargin: 22
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                Caption { text: "Current speed" }
                Row {
                    spacing: 9
                    Label {
                        id: speed
                        text: telemetry.live ? Number(telemetry.values[0]).toFixed(0) : "—"
                        font.pixelSize: 58
                        font.bold: true
                        color: "#effaf7"
                    }
                    Caption { anchors.baseline: speed.baseline; text: "cm/s" }
                }
            }
        }

        Caption { text: "Acceleration"; Layout.topMargin: 5 }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: ["X", "Y", "Z"]
                Rectangle {
                    id: axis
                    required property int index
                    required property string modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 108
                    radius: 10
                    color: "#1c2931"
                    Column {
                        anchors.centerIn: parent
                        spacing: 3
                        Caption { text: axis.modelData; color: "#9be2d6" }
                        Label {
                            text: telemetry.live ? Number(telemetry.values[axis.index + 1]).toFixed(3) : "—"
                            color: "#effaf7"
                            font.pixelSize: 23
                            font.bold: true
                        }
                        Caption { text: "g"; font.pixelSize: 13 }
                    }
                }
            }
        }
    }
}
