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
// selection state (no second selection data is kept here). Two concepts are
// deliberately kept separate:
//   - activeVehicle    (single main view): set by clicking a row (non-checkbox).
//   - selectedVehicles (fleet execution set): toggled by the checkbox.
//
// Each row shows: selection checkbox, name, sysid, battery %, GPS status,
// flight mode, altitude and ground speed.
//
// This panel intentionally shows no RF / RSSI / LQ (see swarm-project decisions).

Rectangle {
    id: fleetPanel

    color:      qgcPal.toolbarBackground
    radius:     ScreenTools.defaultFontPixelHeight / 2
    clip:       true

    property var    vehicles:         QGroundControl.multiVehicleManager.vehicles
    property var    selectedVehicles: QGroundControl.multiVehicleManager.selectedVehicles
    property QtObject colW:           colWObj

    property real   _margin:          ScreenTools.defaultFontPixelWidth / 2
    property real   _rowHeight:       ScreenTools.defaultFontPixelHeight * 2.0

    width:      colW.total + _margin * 2

    QtObject {
        id: colWObj

        readonly property real spacing:    ScreenTools.defaultFontPixelWidth / 2
        readonly property real check:      ScreenTools.implicitCheckBoxHeight
        readonly property real name:       ScreenTools.defaultFontPixelWidth * 7
        readonly property real sysId:      ScreenTools.defaultFontPixelWidth * 4
        readonly property real battery:    ScreenTools.defaultFontPixelWidth * 5
        readonly property real gps:        ScreenTools.defaultFontPixelWidth * 9
        readonly property real mode:       ScreenTools.defaultFontPixelWidth * 8
        readonly property real altitude:   ScreenTools.defaultFontPixelWidth * 7
        readonly property real speed:      ScreenTools.defaultFontPixelWidth * 6
        readonly property real total:      check + name + sysId + battery + gps + mode + altitude + speed + spacing * 7
    }

    QGCPalette { id: qgcPal }

    function vehicleSelected(vehicleId) {
        for (var i = 0; i < selectedVehicles.count; i++) {
            if (selectedVehicles.get(i).id === vehicleId) {
                return true
            }
        }
        return false
    }

    function toggleSelect(vehicleId) {
        if (vehicleSelected(vehicleId)) {
            QGroundControl.multiVehicleManager.deselectVehicle(vehicleId)
        } else {
            QGroundControl.multiVehicleManager.selectVehicle(vehicleId)
        }
    }

    function selectAll() {
        for (var i = 0; i < vehicles.count; i++) {
            var vehicleId = vehicles.get(i).id
            if (!vehicleSelected(vehicleId)) {
                QGroundControl.multiVehicleManager.selectVehicle(vehicleId)
            }
        }
    }

    function clearSelection() {
        QGroundControl.multiVehicleManager.deselectAllVehicles()
    }

    // Single-select (A07): make one vehicle the active main-view vehicle.
    // activeVehicle is a Q_PROPERTY with a WRITE method (setActiveVehicle), so it
    // is assigned through property syntax from QML; setActiveVehicle() itself is
    // not Q_INVOKABLE.
    function activateVehicle(vehicleId) {
        var vehicle = QGroundControl.multiVehicleManager.getVehicleById(vehicleId)
        if (vehicle && QGroundControl.multiVehicleManager.activeVehicle !== vehicle) {
            QGroundControl.multiVehicleManager.activeVehicle = vehicle
        }
    }

    ColumnLayout {
        anchors.fill:       parent
        anchors.margins:    _margin
        spacing:            _margin / 2

        // Header: title + selected/total
        RowLayout {
            Layout.fillWidth:   true

            QGCLabel {
                text:           qsTr("FLEET")
                font.bold:      true
                font.pointSize: ScreenTools.largeFontPointSize
            }

            Item { Layout.fillWidth: true }

            QGCLabel {
                text:       selectedVehicles.count + " / " + vehicles.count
                font.bold:  true
            }
        }

        // Column headings (same widths as the vehicle rows)
        GridLayout {
            columns:        8
            columnSpacing:  colW.spacing
            Layout.fillWidth: true

            Item { Layout.preferredWidth: colW.check;  Layout.fillWidth: false }
            QGCLabel { Layout.preferredWidth: colW.name;      Layout.fillWidth: false; text: qsTr("Name");   font.bold: true }
            QGCLabel { Layout.preferredWidth: colW.sysId;     Layout.fillWidth: false; text: qsTr("ID");     font.bold: true }
            QGCLabel { Layout.preferredWidth: colW.battery;   Layout.fillWidth: false; text: qsTr("Batt");   font.bold: true }
            QGCLabel { Layout.preferredWidth: colW.gps;       Layout.fillWidth: false; text: qsTr("GPS");    font.bold: true }
            QGCLabel { Layout.preferredWidth: colW.mode;      Layout.fillWidth: false; text: qsTr("Mode");   font.bold: true }
            QGCLabel { Layout.preferredWidth: colW.altitude;  Layout.fillWidth: false; text: qsTr("Alt");    font.bold: true }
            QGCLabel { Layout.preferredWidth: colW.speed;     Layout.fillWidth: false; text: qsTr("Speed");  font.bold: true }
        }

        // Vehicle rows
        ListView {
            id:                 vehicleList
            Layout.fillWidth:   true
            Layout.fillHeight:  true
            clip:               true
            spacing:            ScreenTools.defaultFontPixelHeight / 4
            model:              vehicles

            delegate: FleetVehicleItem {
                width:      vehicleList.width
                height:     fleetPanel._rowHeight
                vehicle:    object
                panel:      fleetPanel
            }
        }

        // Footer actions
        RowLayout {
            Layout.fillWidth:   true
            spacing:            _margin

            QGCButton {
                text:       qsTr("Select All")
                enabled:    vehicles.count > 0 && selectedVehicles.count !== vehicles.count
                onClicked:  fleetPanel.selectAll()
            }

            QGCButton {
                text:       qsTr("Clear")
                enabled:    selectedVehicles.count > 0
                onClicked:  fleetPanel.clearSelection()
            }
        }
    }
}
