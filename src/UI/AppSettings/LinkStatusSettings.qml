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
import QGroundControl.Palette
import QGroundControl.Swarm

// Transport-layer radio link status (A03).
// Shows RADIO-n link transport state only (name / endpoint / baud / connected).
// RF / RSSI / LQ / SNR are NOT shown (no reliable source, see D-007).
SettingsPage {
    SettingsGroupLayout {
        heading:            qsTr("Radio Links")
        headingDescription: qsTr("Transport-layer state only. RF / RSSI / SNR are not shown.")

        RadioLinkStatusPanel {
            Layout.fillWidth: true
        }
    }
}
