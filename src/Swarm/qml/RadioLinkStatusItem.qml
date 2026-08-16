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
import QGroundControl.Swarm

// One radio link status row. Shows only Transport state (name / endpoint /
// baud / connected) via a read-only RadioLinkStatusAdapter. No RSSI / SNR.

Rectangle {
    id: root

    required property var linkConfig

    implicitHeight: content.implicitHeight + ScreenTools.defaultFontPixelHeight

    radius: ScreenTools.defaultFontPixelWidth * 0.4
    color:  "transparent"

    RadioLinkStatusAdapter {
        id:             status
        configuration:  root.linkConfig
    }

    RowLayout {
        id: content

        anchors {
            fill: parent
            margins: ScreenTools.defaultFontPixelWidth * 0.5
        }

        spacing: ScreenTools.defaultFontPixelWidth * 0.5

        Rectangle {
            width:  ScreenTools.defaultFontPixelHeight * 0.6
            height: ScreenTools.defaultFontPixelHeight * 0.6
            radius: width / 2
            color:  status.connected ? "#2e7d32" : "#9e9e9e"
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            QGCLabel {
                text: status.name
                font.bold: true
            }

            QGCLabel {
                text: status.endpoint
            }

            QGCLabel {
                text: status.baud > 0 ? status.baud + " baud" : ""
            }
        }

        QGCLabel {
            text: status.connected ? qsTr("CONNECTED") : qsTr("OFFLINE")
            font.bold: true
        }
    }
}
