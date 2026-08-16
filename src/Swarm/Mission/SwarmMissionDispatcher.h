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

#include "SwarmMissionTransaction.h"

class MissionController;

Q_DECLARE_LOGGING_CATEGORY(SwarmMissionDispatcherLog)

/// Entry point for group mission upload (A10 first version: UPLOAD TO SELECTED).
///
/// Captures an immutable snapshot of MultiVehicleManager::selectedVehicles at
/// click time, then hands the same planned mission to a single
/// SwarmMissionTransaction. Only one transaction is allowed at a time.
class SwarmMissionDispatcher : public QObject
{
    Q_OBJECT

    Q_MOC_INCLUDE("SwarmMissionTransaction.h")
    Q_MOC_INCLUDE("MissionController.h")

    Q_PROPERTY(bool                    busy              READ busy              NOTIFY busyChanged)
    Q_PROPERTY(SwarmMissionTransaction* currentTransaction READ currentTransaction NOTIFY currentTransactionChanged)

public:
    explicit SwarmMissionDispatcher(QObject* parent = nullptr);
    ~SwarmMissionDispatcher() override;

    bool                    busy() const;
    SwarmMissionTransaction* currentTransaction() const { return _currentTransaction; }

    Q_INVOKABLE void uploadToSelected(MissionController* missionController);

signals:
    void busyChanged();
    void currentTransactionChanged();

private:
    void _start(MissionController* missionController);
    void _onTransactionCompleted();

    QPointer<SwarmMissionTransaction> _currentTransaction;
};
