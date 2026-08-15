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

// Transport-layer link status panel (A03).
// Intentionally shows only Transport state: name / endpoint / transport / baud / open / RX / TX.
// RF / RSSI / LQ / SNR are NOT shown (no reliable source, see swarm-project/08-decisions.md D-007).
SettingsPage {
    function formatBytes(bytes) {
        if (bytes < 1024) return bytes + " B"
        if (bytes < 1024 * 1024) return (bytes / 1024).toFixed(1) + " KB"
        if (bytes < 1024 * 1024 * 1024) return (bytes / (1024 * 1024)).toFixed(1) + " MB"
        return (bytes / (1024 * 1024 * 1024)).toFixed(1) + " GB"
    }

    SettingsGroupLayout {
        heading:            qsTr("Link Transport Status")
        headingDescription: qsTr("Transport-layer state only. RF / RSSI / LQ / SNR are not shown.")

        QGCLabel {
            text:       qsTr("No links connected")
            visible:    LinkStatusModel.links.count === 0
        }

        Repeater {
            model: LinkStatusModel.links

            delegate: ColumnLayout {
                Layout.fillWidth:   true
                spacing:            ScreenTools.defaultFontPixelHeight / 4

                RowLayout {
                    Layout.fillWidth:   true

                    QGCLabel {
                        Layout.fillWidth:   true
                        text:               object.name
                        font.bold:          true
                    }

                    QGCLabel {
                        text:       object.connected ? qsTr("OPEN") : qsTr("CLOSED")
                        color:      object.connected ? QGroundControl.globalPalette.colorGreen : QGroundControl.globalPalette.colorRed
                        font.bold:  true
                    }
                }

                GridLayout {
                    columns:        2
                    columnSpacing:  ScreenTools.defaultFontPixelWidth * 2
                    rowSpacing:     ScreenTools.defaultFontPixelHeight / 4

                    QGCLabel { text: qsTr("Endpoint") }
                    QGCLabel { text: object.endpoint !== "" ? object.endpoint : "-" }

                    QGCLabel { text: qsTr("Transport") }
                    QGCLabel { text: object.transportType }

                    QGCLabel { text: qsTr("Baud"); visible: object.baud > 0 }
                    QGCLabel { text: object.baud; visible: object.baud > 0 }

                    QGCLabel { text: qsTr("RX bytes") }
                    QGCLabel { text: formatBytes(object.rxBytes) }

                    QGCLabel { text: qsTr("TX bytes") }
                    QGCLabel { text: formatBytes(object.txBytes) }
                }
            }
        }
    }
}
