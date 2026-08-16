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
#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>

#include "QmlObjectListModel.h"
#include "Vehicle.h"

class MultiVehicleManager;


class SwarmVehicleHealth : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int vehicleId
               READ vehicleId
               CONSTANT)

    Q_PROPERTY(State overallState
               READ overallState
               NOTIFY healthChanged)

    Q_PROPERTY(State commsState
               READ commsState
               NOTIFY healthChanged)

    Q_PROPERTY(State heartbeatState
               READ heartbeatState
               NOTIFY healthChanged)

    Q_PROPERTY(State attitudeState
               READ attitudeState
               NOTIFY healthChanged)

    Q_PROPERTY(State positionState
               READ positionState
               NOTIFY healthChanged)

    Q_PROPERTY(State gpsState
               READ gpsState
               NOTIFY healthChanged)

    Q_PROPERTY(State batteryState
               READ batteryState
               NOTIFY healthChanged)

public:
    enum State {
        Unknown = 0,
        Ok,
        Stale,
        Unavailable,
    };
    Q_ENUM(State)

    explicit SwarmVehicleHealth(
        Vehicle* vehicle,
        QObject* parent = nullptr);

    int vehicleId() const
    {
        return _vehicleId;
    }

    State overallState() const
    {
        return _overallState;
    }

    State commsState() const
    {
        return _commsState;
    }

    State heartbeatState() const
    {
        return _heartbeatState;
    }

    State attitudeState() const
    {
        return _attitudeState;
    }

    State positionState() const
    {
        return _positionState;
    }

    State gpsState() const
    {
        return _gpsState;
    }

    State batteryState() const
    {
        return _batteryState;
    }

    Q_INVOKABLE QString stateText(int state) const;

    void tick();

signals:
    void healthChanged();

private:
    void _onMessagesReceived();

    void _onFreshnessReceived(
        Vehicle::TelemetryFreshnessStream stream);

    State _freshnessState(
        qint64 lastSeenMs,
        qint64 timeoutMs) const;

    void _recompute();

private:
    QPointer<Vehicle> _vehicle;

    int _vehicleId = 0;

    QElapsedTimer _clock;

    qint64 _lastCommsMs     = -1;
    qint64 _lastHeartbeatMs = -1;
    qint64 _lastAttitudeMs  = -1;
    qint64 _lastPositionMs  = -1;
    qint64 _lastGpsMs       = -1;
    qint64 _lastBatteryMs   = -1;

    bool _unavailable = false;

    State _overallState   = Unknown;
    State _commsState     = Unknown;
    State _heartbeatState = Unknown;
    State _attitudeState  = Unknown;
    State _positionState  = Unknown;
    State _gpsState       = Unknown;
    State _batteryState   = Unknown;

    //
    // Current simulator rates:
    //
    // HEARTBEAT 1 Hz
    // ATTITUDE  10 Hz
    // POSITION   5 Hz
    // GPS        2 Hz
    // SYS_STATUS 1 Hz
    //
    // Keep thresholds deliberately tolerant of scheduling/jitter.
    //
    static constexpr qint64 kStartupGraceMs     = 4000;

    static constexpr qint64 kCommsTimeoutMs     = 3000;
    static constexpr qint64 kHeartbeatTimeoutMs = 3500;

    static constexpr qint64 kAttitudeTimeoutMs  = 1500;
    static constexpr qint64 kPositionTimeoutMs  = 2000;
    static constexpr qint64 kGpsTimeoutMs       = 3000;
    static constexpr qint64 kBatteryTimeoutMs   = 3500;
};


class SwarmHealthManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(
        QmlObjectListModel* vehicles
        READ vehicles
        CONSTANT)

public:
    explicit SwarmHealthManager(
        MultiVehicleManager* multiVehicleManager,
        QObject* parent = nullptr);

    QmlObjectListModel* vehicles()
    {
        return &_vehicles;
    }

    Q_INVOKABLE QObject* healthForVehicle(
        int vehicleId);

private:
    void _addVehicle(Vehicle* vehicle);
    void _removeVehicle(Vehicle* vehicle);
    void _tick();

    SwarmVehicleHealth* _find(
        int vehicleId);

private:
    QPointer<MultiVehicleManager> _multiVehicleManager;

    QmlObjectListModel _vehicles;

    QTimer _timer;

    static constexpr int kTickMs = 500;
};
