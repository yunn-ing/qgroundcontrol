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

// Transport-layer radio link status panel (A03).
//
// Lists the QGC link configurations whose logical name is RADIO-n (or, during
// the transition, FLRC-n) and shows each one's transport state through a
// read-only RadioLinkStatusAdapter. RF / RSSI / SNR are intentionally absent.

Rectangle {
    id: root

    width:  ScreenTools.defaultFontPixelWidth * 30
    height: content.implicitHeight + ScreenTools.defaultFontPixelHeight * 2

    radius: ScreenTools.defaultFontPixelWidth * 0.5
    color:  "transparent"

    ColumnLayout {
        id: content

        anchors {
            fill: parent
            margins: ScreenTools.defaultFontPixelWidth * 0.5
        }

        spacing: ScreenTools.defaultFontPixelHeight * 0.4

        QGCLabel {
            text: qsTr("RADIO LINKS")
            font.bold: true
        }

        Repeater {
            model: QGroundControl.linkManager.linkConfigurations

            delegate: RadioLinkStatusItem {
                required property var object

                Layout.fillWidth: true
                linkConfig: object

                visible: object &&
                         (object.name.indexOf("RADIO-") === 0 ||
                          object.name.indexOf("FLRC-") === 0)

                implicitHeight: visible ? ScreenTools.defaultFontPixelHeight * 4 : 0
            }
        }
    }
}
