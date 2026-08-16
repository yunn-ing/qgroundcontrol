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
import QGroundControl.ScreenTools

// Per-vehicle health panel (A11): independent freshness for COMMS / HEARTBEAT /
// ATTITUDE / POSITION / GPS / BATTERY, driven by Vehicle telemetry receipt
// pulses rather than value changes.

ColumnLayout {
    id: root

    property var healthManager: null

    spacing: ScreenTools.defaultFontPixelHeight * 0.3

    QGCLabel {
        text: qsTr("SWARM HEALTH")
        font.bold: true
        visible: root.healthManager && root.healthManager.vehicles.count > 0
    }

    Repeater {
        model: root.healthManager ? root.healthManager.vehicles : null

        delegate: RowLayout {
            spacing: ScreenTools.defaultFontPixelWidth * 0.5

            QGCLabel {
                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 6
                text: qsTr("UAV%1").arg(object ? object.vehicleId : "?")
                font.bold: true
            }

            QGCLabel {
                text: object ? ("ALL " + object.stateText(object.overallState)) : ""
            }

            QGCLabel {
                text: object ? ("COM " + object.stateText(object.commsState)) : ""
            }

            QGCLabel {
                text: object ? ("HB " + object.stateText(object.heartbeatState)) : ""
            }

            QGCLabel {
                text: object ? ("ATT " + object.stateText(object.attitudeState)) : ""
            }

            QGCLabel {
                text: object ? ("POS " + object.stateText(object.positionState)) : ""
            }

            QGCLabel {
                text: object ? ("GPS " + object.stateText(object.gpsState)) : ""
            }

            QGCLabel {
                text: object ? ("BAT " + object.stateText(object.batteryState)) : ""
            }
        }
    }
}
