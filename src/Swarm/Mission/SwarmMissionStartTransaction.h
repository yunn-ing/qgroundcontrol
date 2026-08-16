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
#include <QList>
#include <QPointer>
#include <QTimer>

#include "QmlObjectListModel.h"

class Vehicle;


class SwarmMissionStartTargetResult : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString stateText READ stateText NOTIFY stateChanged)

public:
    enum State {
        Pending = 0,
        SettingMissionMode,
        Arming,

        Succeeded,
        Rejected,
        TimedOut,
        Failed,
        Unavailable,
    };
    Q_ENUM(State)

    explicit SwarmMissionStartTargetResult(
        Vehicle* vehicle,
        QObject* parent = nullptr);

    int vehicleId() const
    {
        return _vehicleId;
    }

    State state() const
    {
        return _state;
    }

    QString stateText() const;

    bool isTerminal() const;

    void start();

signals:
    void stateChanged();
    void terminalReached();

private:
    void _setState(State state);
    void _finish(State state);

    void _startMissionModePhase();
    void _sendMissionModeAttempt();
    void _missionModeConfirmed();

    void _startArmPhase();
    void _armedConfirmed();

    void _checkVehicleState();

    void _onModeAttemptTimeout();
    void _onArmTimeout();
    void _onGlobalTimeout();

    void _onFlightModeChanged(const QString& flightMode);
    void _onArmedChanged(bool armed);

    void _onMavCommandResult(
        int vehicleId,
        int targetComponent,
        int command,
        int ackResult,
        int failureCode);

private:
    QPointer<Vehicle> _vehicle;

    int _vehicleId = 0;
    State _state = Pending;

    QString _missionFlightMode;

    int _modeAttemptCount = 0;

    QTimer _modeAttemptTimer;
    QTimer _armTimer;
    QTimer _globalTimer;

    // Group Start uses a more relaxed wireless-link window.
    static constexpr int kModeMaxAttempts = 3;
    static constexpr int kModeAttemptTimeoutMs = 2000;
    static constexpr int kArmTimeoutMs = 3000;

    // Business-level final hard fallback; not part of MAVLink retry.
    static constexpr int kGlobalTimeoutMs = 30000;
};


class SwarmMissionStartTransaction : public QObject
{
    Q_OBJECT

    Q_PROPERTY(
        TransactionState state
        READ state
        NOTIFY stateChanged)

    Q_PROPERTY(
        QmlObjectListModel* results
        READ results
        CONSTANT)

public:
    enum TransactionState {
        Running = 0,
        Completed,
    };
    Q_ENUM(TransactionState)

    explicit SwarmMissionStartTransaction(
        const QList<Vehicle*>& vehicles,
        QObject* parent = nullptr);

    TransactionState state() const
    {
        return _state;
    }

    bool isCompleted() const
    {
        return _state == Completed;
    }

    QmlObjectListModel* results()
    {
        return &_results;
    }

    void start();

signals:
    void stateChanged();
    void completed();

private:
    void _checkComplete();

private:
    QmlObjectListModel _results;

    TransactionState _state = Running;

    bool _started = false;
};
