/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "SwarmHealthManager.h"

#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"

#include <QtCore/qapplicationstatic.h>
#include <QtQml/qqml.h>

QGC_LOGGING_CATEGORY(SwarmHealthManagerLog, "qgc.swarm.health")

Q_APPLICATION_STATIC(SwarmHealthManager, _swarmHealthManagerInstance);

SwarmVehicleHealth::SwarmVehicleHealth(Vehicle* vehicle, QObject* parent)
    : QObject(parent)
    , _vehicleId(vehicle ? vehicle->id() : 0)
    , _online(vehicle ? !vehicle->isOfflineEditingVehicle() : false)
    , _alive(vehicle ? !vehicle->vehicleLinkManager()->communicationLost() : false)
    , _controllable(_online && _alive)
{
    if (vehicle) {
        (void) connect(vehicle->vehicleLinkManager(), &VehicleLinkManager::communicationLostChanged, this, [this](bool communicationLost) {
            setAlive(!communicationLost);
        });
    }
}

void SwarmVehicleHealth::setOnline(bool online)
{
    if (_online == online) {
        return;
    }

    _online = online;
    emit onlineChanged();
    _recomputeControllable();
}

void SwarmVehicleHealth::setAlive(bool alive)
{
    if (_alive == alive) {
        return;
    }

    _alive = alive;
    emit aliveChanged();
    _recomputeControllable();
}

void SwarmVehicleHealth::_recomputeControllable()
{
    const bool controllable = _online && _alive;
    if (_controllable != controllable) {
        _controllable = controllable;
        emit controllableChanged();
    }
}

SwarmHealthManager::SwarmHealthManager(QObject* parent)
    : QObject(parent)
    , _vehicles(new QmlObjectListModel(this))
{
}

SwarmHealthManager::~SwarmHealthManager() = default;

SwarmHealthManager* SwarmHealthManager::instance()
{
    return _swarmHealthManagerInstance();
}

void SwarmHealthManager::registerQmlTypes()
{
    (void) qmlRegisterUncreatableType<SwarmVehicleHealth>("QGroundControl", 1, 0, "SwarmVehicleHealth", "Reference only");
    (void) qmlRegisterUncreatableType<SwarmHealthManager>("QGroundControl", 1, 0, "SwarmHealthManager", "Reference only");
}

void SwarmHealthManager::init()
{
    if (_initialized) {
        return;
    }

    _multiVehicleManager = MultiVehicleManager::instance();
    (void) connect(_multiVehicleManager, &MultiVehicleManager::vehicleAdded,   this, &SwarmHealthManager::_vehicleAdded);
    (void) connect(_multiVehicleManager, &MultiVehicleManager::vehicleRemoved, this, &SwarmHealthManager::_vehicleRemoved);

    // Seed any vehicles which connected before this manager was initialized.
    if (QmlObjectListModel* const vehicles = _multiVehicleManager->vehicles()) {
        for (int i = 0; i < vehicles->count(); i++) {
            if (Vehicle* const vehicle = qobject_cast<Vehicle*>(vehicles->get(i))) {
                _vehicleAdded(vehicle);
            }
        }
    }

    qCDebug(SwarmHealthManagerLog) << "SwarmHealthManager init vehicles=" << _vehicles->count();

    _initialized = true;
}

SwarmVehicleHealth* SwarmHealthManager::healthForVehicle(int vehicleId) const
{
    return _healthForVehicle(vehicleId);
}

bool SwarmHealthManager::isAlive(int vehicleId) const
{
    const SwarmVehicleHealth* const health = _healthForVehicle(vehicleId);
    return health && health->alive();
}

bool SwarmHealthManager::isOnline(int vehicleId) const
{
    const SwarmVehicleHealth* const health = _healthForVehicle(vehicleId);
    return health && health->online();
}

bool SwarmHealthManager::isControllable(int vehicleId) const
{
    const SwarmVehicleHealth* const health = _healthForVehicle(vehicleId);
    return health && health->controllable();
}

void SwarmHealthManager::_vehicleAdded(Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    if (_healthForVehicle(vehicle->id())) {
        return;
    }

    (void) _createHealthItem(vehicle);
}

void SwarmHealthManager::_vehicleRemoved(Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    SwarmVehicleHealth* const item = _healthForVehicle(vehicle->id());
    if (!item) {
        return;
    }

    _vehicles->removeOne(item);
    item->deleteLater();
}

SwarmVehicleHealth* SwarmHealthManager::_healthForVehicle(int vehicleId) const
{
    if (!_vehicles) {
        return nullptr;
    }

    for (QObject* object : *_vehicles->objectList()) {
        auto* item = qobject_cast<SwarmVehicleHealth*>(object);
        if (item && (item->vehicleId() == vehicleId)) {
            return item;
        }
    }

    return nullptr;
}

SwarmVehicleHealth* SwarmHealthManager::_createHealthItem(Vehicle* vehicle)
{
    SwarmVehicleHealth* const item = new SwarmVehicleHealth(vehicle, _vehicles);
    _vehicles->append(item);

    const int vehicleId = item->vehicleId();
    (void) connect(item, &SwarmVehicleHealth::aliveChanged,        this, [this, vehicleId]() { emit vehicleHealthChanged(vehicleId); });
    (void) connect(item, &SwarmVehicleHealth::onlineChanged,       this, [this, vehicleId]() { emit vehicleHealthChanged(vehicleId); });
    (void) connect(item, &SwarmVehicleHealth::controllableChanged, this, [this, vehicleId]() { emit vehicleHealthChanged(vehicleId); });

    return item;
}
