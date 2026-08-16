/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "SwarmCommandDispatcher.h"

#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "SwarmCommandTransaction.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(SwarmCommandDispatcherLog, "qgc.swarm.command.dispatcher")

SwarmCommandDispatcher::SwarmCommandDispatcher(QObject* parent)
    : QObject(parent)
{
}

SwarmCommandDispatcher::~SwarmCommandDispatcher() = default;

bool SwarmCommandDispatcher::busy() const
{
    return _currentTransaction && !_currentTransaction->isCompleted();
}

void SwarmCommandDispatcher::groupArm()
{
    _start(SwarmCommandTransaction::Action::Arm);
}

void SwarmCommandDispatcher::groupDisarm()
{
    _start(SwarmCommandTransaction::Action::Disarm);
}

void SwarmCommandDispatcher::groupRTL()
{
    _start(SwarmCommandTransaction::Action::RTL);
}

void SwarmCommandDispatcher::groupLand()
{
    _start(SwarmCommandTransaction::Action::Land);
}

void SwarmCommandDispatcher::groupHold()
{
    _start(SwarmCommandTransaction::Action::Hold);
}

void SwarmCommandDispatcher::_start(SwarmCommandTransaction::Action action)
{
    if (busy()) {
        qCWarning(SwarmCommandDispatcherLog) << "Rejecting group command: a transaction is already running";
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

    auto* transaction = new SwarmCommandTransaction(snapshot, action, this);
    _currentTransaction = transaction;

    (void) connect(transaction, &SwarmCommandTransaction::completed, this, &SwarmCommandDispatcher::_onTransactionCompleted);

    emit currentTransactionChanged();
    emit busyChanged();

    transaction->start();
}

void SwarmCommandDispatcher::_onTransactionCompleted()
{
    emit busyChanged();
}
