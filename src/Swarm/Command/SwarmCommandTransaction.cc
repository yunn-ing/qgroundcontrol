/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "SwarmCommandTransaction.h"

#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"

#include <cmath>

QGC_LOGGING_CATEGORY(SwarmCommandTransactionLog, "qgc.swarm.command.transaction")

SwarmCommandTargetResult::SwarmCommandTargetResult(Vehicle* vehicle, SwarmCommandTransaction* transaction)
    : QObject(transaction)
    , _vehicle(vehicle)
    , _transaction(transaction)
    , _vehicleId(vehicle ? vehicle->id() : 0)
{
}

QString SwarmCommandTargetResult::stateName() const
{
    switch (_state) {
    case Pending:     return QStringLiteral("PENDING");
    case Sent:        return QStringLiteral("SENT");
    case Succeeded:   return QStringLiteral("SUCCESS");
    case Rejected:    return QStringLiteral("REJECTED");
    case TimedOut:    return QStringLiteral("TIMEOUT");
    case Failed:      return QStringLiteral("FAILED");
    case Unavailable: return QStringLiteral("UNAVAILABLE");
    }
    return QStringLiteral("UNKNOWN");
}

bool SwarmCommandTargetResult::isTerminal() const
{
    switch (_state) {
    case Succeeded:
    case Rejected:
    case TimedOut:
    case Failed:
    case Unavailable:
        return true;
    default:
        return false;
    }
}

void SwarmCommandTargetResult::_setState(State state)
{
    if (_state == state) {
        return;
    }
    _state = state;
    emit stateChanged();
}

void SwarmCommandTargetResult::_markSent()
{
    if (_state != Pending) {
        return;
    }
    _setState(Sent);
}

void SwarmCommandTargetResult::markUnavailable()
{
    if (isTerminal()) {
        return;
    }
    _setState(Unavailable);
    _transaction->_targetReachedTerminalState();
}

void SwarmCommandTargetResult::_applyResult(const mavlink_command_ack_t& ack, Vehicle::MavCmdResultFailureCode_t failureCode)
{
    if (isTerminal()) {
        return;
    }

    State newState;
    if (failureCode == Vehicle::MavCmdResultFailureNoResponseToCommand) {
        newState = TimedOut;
    } else if (failureCode == Vehicle::MavCmdResultFailureDuplicateCommand) {
        newState = Failed;
    } else {
        switch (ack.result) {
        case MAV_RESULT_ACCEPTED:
            newState = Succeeded;
            break;
        case MAV_RESULT_TEMPORARILY_REJECTED:
        case MAV_RESULT_DENIED:
        case MAV_RESULT_UNSUPPORTED:
            newState = Rejected;
            break;
        case MAV_RESULT_FAILED:
        case MAV_RESULT_CANCELLED:
        default:
            newState = Failed;
            break;
        }
    }

    _setState(newState);
    _transaction->_targetReachedTerminalState();
}

void SwarmCommandTargetResult::_ackHandler(void* resultHandlerData, int /*compId*/, const mavlink_command_ack_t& ack, Vehicle::MavCmdResultFailureCode_t failureCode)
{
    auto* self = static_cast<SwarmCommandTargetResult*>(resultHandlerData);
    self->_applyResult(ack, failureCode);
}

SwarmCommandTransaction::SwarmCommandTransaction(const QList<Vehicle*>& targets, Action action, QObject* parent)
    : QObject(parent)
    , _action(action)
{
    _results = new QmlObjectListModel(this);

    for (Vehicle* vehicle : targets) {
        auto* result = new SwarmCommandTargetResult(vehicle, this);
        _targets.append(result);
        _results->append(result);

        if (vehicle) {
            // A vehicle vanishing mid-transaction must not leave the target
            // stuck in Sent forever; resolve it to Unavailable so completion
            // can still be reached. The receiver (result) owns the connection.
            (void) connect(vehicle, &QObject::destroyed, result, [result]() {
                result->markUnavailable();
            });
        }
    }
}

SwarmCommandTransaction::~SwarmCommandTransaction() = default;

void SwarmCommandTransaction::start()
{
    for (SwarmCommandTargetResult* target : _targets) {
        Vehicle* vehicle = target->vehicle();
        if (!vehicle) {
            target->markUnavailable();
            continue;
        }

        Vehicle::MavCmdAckHandlerInfo_t ackHandlerInfo = {};
        ackHandlerInfo.resultHandler = &SwarmCommandTargetResult::_ackHandler;
        ackHandlerInfo.resultHandlerData = target;

        switch (_action) {
        case Action::Arm:
            vehicle->sendMavCommandWithHandler(
                &ackHandlerInfo,
                vehicle->defaultComponentId(),
                MAV_CMD_COMPONENT_ARM_DISARM,
                1.0f);
            break;
        case Action::Disarm:
            vehicle->sendMavCommandWithHandler(
                &ackHandlerInfo,
                vehicle->defaultComponentId(),
                MAV_CMD_COMPONENT_ARM_DISARM,
                0.0f);
            break;
        case Action::RTL:
            vehicle->sendMavCommandWithHandler(
                &ackHandlerInfo,
                vehicle->defaultComponentId(),
                MAV_CMD_NAV_RETURN_TO_LAUNCH);
            break;
        case Action::Land:
            vehicle->sendMavCommandWithHandler(
                &ackHandlerInfo,
                vehicle->defaultComponentId(),
                MAV_CMD_NAV_LAND);
            break;
        case Action::Hold:
            vehicle->sendMavCommandWithHandler(
                &ackHandlerInfo,
                vehicle->defaultComponentId(),
                MAV_CMD_DO_REPOSITION,
                -1.0f,
                MAV_DO_REPOSITION_FLAGS_CHANGE_MODE,
                0.0f,
                NAN,
                NAN,
                NAN,
                NAN);
            break;
        }

        target->_markSent();
    }

    _checkCompletion();
}

void SwarmCommandTransaction::_targetReachedTerminalState()
{
    ++_terminalCount;
    _checkCompletion();
}

void SwarmCommandTransaction::_checkCompletion()
{
    if (_state == Completed) {
        return;
    }

    if (_terminalCount >= _targets.count()) {
        _state = Completed;
        emit stateChanged();
        emit completed();
    }
}
