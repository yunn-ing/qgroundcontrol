/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#pragma once

#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QString>

#include "Vehicle.h"

class QmlObjectListModel;
class SwarmCommandTransaction;

Q_DECLARE_LOGGING_CATEGORY(SwarmCommandTransactionLog)

/// Per-target execution result for a single vehicle inside a group command
/// transaction. QML-visible via SwarmCommandTransaction::results.
class SwarmCommandTargetResult : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int     vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(int     state     READ state     NOTIFY stateChanged)
    Q_PROPERTY(QString stateName READ stateName NOTIFY stateChanged)

public:
    enum State {
        Pending = 0,
        Sent,
        Succeeded,
        Rejected,
        TimedOut,
        Failed,
        Unavailable,
    };
    Q_ENUM(State)

    SwarmCommandTargetResult(Vehicle* vehicle, SwarmCommandTransaction* transaction);

    int     vehicleId() const { return _vehicleId; }
    int     state()     const { return _state; }
    QString stateName() const;
    bool    isTerminal() const;

    Vehicle* vehicle() const { return _vehicle; }

    // Internal (A09.1): resolves this target to Unavailable when its underlying
    // Vehicle disappears mid-transaction. Public so a `destroyed` functor can
    // reach it without relying on friendship.
    void markUnavailable();

signals:
    void stateChanged();

private:
    friend class SwarmCommandTransaction;

    static void _ackHandler(void* resultHandlerData, int compId, const mavlink_command_ack_t& ack, Vehicle::MavCmdResultFailureCode_t failureCode);

    void _markSent();
    void _applyResult(const mavlink_command_ack_t& ack, Vehicle::MavCmdResultFailureCode_t failureCode);
    void _setState(State state);

    int                     _vehicleId = 0;
    QPointer<Vehicle>       _vehicle;
    SwarmCommandTransaction* _transaction = nullptr;
    State                   _state = Pending;
};

/// One immutable group-command execution over a frozen target snapshot.
///
/// The target list is fixed at construction time from MultiVehicleManager's
/// selected vehicles; it is never re-read from live selection while running.
/// Each target owns its own Vehicle command callback so one vehicle's
/// failure/timeout never cancels the others. The transaction transitions to
/// Completed only once every target has reached a terminal state.
class SwarmCommandTransaction : public QObject
{
    Q_OBJECT

    Q_MOC_INCLUDE("QmlObjectListModel.h")

    Q_PROPERTY(QmlObjectListModel* results READ results CONSTANT)
    Q_PROPERTY(int                  state   READ state   NOTIFY stateChanged)

public:
    enum State {
        Running = 0,
        Completed,
    };
    Q_ENUM(State)

    enum class Action {
        Arm,
        Disarm,
        RTL,
        Land,
        Hold,
    };
    Q_ENUM(Action)

    SwarmCommandTransaction(const QList<Vehicle*>& targets, Action action, QObject* parent = nullptr);
    ~SwarmCommandTransaction() override;

    void start();

    QmlObjectListModel* results() const { return _results; }
    int  state() const { return _state; }
    bool isCompleted() const { return _state == Completed; }

signals:
    void stateChanged();
    void completed();

private:
    friend class SwarmCommandTargetResult;

    void _targetReachedTerminalState();
    void _checkCompletion();

    QmlObjectListModel* _results = nullptr;
    QList<SwarmCommandTargetResult*> _targets;
    Action _action;
    int  _state = Running;
    int  _terminalCount = 0;
};
