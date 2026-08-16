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

// Minimal group command actions (A09.1: GROUP ARM / GROUP DISARM).
//
// Both buttons are disabled when there is no selection or when a transaction
// is already running, which avoids concurrent group commands.

Item {
    id: actionPanel

    readonly property var _dispatcher: QGroundControl.swarmManager.commandDispatcher
    readonly property bool hasSelection: QGroundControl.swarmManager.selectedCount > 0
    readonly property bool busy: _dispatcher ? _dispatcher.busy : false

    implicitHeight: rowLayout.implicitHeight

    RowLayout {
        id: rowLayout

        anchors.fill: parent
        spacing: ScreenTools.defaultFontPixelWidth * 0.5

        QGCLabel {
            text: qsTr("GROUP ACTIONS")
            font.bold: true
        }

        Item { Layout.fillWidth: true }

        QGCButton {
            text: qsTr("ARM")
            enabled: actionPanel.hasSelection && !actionPanel.busy
            onClicked: actionPanel._dispatcher.groupArm()
        }

        QGCButton {
            text: qsTr("DISARM")
            enabled: actionPanel.hasSelection && !actionPanel.busy
            onClicked: actionPanel._dispatcher.groupDisarm()
        }

        QGCButton {
            text: qsTr("RTL")
            enabled: actionPanel.hasSelection && !actionPanel.busy
            onClicked: actionPanel._dispatcher.groupRTL()
        }

        QGCButton {
            text: qsTr("LAND")
            enabled: actionPanel.hasSelection && !actionPanel.busy
            onClicked: actionPanel._dispatcher.groupLand()
        }

        QGCButton {
            text: qsTr("HOLD")
            enabled: actionPanel.hasSelection && !actionPanel.busy
            onClicked: actionPanel._dispatcher.groupHold()
        }
    }
}
