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
//
// Selection: clicking anywhere on the row toggles this vehicle in/out of the
// fleet execution set (selectedVehicles). The row and the checkbox indicator
// are both driven by the single _selected state, so they always stay in sync.

Rectangle {
    id: root

    required property var vehicle     ///< Vehicle object from MultiVehicleManager.vehicles
    required property var panel       ///< FleetPanel owning selection helpers and column widths

    // Selected state, explicitly refreshed whenever selectedVehicles changes so
    // we never rely on implicit QML binding dependency tracking (which is fragile
    // through QmlObjectListModel get()).
    property bool _selected: false

    function refreshSelected() {
        _selected = false
        if (!vehicle) return
        for (var i = 0; i < QGroundControl.multiVehicleManager.selectedVehicles.count; i++) {
            if (QGroundControl.multiVehicleManager.selectedVehicles.get(i).id === vehicle.id) {
                _selected = true
                return
            }
        }
    }

    Connections {
        target: QGroundControl.multiVehicleManager.selectedVehicles
        function onCountChanged() { root.refreshSelected() }
    }

    Component.onCompleted: refreshSelected()

    radius:         ScreenTools.defaultFontPixelHeight / 4
    color:          _selected ? "#cce0ff" : "transparent"    // light blue tint
    border.width:   _selected ? 2 : 0
    border.color:   "#1a73e8"                                // clear blue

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

    GridLayout {
        anchors.fill:           parent
        anchors.leftMargin:     ScreenTools.defaultFontPixelWidth / 2
        anchors.rightMargin:    ScreenTools.defaultFontPixelWidth / 2

        columns:        8
        columnSpacing:  panel.colW.spacing
        rowSpacing:     0

        Rectangle {
            Layout.preferredWidth:  panel.colW.check
            Layout.preferredHeight: ScreenTools.defaultFontPixelHeight
            Layout.fillWidth:       false
            radius:                 3
            color:                  root._selected ? "#1a73e8" : "transparent"
            border.width:           1
            border.color:           "#888888"

            Text {
                anchors.centerIn:   parent
                text:               root._selected ? "✓" : ""
                color:              "white"
                font.pixelSize:     ScreenTools.defaultFontPixelHeight * 0.75
            }
        }

        QGCLabel {
            Layout.preferredWidth:  panel.colW.name
            Layout.fillWidth:       false
            text:                   root.nameText()
            elide:                  Text.ElideRight
            font.bold:              root._selected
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

    // Tap anywhere on the row to toggle selection.
    TapHandler {
        onTapped: panel.toggleSelect(vehicle.id)
    }
}
