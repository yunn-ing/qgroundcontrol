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
#include "SwarmMissionStartTransaction.h"

class MissionController;

Q_DECLARE_LOGGING_CATEGORY(SwarmMissionDispatcherLog)

/// Entry point for group mission upload and start.
///
/// Each operation captures an immutable snapshot of selectedVehicles at click
/// time and runs a single transaction. Upload and Start are mutually exclusive
/// (busy covers both).
class SwarmMissionDispatcher : public QObject
{
    Q_OBJECT

    Q_MOC_INCLUDE("SwarmMissionTransaction.h")
    Q_MOC_INCLUDE("SwarmMissionStartTransaction.h")
    Q_MOC_INCLUDE("MissionController.h")

    Q_PROPERTY(bool                      busy              READ busy              NOTIFY busyChanged)
    Q_PROPERTY(SwarmMissionTransaction*  currentTransaction READ currentTransaction NOTIFY currentTransactionChanged)
    Q_PROPERTY(SwarmMissionStartTransaction* currentStartTransaction READ currentStartTransaction NOTIFY currentStartTransactionChanged)

public:
    explicit SwarmMissionDispatcher(QObject* parent = nullptr);
    ~SwarmMissionDispatcher() override;

    bool                      busy() const;
    SwarmMissionTransaction*  currentTransaction() const { return _currentTransaction; }
    SwarmMissionStartTransaction* currentStartTransaction() const { return _currentStartTransaction; }

    Q_INVOKABLE void uploadToSelected(MissionController* missionController);
    Q_INVOKABLE void startSelected();

signals:
    void busyChanged();
    void currentTransactionChanged();
    void currentStartTransactionChanged();

private:
    void _start(MissionController* missionController);
    void _onTransactionCompleted();

    QPointer<SwarmMissionTransaction>      _currentTransaction;
    QPointer<SwarmMissionStartTransaction> _currentStartTransaction;
};
