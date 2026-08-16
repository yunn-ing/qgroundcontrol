/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

ColumnLayout {
    id: root

    property var radioManager: null

    Layout.fillWidth: true
    spacing: 5

    // ---------------------------------------------------------------------
    // Header
    // ---------------------------------------------------------------------

    RowLayout {
        Layout.fillWidth: true

        QGCLabel {
            text: qsTr("RADIO LINKS")
            font.bold: true
        }

        Item {
            Layout.fillWidth: true
        }

        QGCLabel {
            visible: root.radioManager !== null

            text: root.radioManager
                  && root.radioManager.allMappingsValid
                  ? qsTr("ALL OK")
                  : qsTr("CHECK")

            font.bold: true
        }
    }

    // ---------------------------------------------------------------------
    // RADIO-1 ... RADIO-4
    // ---------------------------------------------------------------------

    Repeater {
        model: root.radioManager
               ? root.radioManager.radios
               : null

        delegate: Rectangle {
            id: radioItem

            required property var object

            Layout.fillWidth: true

            implicitHeight: radioColumn.implicitHeight + 10

            radius: 3

            color: "transparent"

            border.width: 1
            border.color: "#606060"

            ColumnLayout {
                id: radioColumn

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top

                anchors.leftMargin: 6
                anchors.rightMargin: 6
                anchors.topMargin: 5

                spacing: 3

                // ---------------------------------------------------------
                // Row 1
                //
                // RADIO-1                         MATCH
                // ---------------------------------------------------------

                RowLayout {
                    Layout.fillWidth: true

                    QGCLabel {
                        text: radioItem.object.logicalName
                        font.bold: true
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    QGCLabel {
                        text: radioItem.object.mappingStateText
                        font.bold: true
                    }
                }

                // ---------------------------------------------------------
                // Row 2
                //
                // EXP 1     SEEN 1             COMMS OK
                // ---------------------------------------------------------

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    QGCLabel {
                        text:
                            qsTr("EXP %1")
                            .arg(
                                radioItem.object.expectedSysId
                            )
                    }

                    QGCLabel {
                        text:
                            radioItem.object.seenSysId > 0
                            ? qsTr("SEEN %1")
                                .arg(
                                    radioItem.object.seenSysId
                                )
                            : qsTr("SEEN -")
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    QGCLabel {
                        text:
                            radioItem.object.communicationText
                    }
                }
            }
        }
    }
}
