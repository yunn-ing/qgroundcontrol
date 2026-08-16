/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "SwarmMissionTransaction.h"

#include "MissionController.h"
#include "MissionManager.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"

QGC_LOGGING_CATEGORY(SwarmMissionTransactionLog, "qgc.swarm.mission.transaction")

SwarmMissionTargetResult::SwarmMissionTargetResult(Vehicle* vehicle, SwarmMissionTransaction* transaction)
    : QObject(transaction)
    , _vehicle(vehicle)
    , _transaction(transaction)
    , _vehicleId(vehicle ? vehicle->id() : 0)
{
}

QString SwarmMissionTargetResult::stateName() const
{
    switch (_state) {
    case Pending:     return QStringLiteral("PENDING");
    case Uploading:   return QStringLiteral("UPLOADING");
    case Succeeded:   return QStringLiteral("SUCCESS");
    case Failed:      return QStringLiteral("FAILED");
    case TimedOut:    return QStringLiteral("TIMEOUT");
    case Unavailable: return QStringLiteral("UNAVAILABLE");
    }
    return QStringLiteral("UNKNOWN");
}

bool SwarmMissionTargetResult::isTerminal() const
{
    switch (_state) {
    case Succeeded:
    case Failed:
    case TimedOut:
    case Unavailable:
        return true;
    default:
        return false;
    }
}

void SwarmMissionTargetResult::_setState(State state)
{
    if (_state == state) {
        return;
    }
    _state = state;
    emit stateChanged();
}

void SwarmMissionTargetResult::_markUploading()
{
    if (_state != Pending) {
        return;
    }
    _setState(Uploading);
}

void SwarmMissionTargetResult::markUnavailable()
{
    if (isTerminal()) {
        return;
    }
    _setState(Unavailable);
    _transaction->_targetReachedTerminalState();
}

void SwarmMissionTargetResult::captureError(int errorCode)
{
    _errorCode = errorCode;
}

void SwarmMissionTargetResult::onSendComplete(bool error)
{
    if (isTerminal()) {
        return;
    }

    State newState;
    if (!error) {
        newState = Succeeded;
    } else if (_errorCode == PlanManager::AckTimeoutError ||
               _errorCode == PlanManager::MaxRetryExceeded) {
        newState = TimedOut;
    } else {
        newState = Failed;
    }

    _setState(newState);
    _transaction->_targetReachedTerminalState();
}

SwarmMissionTransaction::SwarmMissionTransaction(const QList<Vehicle*>& targets, QmlObjectListModel* visualItems, QObject* parent)
    : QObject(parent)
    , _visualItems(visualItems)
{
    _results = new QmlObjectListModel(this);

    for (Vehicle* vehicle : targets) {
        auto* result = new SwarmMissionTargetResult(vehicle, this);
        _targets.append(result);
        _results->append(result);

        if (vehicle) {
            (void) connect(vehicle, &QObject::destroyed, result, [result]() {
                result->markUnavailable();
            });
        }
    }
}

SwarmMissionTransaction::~SwarmMissionTransaction() = default;

void SwarmMissionTransaction::start()
{
    for (SwarmMissionTargetResult* target : _targets) {
        Vehicle* vehicle = target->vehicle();
        if (!vehicle) {
            target->markUnavailable();
            continue;
        }

        MissionManager* manager = vehicle->missionManager();
        if (!manager) {
            target->markUnavailable();
            continue;
        }

        // Connect before sending so a fast ACK is not missed.
        (void) connect(manager, &PlanManager::error, target, [target](int errorCode, const QString& /*errorMsg*/) {
            target->captureError(errorCode);
        });
        (void) connect(manager, &PlanManager::sendComplete, target, [target](bool error) {
            target->onSendComplete(error);
        });

        MissionController::sendItemsToVehicle(vehicle, _visualItems);

        target->_markUploading();
    }

    _checkCompletion();
}

void SwarmMissionTransaction::_targetReachedTerminalState()
{
    ++_terminalCount;
    _checkCompletion();
}

void SwarmMissionTransaction::_checkCompletion()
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
