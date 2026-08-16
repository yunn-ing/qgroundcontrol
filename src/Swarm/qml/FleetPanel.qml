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

// Fleet multi-vehicle panel (A06 + A07).
//
// Lists every vehicle known to MultiVehicleManager and reuses the manager's own
// state directly — there is no second selection data structure here:
//   - vehicles         -> MultiVehicleManager.vehicles
//   - selectedVehicles -> MultiVehicleManager.selectedVehicles
//   - activeVehicle    -> MultiVehicleManager.activeVehicle
//
// Two concepts are kept separate: clicking a card body sets activeVehicle
// (main view), clicking the left selection box toggles selectedVehicles
// (execution set).

Item {
    id: fleetPanel

    readonly property var _manager: QGroundControl.multiVehicleManager
    readonly property var _vehicles: _manager.vehicles
    readonly property var _selectedVehicles: _manager.selectedVehicles

    property var missionController: null

    // QmlObjectListModel::clear() (deselectAllVehicles) emits modelReset, not
    // countChanged. Bump an epoch on both so any binding that depends on the
    // selection re-evaluates. This is a version counter, not selection data.
    property int _selectionEpoch: 0

    Connections {
        target: _selectedVehicles
        function onCountChanged() { fleetPanel._selectionEpoch++ }
        function onModelReset() { fleetPanel._selectionEpoch++ }
    }

    readonly property int vehicleCount: _vehicles ? _vehicles.count : 0

    readonly property int selectedCount: {
        fleetPanel._selectionEpoch
        return _selectedVehicles ? _selectedVehicles.count : 0
    }

    readonly property real _margin: ScreenTools.defaultFontPixelWidth * 0.7

    implicitWidth:  400
    implicitHeight: ScreenTools.defaultFontPixelHeight * 26

    QGCPalette {
        id: qgcPal
        colorGroupEnabled: fleetPanel.enabled
    }

    // ============================================================
    // Selection helpers
    // ============================================================
    function vehicleSelected(vehicleId) {
        if (!_selectedVehicles) {
            return false
        }

        for (let i = 0; i < _selectedVehicles.count; ++i) {
            const vehicle = _selectedVehicles.get(i)
            if (vehicle && vehicle.id === vehicleId) {
                return true
            }
        }

        return false
    }

    function toggleVehicleSelection(vehicle) {
        if (!vehicle) {
            return
        }

        if (vehicleSelected(vehicle.id)) {
            _manager.deselectVehicle(vehicle.id)
        } else {
            _manager.selectVehicle(vehicle.id)
        }
    }

    function selectAllVehicles() {
        if (!_vehicles) {
            return
        }

        for (let i = 0; i < _vehicles.count; ++i) {
            const vehicle = _vehicles.get(i)
            if (vehicle && !vehicleSelected(vehicle.id)) {
                _manager.selectVehicle(vehicle.id)
            }
        }
    }

    function clearSelection() {
        _manager.deselectAllVehicles()
    }

    function makeActive(vehicle) {
        if (!vehicle) {
            return
        }
        _manager.activeVehicle = vehicle
    }

    // ============================================================
    // Background
    // ============================================================
    Rectangle {
        anchors.fill: parent
        color: qgcPal.window
        border.width: 1
        border.color: qgcPal.text
        radius: ScreenTools.defaultFontPixelWidth * 0.5
        opacity: 0.95
    }

    ColumnLayout {
        anchors {
            fill: parent
            margins: fleetPanel._margin
        }

        spacing: fleetPanel._margin

        // ========================================================
        // Header
        // ========================================================
        RowLayout {
            Layout.fillWidth: true

            QGCLabel {
                text: qsTr("FLEET")
                font.bold: true
                font.pointSize: ScreenTools.largeFontPointSize
            }

            Item { Layout.fillWidth: true }

            QGCLabel {
                text: qsTr("%1 / %2 selected")
                          .arg(fleetPanel.selectedCount)
                          .arg(fleetPanel.vehicleCount)
            }
        }

        // ========================================================
        // Selection actions
        // ========================================================
        RowLayout {
            Layout.fillWidth: true

            QGCButton {
                text: qsTr("Select All")
                enabled: fleetPanel.vehicleCount > 0 &&
                         fleetPanel.selectedCount !== fleetPanel.vehicleCount
                onClicked: fleetPanel.selectAllVehicles()
            }

            QGCButton {
                text: qsTr("Clear")
                enabled: fleetPanel.selectedCount > 0
                onClicked: fleetPanel.clearSelection()
            }
        }

        // ========================================================
        // Group command actions + results
        // ========================================================
        SwarmActionPanel {
            Layout.fillWidth: true
            missionController: fleetPanel.missionController
        }

        SwarmCommandResultPanel {
            Layout.fillWidth: true
        }

        SwarmMissionResultPanel {
            Layout.fillWidth: true
        }

        // ========================================================
        // Scrollable fleet body: UAV cards first, then RADIO LINKS
        // ========================================================
        Flickable {
            id: fleetScroll

            Layout.fillWidth: true
            Layout.fillHeight: true

            clip: true
            contentWidth: width
            contentHeight: fleetBody.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: fleetBody

                width: fleetScroll.width
                spacing: ScreenTools.defaultFontPixelHeight * 0.4

                Repeater {
                    model: fleetPanel._vehicles

                    delegate: FleetVehicleItem {
                        required property var object

                        Layout.fillWidth: true

                        vehicle: object

                        health: QGroundControl.swarmManager.healthManager
                                ? QGroundControl.swarmManager.healthManager.healthForVehicle(object.id)
                                : null

                        active: vehicle &&
                                fleetPanel._manager.activeVehicle === vehicle

                        selected: {
                            fleetPanel._selectionEpoch
                            return vehicle
                                ? fleetPanel.vehicleSelected(vehicle.id)
                                : false
                        }

                        onActivateRequested: function(vehicle) {
                            fleetPanel.makeActive(vehicle)
                        }

                        onSelectionToggleRequested: function(vehicle) {
                            fleetPanel.toggleVehicleSelection(vehicle)
                        }
                    }
                }

                QGCLabel {
                    Layout.fillWidth: true
                    visible: fleetPanel.vehicleCount === 0
                    text: qsTr("No vehicles connected")
                }

                SwarmRadioPanel {
                    Layout.fillWidth: true
                    radioManager: QGroundControl.swarmManager.radioManager
                }
            }
        }
    }
}
