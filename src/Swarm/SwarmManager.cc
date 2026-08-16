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

#include <QtCore/QAbstractItemModel>
#include <QtCore/qapplicationstatic.h>
#include <QtQml/qqml.h>

QGC_LOGGING_CATEGORY(SwarmManagerLog, "qgc.swarm.swarmmanager")

Q_APPLICATION_STATIC(SwarmManager, _swarmManagerInstance);

SwarmManager::SwarmManager(QObject* parent)
    : QObject(parent)
{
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
            _updateSelection();
        });
        // QmlObjectListModel::clear() (deselectAllVehicles) emits modelReset, not
        // countChanged, so selectedCount must refresh on both.
        (void) connect(_selectedVehicles, &QAbstractItemModel::modelReset, this, [this]() {
            _updateSelection();
        });
    }

    _updateSelection();

    qCDebug(SwarmManagerLog) << "SwarmManager init"
                             << "vehicles=" << _multiVehicleManager->vehicles()->count()
                             << "selected=" << (_selectedVehicles ? _selectedVehicles->count() : 0);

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

void SwarmManager::_vehicleAdded(Vehicle* vehicle)
{
    Q_UNUSED(vehicle);
}

void SwarmManager::_vehicleRemoved(Vehicle* vehicle)
{
    Q_UNUSED(vehicle);
}

void SwarmManager::_activeVehicleChanged(Vehicle* vehicle)
{
    qCDebug(SwarmManagerLog) << "active vehicle changed" << (vehicle ? vehicle->id() : -1);
}

void SwarmManager::_updateSelection()
{
    emit selectedCountChanged();
}
