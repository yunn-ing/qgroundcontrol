/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "SwarmHealthManager.h"

#include "MultiVehicleManager.h"

#include <QDebug>


// --------------------------------------------------------------------------
// SwarmVehicleHealth
// --------------------------------------------------------------------------

SwarmVehicleHealth::SwarmVehicleHealth(
    Vehicle* vehicle,
    QObject* parent)
    : QObject(parent)
    , _vehicle(vehicle)
    , _vehicleId(vehicle ? vehicle->id() : 0)
{
    _clock.start();

    if (!_vehicle) {
        _unavailable = true;
        _recompute();
        return;
    }

    //
    // Any message belonging to this Vehicle means MAVLink
    // communication is still alive.
    //
    connect(
        _vehicle.data(),
        &Vehicle::messagesReceivedChanged,
        this,
        &SwarmVehicleHealth::_onMessagesReceived);

    //
    // Stream-specific semantic pulse.
    //
    connect(
        _vehicle.data(),
        &Vehicle::telemetryFreshnessReceived,
        this,
        &SwarmVehicleHealth::_onFreshnessReceived);

    connect(
        _vehicle.data(),
        &QObject::destroyed,
        this,
        [this]() {
            _vehicle = nullptr;
            _unavailable = true;
            _recompute();
        });

    _recompute();
}


QString SwarmVehicleHealth::stateText(int state) const
{
    switch (static_cast<State>(state)) {
    case Unknown:
        return QStringLiteral("UNKNOWN");

    case Ok:
        return QStringLiteral("OK");

    case Stale:
        return QStringLiteral("STALE");

    case Unavailable:
        return QStringLiteral("UNAVAILABLE");
    }

    return QStringLiteral("UNKNOWN");
}


void SwarmVehicleHealth::_onMessagesReceived()
{
    if (_unavailable) {
        return;
    }

    _lastCommsMs = _clock.elapsed();

    _recompute();
}


void SwarmVehicleHealth::_onFreshnessReceived(
    Vehicle::TelemetryFreshnessStream stream)
{
    if (_unavailable) {
        return;
    }

    const qint64 now = _clock.elapsed();

    switch (stream) {
    case Vehicle::TelemetryFreshnessHeartbeat:
        _lastHeartbeatMs = now;
        break;

    case Vehicle::TelemetryFreshnessAttitude:
        _lastAttitudeMs = now;
        break;

    case Vehicle::TelemetryFreshnessPosition:
        _lastPositionMs = now;
        break;

    case Vehicle::TelemetryFreshnessGps:
        _lastGpsMs = now;
        break;

    case Vehicle::TelemetryFreshnessBattery:
        _lastBatteryMs = now;
        break;
    }

    _recompute();
}


SwarmVehicleHealth::State
SwarmVehicleHealth::_freshnessState(
    qint64 lastSeenMs,
    qint64 timeoutMs) const
{
    if (_unavailable) {
        return Unavailable;
    }

    const qint64 now = _clock.elapsed();

    //
    // Do not show STALE immediately while a newly discovered
    // Vehicle is still receiving its initial telemetry.
    //
    if (lastSeenMs < 0) {
        return now < kStartupGraceMs
            ? Unknown
            : Stale;
    }

    return (now - lastSeenMs) <= timeoutMs
        ? Ok
        : Stale;
}


void SwarmVehicleHealth::_recompute()
{
    const State newComms =
        _freshnessState(
            _lastCommsMs,
            kCommsTimeoutMs);

    const State newHeartbeat =
        _freshnessState(
            _lastHeartbeatMs,
            kHeartbeatTimeoutMs);

    const State newAttitude =
        _freshnessState(
            _lastAttitudeMs,
            kAttitudeTimeoutMs);

    const State newPosition =
        _freshnessState(
            _lastPositionMs,
            kPositionTimeoutMs);

    const State newGps =
        _freshnessState(
            _lastGpsMs,
            kGpsTimeoutMs);

    const State newBattery =
        _freshnessState(
            _lastBatteryMs,
            kBatteryTimeoutMs);

    State newOverall = Ok;

    if (_unavailable) {
        newOverall = Unavailable;
    } else if (
        newComms == Stale ||
        newHeartbeat == Stale ||
        newAttitude == Stale ||
        newPosition == Stale ||
        newGps == Stale ||
        newBattery == Stale) {

        newOverall = Stale;

    } else if (
        newComms == Unknown ||
        newHeartbeat == Unknown ||
        newAttitude == Unknown ||
        newPosition == Unknown ||
        newGps == Unknown ||
        newBattery == Unknown) {

        newOverall = Unknown;
    }

    const bool changed =
        newOverall   != _overallState   ||
        newComms     != _commsState     ||
        newHeartbeat != _heartbeatState ||
        newAttitude  != _attitudeState  ||
        newPosition  != _positionState  ||
        newGps       != _gpsState       ||
        newBattery   != _batteryState;

    _overallState   = newOverall;
    _commsState     = newComms;
    _heartbeatState = newHeartbeat;
    _attitudeState  = newAttitude;
    _positionState  = newPosition;
    _gpsState       = newGps;
    _batteryState   = newBattery;

    if (changed) {
        qInfo()
            << "[SWARM HEALTH]"
            << "uav=" << _vehicleId
            << "overall=" << stateText(_overallState)
            << "comms=" << stateText(_commsState)
            << "hb=" << stateText(_heartbeatState)
            << "att=" << stateText(_attitudeState)
            << "pos=" << stateText(_positionState)
            << "gps=" << stateText(_gpsState)
            << "bat=" << stateText(_batteryState);

        emit healthChanged();
    }
}


void SwarmVehicleHealth::tick()
{
    _recompute();
}


// --------------------------------------------------------------------------
// SwarmHealthManager
// --------------------------------------------------------------------------

SwarmHealthManager::SwarmHealthManager(
    MultiVehicleManager* multiVehicleManager,
    QObject* parent)
    : QObject(parent)
    , _multiVehicleManager(multiVehicleManager)
    , _vehicles(this)
{
    if (_multiVehicleManager) {
        connect(
            _multiVehicleManager.data(),
            &MultiVehicleManager::vehicleAdded,
            this,
            &SwarmHealthManager::_addVehicle);

        connect(
            _multiVehicleManager.data(),
            &MultiVehicleManager::vehicleRemoved,
            this,
            &SwarmHealthManager::_removeVehicle);

        QmlObjectListModel* existing =
            _multiVehicleManager->vehicles();

        if (existing) {
            for (int i = 0; i < existing->count(); ++i) {
                Vehicle* vehicle =
                    qobject_cast<Vehicle*>(
                        existing->get(i));

                if (vehicle) {
                    _addVehicle(vehicle);
                }
            }
        }
    }

    _timer.setInterval(kTickMs);

    connect(
        &_timer,
        &QTimer::timeout,
        this,
        &SwarmHealthManager::_tick);

    _timer.start();
}


SwarmVehicleHealth*
SwarmHealthManager::_find(int vehicleId)
{
    for (int i = 0; i < _vehicles.count(); ++i) {
        auto* health =
            qobject_cast<SwarmVehicleHealth*>(
                _vehicles.get(i));

        if (health &&
            health->vehicleId() == vehicleId) {

            return health;
        }
    }

    return nullptr;
}


QObject*
SwarmHealthManager::healthForVehicle(
    int vehicleId)
{
    return _find(vehicleId);
}


void SwarmHealthManager::_addVehicle(
    Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    if (_find(vehicle->id())) {
        return;
    }

    auto* health =
        new SwarmVehicleHealth(
            vehicle,
            this);

    _vehicles.append(health);

    qInfo()
        << "[SWARM HEALTH]"
        << "vehicle added"
        << vehicle->id();
}


void SwarmHealthManager::_removeVehicle(
    Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    for (int i = 0; i < _vehicles.count(); ++i) {
        auto* health =
            qobject_cast<SwarmVehicleHealth*>(
                _vehicles.get(i));

        if (!health ||
            health->vehicleId() != vehicle->id()) {
            continue;
        }

        _vehicles.removeAt(i);

        health->deleteLater();

        qInfo()
            << "[SWARM HEALTH]"
            << "vehicle removed"
            << vehicle->id();

        return;
    }
}


void SwarmHealthManager::_tick()
{
    for (int i = 0; i < _vehicles.count(); ++i) {
        auto* health =
            qobject_cast<SwarmVehicleHealth*>(
                _vehicles.get(i));

        if (health) {
            health->tick();
        }
    }
}
