/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "SwarmRadioEndpoint.h"


SwarmRadioEndpoint::SwarmRadioEndpoint(
    int index,
    QObject* parent)
    : QObject(parent)
    , _index(index)
{
}


QString SwarmRadioEndpoint::mappingStateText() const
{
    switch (_mappingState) {
    case NoVehicle:
        return QStringLiteral("NO VEHICLE");

    case Match:
        return QStringLiteral("MATCH");

    case Mismatch:
        return QStringLiteral("MISMATCH");

    case MultipleVehicles:
        return QStringLiteral("MULTIPLE");
    }

    return QStringLiteral("UNKNOWN");
}


void SwarmRadioEndpoint::updateObservation(
    int seenSysId,
    const QString& linkName,
    bool communicationLost,
    int vehicleCountOnLink)
{
    MappingState newState = NoVehicle;

    if (vehicleCountOnLink > 1) {
        newState = MultipleVehicles;
    } else if (vehicleCountOnLink == 1) {
        newState =
            seenSysId == expectedSysId()
            ? Match
            : Mismatch;
    }

    if (_seenSysId == seenSysId &&
        _seenLinkName == linkName &&
        _communicationLost == communicationLost &&
        _mappingState == newState) {

        return;
    }

    _seenSysId = seenSysId;
    _seenLinkName = linkName;
    _communicationLost = communicationLost;
    _mappingState = newState;

    emit statusChanged();
}
