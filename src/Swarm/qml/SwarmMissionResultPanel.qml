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

// Per-vehicle result list for the current (or last completed) group mission
// upload transaction. Each row is "UAV<n> <STATE>" driven by
// SwarmMissionTargetResult.

Item {
    id: resultPanel

    readonly property var _dispatcher: QGroundControl.swarmManager.missionDispatcher
    readonly property var _transaction: _dispatcher ? _dispatcher.currentTransaction : null
    readonly property var _results: _transaction ? _transaction.results : null

    implicitHeight: column.implicitHeight

    ColumnLayout {
        id: column

        anchors.fill: parent
        spacing: ScreenTools.defaultFontPixelHeight * 0.3

        QGCLabel {
            text: qsTr("MISSION RESULTS")
            font.bold: true
            visible: resultPanel._results && resultPanel._results.count > 0
        }

        Repeater {
            model: resultPanel._results

            delegate: RowLayout {
                QGCLabel {
                    text: qsTr("UAV%1").arg(object ? object.vehicleId : "?")
                    Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 8
                }

                QGCLabel {
                    text: object ? object.stateName : ""
                    font.bold: true
                }
            }
        }
    }
}
