/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#pragma once

#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QPointer>

#include "SwarmCommandTransaction.h"

Q_DECLARE_LOGGING_CATEGORY(SwarmCommandDispatcherLog)

/// Entry point for group commands (A09.1: GROUP ARM / GROUP DISARM).
///
/// Captures an immutable snapshot of MultiVehicleManager::selectedVehicles at
/// click time, then hands execution to a single SwarmCommandTransaction. Only
/// one transaction is allowed at a time: a new group command is rejected while
/// the current transaction is still running.
class SwarmCommandDispatcher : public QObject
{
    Q_OBJECT

    Q_MOC_INCLUDE("SwarmCommandTransaction.h")

    Q_PROPERTY(bool                     busy              READ busy              NOTIFY busyChanged)
    Q_PROPERTY(SwarmCommandTransaction* currentTransaction READ currentTransaction NOTIFY currentTransactionChanged)

public:
    explicit SwarmCommandDispatcher(QObject* parent = nullptr);
    ~SwarmCommandDispatcher() override;

    bool                     busy() const;
    SwarmCommandTransaction* currentTransaction() const { return _currentTransaction; }

    Q_INVOKABLE void groupArm();
    Q_INVOKABLE void groupDisarm();
    Q_INVOKABLE void groupRTL();
    Q_INVOKABLE void groupLand();
    Q_INVOKABLE void groupHold();

signals:
    void busyChanged();
    void currentTransactionChanged();

private:
    void _start(SwarmCommandTransaction::Action action);
    void _onTransactionCompleted();

    QPointer<SwarmCommandTransaction> _currentTransaction;
};
