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
// A07: the row distinguishes the two selection concepts:
//   - activeVehicle    (single main view)    -> green border + highlighted/bold
//                                               row, set by clicking anywhere on
//                                               the row except the checkbox.
//   - selectedVehicles (fleet execution set) -> blue border + checked checkbox,
//                                               toggled by the checkbox.

Rectangle {
    id: root

    required property var vehicle     ///< Vehicle object from MultiVehicleManager.vehicles
    required property var panel       ///< FleetPanel owning selection helpers and column widths

    property bool isSelected: {
        if (!vehicle) return false;
        for (var i = 0; i < panel.selectedVehicles.count; i++) {
            if (panel.selectedVehicles.get(i).id === vehicle.id) return true;
        }
        return false;
    }

    radius:         ScreenTools.defaultFontPixelHeight / 4
    color:          isSelected ? qgcPal.buttonHighlight : "transparent"
    border.width:   isSelected ? 2 : 0
    border.color:   qgcPal.colorBlue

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

    // Clicking anywhere on the row toggles selection (multi-select). The checkbox
    // sits on top of this MouseArea and consumes its own clicks, so both the row
    // click and the checkbox perform the same toggle action.
    QGCMouseArea {
        anchors.fill:   parent
        onClicked:      panel.toggleSelect(vehicle.id)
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
            color:                  root.isSelected ? qgcPal.colorBlue : "transparent"
            border.width:           1
            border.color:           qgcPal.text

            Text {
                anchors.centerIn:   parent
                text:               root.isSelected ? "✓" : ""
                color:              "white"
                font.pixelSize:     ScreenTools.defaultFontPixelHeight * 0.75
            }
        }

        QGCLabel {
            Layout.preferredWidth:  panel.colW.name
            Layout.fillWidth:       false
            text:                   root.nameText()
            elide:                  Text.ElideRight
            font.bold:              root.isSelected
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
}
