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

// Single vehicle card for FleetPanel (A06/A07).
//
// Dumb component: it only receives vehicle / active / selected and emits two
// signals. It does NOT reach into MultiVehicleManager itself — the single
// source of truth for selection stays in FleetPanel.
//
// Two click zones are deliberately separate:
//   - left selection box  -> selectionToggleRequested (selectedVehicles)
//   - card body           -> activateRequested        (activeVehicle)

Item {
    id: root

    required property var vehicle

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

                QGCLabel {
                    Layout.fillWidth: true
                    text: root.vehicle
                          ? qsTr("UAV-%1").arg(root.vehicle.id)
                          : qsTr("UAV --")
                    font.bold: true
                    color: qgcPal.text
                }

                QGCLabel {
                    Layout.fillWidth: true
                    text: root.vehicle
                          ? qsTr("SYSID %1").arg(root.vehicle.id)
                          : qsTr("SYSID --")
                    color: qgcPal.text
                }

                QGCLabel {
                    Layout.fillWidth: true
                    text: root.vehicle
                          ? (root.vehicle.armed ? qsTr("ARMED") : qsTr("DISARMED"))
                          : "--"
                    color: qgcPal.text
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
}
