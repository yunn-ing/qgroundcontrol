/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#pragma once

#include <QObject>
#include <QString>

class SwarmRadioEndpoint : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int index
               READ index
               CONSTANT)

    Q_PROPERTY(QString logicalName
               READ logicalName
               CONSTANT)

    Q_PROPERTY(int expectedSysId
               READ expectedSysId
               CONSTANT)

    Q_PROPERTY(int seenSysId
               READ seenSysId
               NOTIFY statusChanged)

    Q_PROPERTY(QString seenLinkName
               READ seenLinkName
               NOTIFY statusChanged)

    Q_PROPERTY(MappingState mappingState
               READ mappingState
               NOTIFY statusChanged)

    Q_PROPERTY(QString mappingStateText
               READ mappingStateText
               NOTIFY statusChanged)

    Q_PROPERTY(bool communicationLost
               READ communicationLost
               NOTIFY statusChanged)

    Q_PROPERTY(QString communicationText
               READ communicationText
               NOTIFY statusChanged)

public:
    enum MappingState {
        NoVehicle = 0,
        Match,
        Mismatch,
        MultipleVehicles,
    };
    Q_ENUM(MappingState)

    explicit SwarmRadioEndpoint(
        int index,
        QObject* parent = nullptr);

    int index() const
    {
        return _index;
    }

    QString logicalName() const
    {
        return QStringLiteral("RADIO-%1").arg(_index);
    }

    int expectedSysId() const
    {
        return _index;
    }

    int seenSysId() const
    {
        return _seenSysId;
    }

    QString seenLinkName() const
    {
        return _seenLinkName;
    }

    MappingState mappingState() const
    {
        return _mappingState;
    }

    QString mappingStateText() const;

    bool communicationLost() const
    {
        return _communicationLost;
    }

    QString communicationText() const
    {
        if (_mappingState == NoVehicle) {
            return QStringLiteral("NO VEHICLE");
        }

        return _communicationLost
            ? QStringLiteral("COMMS LOST")
            : QStringLiteral("COMMS OK");
    }

    void updateObservation(
        int seenSysId,
        const QString& linkName,
        bool communicationLost,
        int vehicleCountOnLink);

signals:
    void statusChanged();

private:
    int _index = 0;

    int _seenSysId = 0;

    QString _seenLinkName;

    MappingState _mappingState = NoVehicle;

    bool _communicationLost = false;
};
