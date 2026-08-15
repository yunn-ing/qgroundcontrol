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

// Single vehicle row for FleetPanel. Pure view: it renders one Vehicle and
// delegates selection to the owning FleetPanel (which owns the selection state
// via MultiVehicleManager.selectedVehicles).

GridLayout {
    id: root

    columns:        8
    columnSpacing:  panel.colW.spacing
    rowSpacing:     0

    required property var vehicle     ///< Vehicle object from MultiVehicleManager.vehicles
    required property var panel       ///< FleetPanel owning selection helpers and column widths

    QGCPalette { id: qgcPal; colorGroupEnabled: enabled }

    function nameText() {
        if (!vehicle) return ""
        return "UAV-" + (vehicle.id < 10 ? "0" : "") + vehicle.id
    }

    function batteryText() {
        if (!vehicle || vehicle.batteries.count === 0) return "—"
        var pct = vehicle.batteries.get(0).percentRemaining
        if (isNaN(pct.rawValue)) return "—"
        return pct.valueString + pct.units
    }

    function gpsText() {
        if (!vehicle) return "—"
        var lock = vehicle.gps.lock.enumStringValue
        if (lock === "" || lock === "None") return qsTr("No GPS")
        return lock + " · " + vehicle.gps.count.valueString + " " + qsTr("sat")
    }

    function altitudeText() {
        if (!vehicle || !vehicle.vehicle.telemetryAvailable) return "—"
        var alt = vehicle.vehicle.altitudeRelative
        return alt.valueString + " " + alt.units
    }

    function speedText() {
        if (!vehicle || !vehicle.vehicle.telemetryAvailable) return "—"
        var spd = vehicle.vehicle.groundSpeed
        return spd.valueString + " " + spd.units
    }

    QGCCheckBox {
        Layout.preferredWidth:  panel.colW.check
        Layout.fillWidth:       false
        checked:                vehicle ? panel.vehicleSelected(vehicle.id) : false
        onClicked:              panel.toggleSelect(vehicle.id)
    }

    QGCLabel {
        Layout.preferredWidth:  panel.colW.name
        Layout.fillWidth:       false
        text:                   root.nameText()
        elide:                  Text.ElideRight
    }

    QGCLabel {
        Layout.preferredWidth:  panel.colW.sysId
        Layout.fillWidth:       false
        text:                   vehicle ? vehicle.id : ""
    }

    QGCLabel {
        Layout.preferredWidth:  panel.colW.battery
        Layout.fillWidth:       false
        text:                   root.batteryText()
    }

    QGCLabel {
        Layout.preferredWidth:  panel.colW.gps
        Layout.fillWidth:       false
        text:                   root.gpsText()
        elide:                  Text.ElideRight
    }

    QGCLabel {
        Layout.preferredWidth:  panel.colW.mode
        Layout.fillWidth:       false
        text:                   vehicle ? vehicle.flightMode : ""
        elide:                  Text.ElideRight
    }

    QGCLabel {
        Layout.preferredWidth:  panel.colW.altitude
        Layout.fillWidth:       false
        text:                   root.altitudeText()
    }

    QGCLabel {
        Layout.preferredWidth:  panel.colW.speed
        Layout.fillWidth:       false
        text:                   root.speedText()
    }
}
