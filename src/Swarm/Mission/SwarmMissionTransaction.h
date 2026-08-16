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
class SwarmMissionTransaction;

Q_DECLARE_LOGGING_CATEGORY(SwarmMissionTransactionLog)

/// Per-vehicle result of a group mission upload. QML-visible via
/// SwarmMissionTransaction::results.
class SwarmMissionTargetResult : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int     vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(int     state     READ state     NOTIFY stateChanged)
    Q_PROPERTY(QString stateName READ stateName NOTIFY stateChanged)

public:
    enum State {
        Pending = 0,
        Uploading,
        Succeeded,
        Failed,
        TimedOut,
        Unavailable,
    };
    Q_ENUM(State)

    SwarmMissionTargetResult(Vehicle* vehicle, SwarmMissionTransaction* transaction);

    int     vehicleId() const { return _vehicleId; }
    int     state()     const { return _state; }
    QString stateName() const;
    bool    isTerminal() const;

    Vehicle* vehicle() const { return _vehicle; }

    // Internal (A10): public so `error`/`sendComplete` functors can reach them
    // without relying on friendship.
    void markUnavailable();
    void captureError(int errorCode);
    void onSendComplete(bool error);

signals:
    void stateChanged();

private:
    friend class SwarmMissionTransaction;

    void _markUploading();
    void _setState(State state);

    int                     _vehicleId = 0;
    QPointer<Vehicle>       _vehicle;
    SwarmMissionTransaction* _transaction = nullptr;
    State                   _state = Pending;
    int                     _errorCode = -1;   // sentinel: no specific error captured
};

/// One immutable group mission upload over a frozen target snapshot.
///
/// Reuses QGC's MissionController::sendItemsToVehicle so each target vehicle
/// uploads the same planned mission through its own MissionManager. The target
/// list is fixed at construction time and is never re-read from live selection.
class SwarmMissionTransaction : public QObject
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

    SwarmMissionTransaction(const QList<Vehicle*>& targets, QmlObjectListModel* visualItems, QObject* parent = nullptr);
    ~SwarmMissionTransaction() override;

    void start();

    QmlObjectListModel* results() const { return _results; }
    int  state() const { return _state; }
    bool isCompleted() const { return _state == Completed; }

signals:
    void stateChanged();
    void completed();

private:
    friend class SwarmMissionTargetResult;

    void _targetReachedTerminalState();
    void _checkCompletion();

    QmlObjectListModel* _results = nullptr;
    QList<SwarmMissionTargetResult*> _targets;
    QmlObjectListModel* _visualItems = nullptr;
    int  _state = Running;
    int  _terminalCount = 0;
};
