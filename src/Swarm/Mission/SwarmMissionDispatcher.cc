/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "SwarmMissionDispatcher.h"

#include "MissionController.h"
#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(SwarmMissionDispatcherLog, "qgc.swarm.mission.dispatcher")

SwarmMissionDispatcher::SwarmMissionDispatcher(QObject* parent)
    : QObject(parent)
{
}

SwarmMissionDispatcher::~SwarmMissionDispatcher() = default;

bool SwarmMissionDispatcher::busy() const
{
    const bool uploadBusy =
        _currentTransaction &&
        !_currentTransaction->isCompleted();

    const bool startBusy =
        _currentStartTransaction &&
        !_currentStartTransaction->isCompleted();

    return uploadBusy || startBusy;
}

void SwarmMissionDispatcher::uploadToSelected(MissionController* missionController)
{
    _start(missionController);
}

void SwarmMissionDispatcher::startSelected()
{
    if (busy()) {
        qCWarning(SwarmMissionDispatcherLog) << "Rejecting group mission start: a transaction is already running";
        return;
    }

    QmlObjectListModel* selected = MultiVehicleManager::instance()->selectedVehicles();
    if (!selected || selected->count() == 0) {
        return;
    }

    // Immutable target snapshot: never read live selection again once captured.
    QList<Vehicle*> snapshot;
    snapshot.reserve(selected->count());
    for (int i = 0; i < selected->count(); ++i) {
        if (Vehicle* vehicle = qobject_cast<Vehicle*>(selected->get(i))) {
            snapshot.append(vehicle);
        }
    }
    if (snapshot.isEmpty()) {
        return;
    }

    if (_currentStartTransaction) {
        _currentStartTransaction->deleteLater();
    }

    auto* transaction = new SwarmMissionStartTransaction(snapshot, this);
    _currentStartTransaction = transaction;

    (void) connect(transaction, &SwarmMissionStartTransaction::completed, this, [this]() {
        emit busyChanged();
    });

    emit currentStartTransactionChanged();
    emit busyChanged();

    transaction->start();
}

void SwarmMissionDispatcher::_start(MissionController* missionController)
{
    if (busy()) {
        qCWarning(SwarmMissionDispatcherLog) << "Rejecting group mission upload: a transaction is already running";
        return;
    }

    if (!missionController || !missionController->visualItems()) {
        return;
    }

    QmlObjectListModel* selected = MultiVehicleManager::instance()->selectedVehicles();
    if (!selected || selected->count() == 0) {
        return;
    }

    // Immutable target snapshot: never read live selection again once captured.
    QList<Vehicle*> snapshot;
    snapshot.reserve(selected->count());
    for (int i = 0; i < selected->count(); ++i) {
        if (Vehicle* vehicle = qobject_cast<Vehicle*>(selected->get(i))) {
            snapshot.append(vehicle);
        }
    }
    if (snapshot.isEmpty()) {
        return;
    }

    if (_currentTransaction) {
        _currentTransaction->deleteLater();
    }

    auto* transaction = new SwarmMissionTransaction(snapshot, missionController->visualItems(), this);
    _currentTransaction = transaction;

    (void) connect(transaction, &SwarmMissionTransaction::completed, this, &SwarmMissionDispatcher::_onTransactionCompleted);

    emit currentTransactionChanged();
    emit busyChanged();

    transaction->start();
}

void SwarmMissionDispatcher::_onTransactionCompleted()
{
    emit busyChanged();
}
