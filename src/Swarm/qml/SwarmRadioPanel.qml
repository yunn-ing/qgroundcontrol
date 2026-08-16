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

// RADIO-n <-> Serial Link <-> SYSID n mapping and validation (A12).

ColumnLayout {
    id: root

    property var radioManager: null

    spacing: ScreenTools.defaultFontPixelHeight * 0.3

    QGCLabel {
        text: qsTr("RADIO LINKS")
        font.bold: true
    }

    QGCLabel {
        visible: root.radioManager

        text: root.radioManager && root.radioManager.allMappingsValid
              ? qsTr("ALL MAPPINGS OK")
              : qsTr("CHECK RADIO / SYSID MAPPING")

        font.bold: true
    }

    Repeater {
        model: root.radioManager ? root.radioManager.radios : null

        delegate: RowLayout {
            spacing: ScreenTools.defaultFontPixelWidth * 0.5

            QGCLabel {
                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 8
                text: object ? object.logicalName : ""
                font.bold: true
            }

            QGCLabel {
                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 8
                text: object ? ("EXP " + object.expectedSysId) : ""
            }

            QGCLabel {
                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 8
                text: object
                      ? (object.seenSysId > 0 ? "SEEN " + object.seenSysId : "SEEN -")
                      : ""
            }

            QGCLabel {
                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 9
                text: object ? object.mappingStateText : ""
                font.bold: true
            }

            QGCLabel {
                text: object ? object.communicationText : ""
            }
        }
    }
}
