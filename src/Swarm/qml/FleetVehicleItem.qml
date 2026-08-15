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

// Single vehicle row for FleetPanel. The QGCCheckBox is the selection control
// (toggle in/out of selectedVehicles). The row background/border and the
// checkbox are both driven by the single _selected state, kept in sync by
// explicitly recomputing whenever selectedVehicles changes.

Rectangle {
    id: root

    required property var vehicle     ///< Vehicle object from MultiVehicleManager.vehicles
    required property var panel       ///< FleetPanel owning selection helpers and column widths

    property bool _selected: false

    function refreshSelected() {
        _selected = false
        if (vehicle) {
            for (var i = 0; i < QGroundControl.multiVehicleManager.selectedVehicles.count; i++) {
                if (QGroundControl.multiVehicleManager.selectedVehicles.get(i).id === vehicle.id) {
                    _selected = true
                    break
                }
            }
        }
        if (checkBox) {
            checkBox.checked = _selected
        }
    }

    Connections {
        target: QGroundControl.multiVehicleManager.selectedVehicles
        function onCountChanged() { root.refreshSelected() }
    }

    Component.onCompleted: refreshSelected()

    radius:         ScreenTools.defaultFontPixelHeight / 4
    color:          _selected ? "#cce0ff" : "transparent"
    border.width:   _selected ? 2 : 0
    border.color:   "#1a73e8"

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

        QGCCheckBox {
            id:                 checkBox
            Layout.preferredWidth:  panel.colW.check
            Layout.fillWidth:       false
            onClicked: {
                if (checkBox.checked) {
                    QGroundControl.multiVehicleManager.selectVehicle(vehicle.id)
                } else {
                    QGroundControl.multiVehicleManager.deselectVehicle(vehicle.id)
                }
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
}
