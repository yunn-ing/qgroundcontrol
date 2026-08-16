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

// Group command + mission actions (A09 group commands, A10 mission upload).
//
// Buttons are disabled when there is no selection or when their dispatcher is
// already running a transaction, which avoids concurrent group operations.

Item {
    id: actionPanel

    property var missionController: null

    readonly property var _dispatcher: QGroundControl.swarmManager.commandDispatcher
    readonly property var _missionDispatcher: QGroundControl.swarmManager.missionDispatcher
    readonly property bool hasSelection: QGroundControl.swarmManager.selectedCount > 0
    readonly property bool busy: _dispatcher ? _dispatcher.busy : false
    readonly property bool missionBusy: _missionDispatcher ? _missionDispatcher.busy : false
    readonly property bool groupOperationIdle: !actionPanel.busy && !actionPanel.missionBusy

    // A10.3: PAUSE reuses the A09 HOLD path (MAV_CMD_DO_REPOSITION).
    function pauseSelectedVehicles() {
        actionPanel._dispatcher.groupHold()
    }

    implicitHeight: column.implicitHeight

    ColumnLayout {
        id: column

        anchors.fill: parent
        spacing: ScreenTools.defaultFontPixelHeight * 0.3

        QGCLabel {
            text: qsTr("GROUP ACTIONS")
            font.bold: true
        }

        GridLayout {
            Layout.fillWidth: true

            columns: 3
            columnSpacing: 4
            rowSpacing: 4

            QGCButton {
                Layout.fillWidth: true
                text: qsTr("ARM")
                enabled: actionPanel.hasSelection && actionPanel.groupOperationIdle
                onClicked: actionPanel._dispatcher.groupArm()
            }

            QGCButton {
                Layout.fillWidth: true
                text: qsTr("DISARM")
                enabled: actionPanel.hasSelection && actionPanel.groupOperationIdle
                onClicked: actionPanel._dispatcher.groupDisarm()
            }

            QGCButton {
                Layout.fillWidth: true
                text: qsTr("RTL")
                enabled: actionPanel.hasSelection && actionPanel.groupOperationIdle
                onClicked: actionPanel._dispatcher.groupRTL()
            }

            QGCButton {
                Layout.fillWidth: true
                text: qsTr("LAND")
                enabled: actionPanel.hasSelection && actionPanel.groupOperationIdle
                onClicked: actionPanel._dispatcher.groupLand()
            }

            QGCButton {
                Layout.fillWidth: true
                text: qsTr("HOLD")
                enabled: actionPanel.hasSelection && actionPanel.groupOperationIdle
                onClicked: actionPanel.pauseSelectedVehicles()
            }
        }

        QGCLabel {
            text: qsTr("GROUP MISSION")
            font.bold: true
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            QGCButton {
                Layout.fillWidth: true
                text: qsTr("UPLOAD TO SELECTED")
                enabled: actionPanel.hasSelection && actionPanel.groupOperationIdle && actionPanel.missionController
                onClicked: actionPanel._missionDispatcher.uploadToSelected(actionPanel.missionController)
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                QGCButton {
                    Layout.fillWidth: true
                    text: qsTr("START / RESUME")
                    enabled: actionPanel.hasSelection && actionPanel.groupOperationIdle
                    onClicked: actionPanel._missionDispatcher.startSelected()
                }

                QGCButton {
                    Layout.fillWidth: true
                    text: qsTr("PAUSE")
                    enabled: actionPanel.hasSelection && actionPanel.groupOperationIdle
                    onClicked: actionPanel.pauseSelectedVehicles()
                }
            }
        }

        SwarmMissionStartResultPanel {
            Layout.fillWidth: true
            transaction: actionPanel._missionDispatcher.currentStartTransaction
        }
    }
}
