/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls
import QGroundControl.Palette
import QGroundControl.ScreenTools

// Single vehicle card for FleetPanel (A06/A07 + A11 health inline).
//
// Dumb component: it only receives vehicle / active / selected / health and
// emits two signals. It does NOT reach into MultiVehicleManager itself.

Item {
    id: root

    required property var vehicle

    property var health: null

    property bool active:   false
    property bool selected: false

    signal activateRequested(var vehicle)
    signal selectionToggleRequested(var vehicle)

    readonly property real _margin:
        ScreenTools.defaultFontPixelWidth * 0.7

    implicitHeight: cardContent.implicitHeight + _margin * 2
    implicitWidth:  ScreenTools.defaultFontPixelWidth * 24

    QGCPalette {
        id: qgcPal
        colorGroupEnabled: root.enabled
    }

    Rectangle {
        id: background

        anchors.fill: parent

        radius: ScreenTools.defaultFontPixelWidth * 0.5

        color: root.active
               ? "green"
               : qgcPal.button

        border.width: root.selected ? 2 : 0
        border.color: qgcPal.text
    }

    RowLayout {
        id: cardContent

        anchors {
            left: parent.left
            right: parent.right
            verticalCenter: parent.verticalCenter
            margins: root._margin
        }

        spacing: root._margin

        // ----------------------------
        // Selected — independent click zone
        // ----------------------------
        Rectangle {
            Layout.preferredWidth:  ScreenTools.defaultFontPixelHeight * 1.4
            Layout.preferredHeight: ScreenTools.defaultFontPixelHeight * 1.4

            radius: width * 0.2

            color: root.selected
                   ? qgcPal.button
                   : "transparent"

            border.width: 1
            border.color: qgcPal.text

            QGCLabel {
                anchors.centerIn: parent
                text: root.selected ? "✓" : ""
                color: qgcPal.text
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (root.vehicle) {
                        root.selectionToggleRequested(root.vehicle)
                    }
                }
            }
        }

        // ----------------------------
        // Vehicle body — click only changes activeVehicle
        // ----------------------------
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: vehicleInfo.implicitHeight

            ColumnLayout {
                id: vehicleInfo

                anchors {
                    left: parent.left
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                }

                spacing: 2

                // Row 1: UAV + overall health
                RowLayout {
                    Layout.fillWidth: true

                    QGCLabel {
                        text: root.vehicle
                              ? qsTr("UAV-%1").arg(root.vehicle.id)
                              : qsTr("UAV --")
                        font.bold: true
                        color: qgcPal.text
                    }

                    Item { Layout.fillWidth: true }

                    Rectangle {
                        width: 9
                        height: 9
                        radius: 4.5
                        color: root.healthDotColor()
                    }

                    QGCLabel {
                        text: root.healthStateText()
                        font.bold: true
                        color: qgcPal.text
                    }
                }

                // Row 2: SYSID + armed
                RowLayout {
                    Layout.fillWidth: true

                    QGCLabel {
                        text: root.vehicle
                              ? qsTr("SYSID %1").arg(root.vehicle.id)
                              : qsTr("SYSID --")
                        color: qgcPal.text
                    }

                    Item { Layout.fillWidth: true }

                    QGCLabel {
                        text: root.vehicle
                              ? (root.vehicle.armed ? qsTr("ARMED") : qsTr("DISARMED"))
                              : "--"
                        font.bold: root.vehicle ? root.vehicle.armed : false
                        color: qgcPal.text
                    }
                }

                // Row 3: health summary
                RowLayout {
                    Layout.fillWidth: true
                    spacing: ScreenTools.defaultFontPixelWidth * 0.8

                    QGCLabel {
                        text: root.health
                              ? ("COM " + root.health.stateText(root.health.commsState))
                              : "COM -"
                        color: qgcPal.text
                    }

                    QGCLabel {
                        text: root.health
                              ? ("HB " + root.health.stateText(root.health.heartbeatState))
                              : "HB -"
                        color: qgcPal.text
                    }

                    QGCLabel {
                        text: root.telemetrySummary()
                        color: qgcPal.text
                    }

                    Item { Layout.fillWidth: true }
                }

                // Row 4: detailed telemetry, only when abnormal
                RowLayout {
                    Layout.fillWidth: true
                    spacing: ScreenTools.defaultFontPixelWidth * 0.7

                    visible: root.health
                             && root.health.overallState !== 1

                    QGCLabel {
                        text: root.health
                              ? ("ATT " + root.health.stateText(root.health.attitudeState))
                              : ""
                        color: qgcPal.text
                    }

                    QGCLabel {
                        text: root.health
                              ? ("POS " + root.health.stateText(root.health.positionState))
                              : ""
                        color: qgcPal.text
                    }

                    QGCLabel {
                        text: root.health
                              ? ("GPS " + root.health.stateText(root.health.gpsState))
                              : ""
                        color: qgcPal.text
                    }

                    QGCLabel {
                        text: root.health
                              ? ("BAT " + root.health.stateText(root.health.batteryState))
                              : ""
                        color: qgcPal.text
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (root.vehicle) {
                        root.activateRequested(root.vehicle)
                    }
                }
            }
        }
    }

    function healthStateText() {
        if (!root.health) {
            return "UNKNOWN"
        }
        return root.health.stateText(root.health.overallState)
    }

    function healthDotColor() {
        if (!root.health) {
            return "#808080"
        }

        switch (root.health.overallState) {
        case 1:
            return "#43a047"   // OK
        case 2:
            return "#f9a825"   // STALE
        case 3:
            return "#d32f2f"   // UNAVAILABLE
        default:
            return "#808080"
        }
    }

    function telemetrySummary() {
        if (!root.health) {
            return "TEL -"
        }

        const allTelemetryOk =
            root.health.attitudeState === 1 &&
            root.health.positionState === 1 &&
            root.health.gpsState === 1 &&
            root.health.batteryState === 1

        return allTelemetryOk ? "TEL OK" : "TEL STALE"
    }
}
