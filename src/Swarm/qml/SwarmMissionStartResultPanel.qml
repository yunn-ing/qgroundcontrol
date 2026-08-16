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

// Per-vehicle result list for the current (or last completed) group mission
// start transaction. Each row is "UAV<n> <STATE>" driven by
// SwarmMissionStartTargetResult.

ColumnLayout {
    id: root

    property var transaction: null

    visible: transaction !== null
    spacing: ScreenTools.defaultFontPixelHeight * 0.3

    QGCLabel {
        text: qsTr("MISSION START RESULTS")
        font.bold: true
        visible: root.transaction && root.transaction.results.count > 0
    }

    Repeater {
        model: root.transaction ? root.transaction.results : null

        delegate: RowLayout {
            spacing: ScreenTools.defaultFontPixelWidth * 0.5

            QGCLabel {
                text: qsTr("UAV%1").arg(object ? object.vehicleId : "?")
                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 8
            }

            QGCLabel {
                text: object ? object.stateText : ""
                font.bold: true
            }
        }
    }
}
