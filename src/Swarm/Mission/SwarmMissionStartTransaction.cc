/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "SwarmMissionStartTransaction.h"

#include "Vehicle.h"

#include <QDebug>


// --------------------------------------------------------------------------
// SwarmMissionStartTargetResult
// --------------------------------------------------------------------------

SwarmMissionStartTargetResult::SwarmMissionStartTargetResult(
    Vehicle* vehicle,
    QObject* parent)
    : QObject(parent)
    , _vehicle(vehicle)
    , _vehicleId(vehicle ? vehicle->id() : 0)
{
    _modeAttemptTimer.setSingleShot(true);
    _armTimer.setSingleShot(true);
    _globalTimer.setSingleShot(true);

    connect(
        &_modeAttemptTimer,
        &QTimer::timeout,
        this,
        &SwarmMissionStartTargetResult::_onModeAttemptTimeout);

    connect(
        &_armTimer,
        &QTimer::timeout,
        this,
        &SwarmMissionStartTargetResult::_onArmTimeout);

    connect(
        &_globalTimer,
        &QTimer::timeout,
        this,
        &SwarmMissionStartTargetResult::_onGlobalTimeout);

    if (!_vehicle) {
        _state = Unavailable;
        return;
    }

    connect(
        _vehicle.data(),
        &Vehicle::flightModeChanged,
        this,
        &SwarmMissionStartTargetResult::_onFlightModeChanged);

    connect(
        _vehicle.data(),
        &Vehicle::armedChanged,
        this,
        &SwarmMissionStartTargetResult::_onArmedChanged);

    connect(
        _vehicle.data(),
        &Vehicle::mavCommandResult,
        this,
        &SwarmMissionStartTargetResult::_onMavCommandResult);

    connect(
        _vehicle.data(),
        &QObject::destroyed,
        this,
        [this]() {
            _vehicle = nullptr;

            if (!isTerminal()) {
                _finish(Unavailable);
            }
        });
}


QString SwarmMissionStartTargetResult::stateText() const
{
    switch (_state) {
    case Pending:
        return QStringLiteral("PENDING");

    case SettingMissionMode:
        return QStringLiteral("SETTING MODE");

    case Arming:
        return QStringLiteral("ARMING");

    case Succeeded:
        return QStringLiteral("SUCCESS");

    case Rejected:
        return QStringLiteral("REJECTED");

    case TimedOut:
        return QStringLiteral("TIMEOUT");

    case Failed:
        return QStringLiteral("FAILED");

    case Unavailable:
        return QStringLiteral("UNAVAILABLE");
    }

    return QStringLiteral("UNKNOWN");
}


bool SwarmMissionStartTargetResult::isTerminal() const
{
    switch (_state) {
    case Succeeded:
    case Rejected:
    case TimedOut:
    case Failed:
    case Unavailable:
        return true;

    case Pending:
    case SettingMissionMode:
    case Arming:
        return false;
    }

    return true;
}


void SwarmMissionStartTargetResult::_setState(State state)
{
    if (_state == state) {
        return;
    }

    if (isTerminal()) {
        return;
    }

    _state = state;

    qInfo()
        << "[SWARM MISSION START]"
        << "uav=" << _vehicleId
        << "state=" << stateText();

    emit stateChanged();
}


void SwarmMissionStartTargetResult::_finish(State state)
{
    if (isTerminal()) {
        return;
    }

    _modeAttemptTimer.stop();
    _armTimer.stop();
    _globalTimer.stop();

    _setState(state);

    emit terminalReached();
}


void SwarmMissionStartTargetResult::start()
{
    if (_state != Pending) {
        return;
    }

    Vehicle* vehicle = _vehicle.data();

    if (!vehicle) {
        _finish(Unavailable);
        return;
    }

    _missionFlightMode = vehicle->missionFlightMode();

    if (_missionFlightMode.isEmpty()) {
        qWarning()
            << "[SWARM MISSION START]"
            << "uav=" << _vehicleId
            << "missionFlightMode empty";

        _finish(Failed);
        return;
    }

    // 30s is only the final hard fallback for a whole Group Start target.
    // It sends no MAVLink and is not protocol retry.
    _globalTimer.start(kGlobalTimeoutMs);

    // If the vehicle already satisfies the target state, succeed immediately.
    _checkVehicleState();

    if (isTerminal()) {
        return;
    }

    _startMissionModePhase();
}


void SwarmMissionStartTargetResult::_startMissionModePhase()
{
    Vehicle* vehicle = _vehicle.data();

    if (!vehicle) {
        _finish(Unavailable);
        return;
    }

    if (vehicle->flightMode().compare(
            _missionFlightMode,
            Qt::CaseInsensitive) == 0) {

        _missionModeConfirmed();
        return;
    }

    _modeAttemptCount = 0;

    _setState(SettingMissionMode);

    _sendMissionModeAttempt();
}


void SwarmMissionStartTargetResult::_sendMissionModeAttempt()
{
    if (_state != SettingMissionMode) {
        return;
    }

    Vehicle* vehicle = _vehicle.data();

    if (!vehicle) {
        _finish(Unavailable);
        return;
    }

    if (vehicle->flightMode().compare(
            _missionFlightMode,
            Qt::CaseInsensitive) == 0) {

        _missionModeConfirmed();
        return;
    }

    if (_modeAttemptCount >= kModeMaxAttempts) {
        _finish(TimedOut);
        return;
    }

    ++_modeAttemptCount;

    qInfo()
        << "[SWARM MISSION START]"
        << "uav=" << _vehicleId
        << "mode attempt=" << _modeAttemptCount
        << "target=" << _missionFlightMode;

    // Keep using QGC Vehicle/FirmwarePlugin native mode path.
    // Swarm does not encode PX4 custom_mode nor build SET_MODE.
    vehicle->setFlightMode(_missionFlightMode);

    _modeAttemptTimer.start(kModeAttemptTimeoutMs);
}


void SwarmMissionStartTargetResult::_missionModeConfirmed()
{
    if (isTerminal()) {
        return;
    }

    _modeAttemptTimer.stop();

    Vehicle* vehicle = _vehicle.data();

    if (!vehicle) {
        _finish(Unavailable);
        return;
    }

    qInfo()
        << "[SWARM MISSION START]"
        << "uav=" << _vehicleId
        << "mission mode confirmed"
        << vehicle->flightMode();

    _startArmPhase();
}


void SwarmMissionStartTargetResult::_startArmPhase()
{
    if (isTerminal()) {
        return;
    }

    Vehicle* vehicle = _vehicle.data();

    if (!vehicle) {
        _finish(Unavailable);
        return;
    }

    if (vehicle->armed()) {
        _armedConfirmed();
        return;
    }

    _setState(Arming);

    qInfo()
        << "[SWARM MISSION START]"
        << "uav=" << _vehicleId
        << "arm request";

    // ARM is requested once from the Swarm business layer.
    // MAVLink command queue/retry stays with Vehicle.
    vehicle->setArmed(true, false);

    _armTimer.start(kArmTimeoutMs);
}


void SwarmMissionStartTargetResult::_armedConfirmed()
{
    if (isTerminal()) {
        return;
    }

    Vehicle* vehicle = _vehicle.data();

    if (!vehicle) {
        _finish(Unavailable);
        return;
    }

    if (!vehicle->armed()) {
        return;
    }

    const bool missionMode =
        vehicle->flightMode().compare(
            _missionFlightMode,
            Qt::CaseInsensitive) == 0;

    if (!missionMode) {
        return;
    }

    _armTimer.stop();

    qInfo()
        << "[SWARM MISSION START]"
        << "uav=" << _vehicleId
        << "mission+armed confirmed";

    _finish(Succeeded);
}


void SwarmMissionStartTargetResult::_checkVehicleState()
{
    if (isTerminal()) {
        return;
    }

    Vehicle* vehicle = _vehicle.data();

    if (!vehicle) {
        _finish(Unavailable);
        return;
    }

    const bool missionMode =
        vehicle->flightMode().compare(
            _missionFlightMode,
            Qt::CaseInsensitive) == 0;

    const bool armed = vehicle->armed();

    // Final SUCCESS must come from real vehicle-reported state.
    if (missionMode && armed) {
        _finish(Succeeded);
        return;
    }

    if (_state == SettingMissionMode && missionMode) {
        _missionModeConfirmed();
        return;
    }

    if (_state == Arming && missionMode && armed) {
        _armedConfirmed();
    }
}


void SwarmMissionStartTargetResult::_onModeAttemptTimeout()
{
    if (_state != SettingMissionMode || isTerminal()) {
        return;
    }

    Vehicle* vehicle = _vehicle.data();

    if (!vehicle) {
        _finish(Unavailable);
        return;
    }

    // Avoid a false timeout when the timer boundary and HEARTBEAT race.
    if (vehicle->flightMode().compare(
            _missionFlightMode,
            Qt::CaseInsensitive) == 0) {

        _missionModeConfirmed();
        return;
    }

    if (_modeAttemptCount < kModeMaxAttempts) {
        _sendMissionModeAttempt();
        return;
    }

    qWarning()
        << "[SWARM MISSION START]"
        << "uav=" << _vehicleId
        << "mission mode timeout";

    _finish(TimedOut);
}


void SwarmMissionStartTargetResult::_onArmTimeout()
{
    if (_state != Arming || isTerminal()) {
        return;
    }

    _checkVehicleState();

    if (isTerminal()) {
        return;
    }

    qWarning()
        << "[SWARM MISSION START]"
        << "uav=" << _vehicleId
        << "armed state timeout";

    _finish(TimedOut);
}


void SwarmMissionStartTargetResult::_onGlobalTimeout()
{
    if (isTerminal()) {
        return;
    }

    qWarning()
        << "[SWARM MISSION START]"
        << "uav=" << _vehicleId
        << "global 30s timeout";

    _finish(TimedOut);
}


void SwarmMissionStartTargetResult::_onFlightModeChanged(
    const QString& flightMode)
{
    if (isTerminal()) {
        return;
    }

    if (flightMode.compare(
            _missionFlightMode,
            Qt::CaseInsensitive) != 0) {
        return;
    }

    _checkVehicleState();
}


void SwarmMissionStartTargetResult::_onArmedChanged(bool armed)
{
    if (isTerminal() || !armed) {
        return;
    }

    _checkVehicleState();
}


void SwarmMissionStartTargetResult::_onMavCommandResult(
    int vehicleId,
    int targetComponent,
    int command,
    int ackResult,
    int failureCode)
{
    Q_UNUSED(targetComponent)

    if (isTerminal()) {
        return;
    }

    if (vehicleId != _vehicleId) {
        return;
    }

    // Group Mission Start only cares about the ARM COMMAND_ACK.
    if (command != MAV_CMD_COMPONENT_ARM_DISARM) {
        return;
    }

    // ARM ACK only has business meaning in the Arming phase.
    if (_state != Arming) {
        return;
    }

    // Handle the more specific Vehicle-level failure first.
    if (failureCode ==
        static_cast<int>(
            Vehicle::MavCmdResultFailureNoResponseToCommand)) {

        qWarning()
            << "[SWARM MISSION START]"
            << "uav=" << _vehicleId
            << "arm no response";

        _finish(TimedOut);
        return;
    }

    if (failureCode ==
        static_cast<int>(
            Vehicle::MavCmdResultFailureDuplicateCommand)) {

        qWarning()
            << "[SWARM MISSION START]"
            << "uav=" << _vehicleId
            << "duplicate arm command";

        _finish(Failed);
        return;
    }

    switch (ackResult) {
    case MAV_RESULT_ACCEPTED:
        // ACK != SUCCESS.
        // Keep waiting for HEARTBEAT -> armed=true.
        _checkVehicleState();
        return;

    case MAV_RESULT_IN_PROGRESS:
        return;

    case MAV_RESULT_TEMPORARILY_REJECTED:
    case MAV_RESULT_DENIED:
    case MAV_RESULT_UNSUPPORTED:

        qWarning()
            << "[SWARM MISSION START]"
            << "uav=" << _vehicleId
            << "arm rejected"
            << "result=" << ackResult;

        _finish(Rejected);
        return;

    case MAV_RESULT_FAILED:
    case MAV_RESULT_CANCELLED:

        qWarning()
            << "[SWARM MISSION START]"
            << "uav=" << _vehicleId
            << "arm failed"
            << "result=" << ackResult;

        _finish(Failed);
        return;

    default:
        qWarning()
            << "[SWARM MISSION START]"
            << "uav=" << _vehicleId
            << "unknown arm result="
            << ackResult;

        _finish(Failed);
        return;
    }
}


// --------------------------------------------------------------------------
// SwarmMissionStartTransaction
// --------------------------------------------------------------------------

SwarmMissionStartTransaction::SwarmMissionStartTransaction(
    const QList<Vehicle*>& vehicles,
    QObject* parent)
    : QObject(parent)
    , _results(this)
{
    // `vehicles` is already the immutable snapshot captured by the dispatcher.
    for (Vehicle* vehicle : vehicles) {
        if (!vehicle) {
            continue;
        }

        auto* target =
            new SwarmMissionStartTargetResult(
                vehicle,
                this);

        connect(
            target,
            &SwarmMissionStartTargetResult::terminalReached,
            this,
            &SwarmMissionStartTransaction::_checkComplete);

        _results.append(target);
    }

    if (_results.count() == 0) {
        _state = Completed;
    }
}


void SwarmMissionStartTransaction::start()
{
    if (_started) {
        return;
    }

    _started = true;

    if (_state == Completed) {
        emit stateChanged();
        emit completed();
        return;
    }

    // Start every target in the same event-loop turn.
    // Each target owns its own timer/state machine; none waits for another.
    for (int i = 0; i < _results.count(); ++i) {
        auto* target =
            qobject_cast<SwarmMissionStartTargetResult*>(
                _results.get(i));

        if (target) {
            target->start();
        }
    }

    _checkComplete();
}


void SwarmMissionStartTransaction::_checkComplete()
{
    if (_state == Completed) {
        return;
    }

    for (int i = 0; i < _results.count(); ++i) {
        auto* target =
            qobject_cast<SwarmMissionStartTargetResult*>(
                _results.get(i));

        if (target && !target->isTerminal()) {
            return;
        }
    }

    _state = Completed;

    qInfo()
        << "[SWARM MISSION START]"
        << "transaction completed";

    emit stateChanged();
    emit completed();
}
