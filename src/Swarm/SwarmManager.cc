/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "SwarmManager.h"

#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

#include <QtCore/qapplicationstatic.h>
#include <QtQml/qqml.h>

#include <functional>

QGC_LOGGING_CATEGORY(SwarmManagerLog, "qgc.swarm.swarmmanager")

Q_APPLICATION_STATIC(SwarmManager, _swarmManagerInstance);

SwarmManager::SwarmManager(QObject* parent)
    : QObject(parent)
    , _ackTimeoutTimer(this)
{
    _ackTimeoutTimer.setSingleShot(true);
    (void) connect(&_ackTimeoutTimer, &QTimer::timeout, this, &SwarmManager::_ackTimeout);
}

SwarmManager::~SwarmManager() = default;

SwarmManager* SwarmManager::instance()
{
    return _swarmManagerInstance();
}

void SwarmManager::registerQmlTypes()
{
    (void) qmlRegisterUncreatableType<SwarmManager>("QGroundControl", 1, 0, "SwarmManager", "Reference only");
}

void SwarmManager::init()
{
    if (_initialized) {
        return;
    }

    _multiVehicleManager = MultiVehicleManager::instance();
    _selectedVehicles = _multiVehicleManager->selectedVehicles();

    (void) connect(_multiVehicleManager, &MultiVehicleManager::vehicleAdded,        this, &SwarmManager::_vehicleAdded);
    (void) connect(_multiVehicleManager, &MultiVehicleManager::vehicleRemoved,      this, &SwarmManager::_vehicleRemoved);
    (void) connect(_multiVehicleManager, &MultiVehicleManager::activeVehicleChanged, this, &SwarmManager::_activeVehicleChanged);

    if (_selectedVehicles) {
        (void) connect(_selectedVehicles, &QmlObjectListModel::countChanged, this, [this](int /*count*/) {
            emit selectedCountChanged();
        });
    }

    // Surface the current state at init time (A01 audit step 2: read vehicles/selectedVehicles/activeVehicle).
    qCDebug(SwarmManagerLog) << "SwarmManager init"
                             << "vehicles=" << _multiVehicleManager->vehicles()->count()
                             << "selected=" << (_selectedVehicles ? _selectedVehicles->count() : 0)
                             << "active=" << (_multiVehicleManager->activeVehicle() ? _multiVehicleManager->activeVehicle()->id() : -1);

    _initialized = true;
}

int SwarmManager::selectedCount() const
{
    return _selectedVehicles ? _selectedVehicles->count() : 0;
}

void SwarmManager::selectAll()
{
    if (!_multiVehicleManager) {
        return;
    }

    QmlObjectListModel* const vehicles = _multiVehicleManager->vehicles();
    for (int i = 0; i < vehicles->count(); i++) {
        if (Vehicle* const vehicle = qobject_cast<Vehicle*>(vehicles->get(i))) {
            _multiVehicleManager->selectVehicle(vehicle->id());
        }
    }
}

void SwarmManager::clearSelection()
{
    if (_multiVehicleManager) {
        _multiVehicleManager->deselectAllVehicles();
    }
}

void SwarmManager::armSelected()
{
    _runArmCommand(true);
}

void SwarmManager::disarmSelected()
{
    _runArmCommand(false);
}

void SwarmManager::pauseSelected()
{
    _runSimpleCommand([](Vehicle* vehicle) { vehicle->pauseVehicle(); });
}

void SwarmManager::rtlSelected()
{
    _runSimpleCommand([](Vehicle* vehicle) { vehicle->guidedModeRTL(false /* smartRTL */); });
}

void SwarmManager::landSelected()
{
    _runSimpleCommand([](Vehicle* vehicle) { vehicle->guidedModeLand(); });
}

int SwarmManager::execState(int vehicleId) const
{
    return static_cast<int>(_vehicleExecState.value(vehicleId, ExecIdle));
}

void SwarmManager::_runArmCommand(bool arm)
{
    if (!_selectedVehicles) {
        return;
    }

    const int selectedCount = _selectedVehicles->count();
    for (int i = 0; i < selectedCount; i++) {
        Vehicle* const vehicle = qobject_cast<Vehicle*>(_selectedVehicles->get(i));
        if (!vehicle) {
            continue;
        }

        const int vehicleId = vehicle->id();
        _pendingArmState.insert(vehicleId, arm);
        _setVehicleExecState(vehicleId, ExecSent);
        vehicle->setArmed(arm, true /* showError */);
    }

    if (selectedCount > 0) {
        _ackTimeoutTimer.start(kAckTimeoutMs);
    }
}

void SwarmManager::_runSimpleCommand(const std::function<void(Vehicle*)>& command)
{
    if (!_selectedVehicles) {
        return;
    }

    const int selectedCount = _selectedVehicles->count();
    for (int i = 0; i < selectedCount; i++) {
        Vehicle* const vehicle = qobject_cast<Vehicle*>(_selectedVehicles->get(i));
        if (!vehicle) {
            continue;
        }

        _setVehicleExecState(vehicle->id(), ExecSent);
        command(vehicle);
    }

    if (selectedCount > 0) {
        _ackTimeoutTimer.start(kAckTimeoutMs);
    }
}

void SwarmManager::_vehicleAdded(Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    const int vehicleId = vehicle->id();

    // Confirm arm/disarm via the vehicle's armedChanged signal so arm/disarm state
    // transitions Sent -> Success on real telemetry feedback rather than a blind timer.
    (void) connect(vehicle, &Vehicle::armedChanged, this, [this, vehicleId](bool armed) {
        const auto it = _pendingArmState.find(vehicleId);
        if (it == _pendingArmState.end()) {
            return;
        }

        if (armed == it.value()) {
            _pendingArmState.remove(vehicleId);
            _setVehicleExecState(vehicleId, ExecSuccess);
        }
    });
}

void SwarmManager::_vehicleRemoved(Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    const int vehicleId = vehicle->id();
    _pendingArmState.remove(vehicleId);
    _vehicleExecState.remove(vehicleId);
}

void SwarmManager::_activeVehicleChanged(Vehicle* vehicle)
{
    qCDebug(SwarmManagerLog) << "active vehicle changed" << (vehicle ? vehicle->id() : -1);
}

void SwarmManager::_setVehicleExecState(int vehicleId, ExecState state)
{
    const ExecState previous = _vehicleExecState.value(vehicleId, ExecIdle);
    if (previous == state) {
        return;
    }

    _vehicleExecState.insert(vehicleId, state);
    emit vehicleExecStateChanged(vehicleId, static_cast<int>(state));
}

void SwarmManager::_ackTimeout()
{
    const QList<int> pendingIds = _vehicleExecState.keys(ExecSent);
    for (int vehicleId : pendingIds) {
        _setVehicleExecState(vehicleId, ExecAckTimeout);
    }

    // Any arm/disarm confirmation which never matched the target is stale.
    _pendingArmState.clear();
}
