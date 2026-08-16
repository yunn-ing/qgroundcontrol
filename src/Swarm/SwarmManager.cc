/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "SwarmManager.h"

#include "Command/SwarmCommandDispatcher.h"
#include "Command/SwarmCommandTransaction.h"
#include "Mission/SwarmMissionDispatcher.h"
#include "Mission/SwarmMissionTransaction.h"
#include "Mission/SwarmMissionStartTransaction.h"
#include "Health/SwarmHealthManager.h"
#include "Link/SwarmRadioManager.h"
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
    (void) qmlRegisterUncreatableType<SwarmCommandDispatcher>("QGroundControl", 1, 0, "SwarmCommandDispatcher", "Reference only");
    (void) qmlRegisterUncreatableType<SwarmCommandTransaction>("QGroundControl", 1, 0, "SwarmCommandTransaction", "Reference only");
    (void) qmlRegisterUncreatableType<SwarmMissionDispatcher>("QGroundControl", 1, 0, "SwarmMissionDispatcher", "Reference only");
    (void) qmlRegisterUncreatableType<SwarmMissionTransaction>("QGroundControl", 1, 0, "SwarmMissionTransaction", "Reference only");
    (void) qmlRegisterUncreatableType<SwarmMissionStartTransaction>("QGroundControl", 1, 0, "SwarmMissionStartTransaction", "Reference only");
}

void SwarmManager::init()
{
    if (_initialized) {
        return;
    }

    _multiVehicleManager = MultiVehicleManager::instance();
    _selectedVehicles = _multiVehicleManager->selectedVehicles();
    _commandDispatcher = new SwarmCommandDispatcher(this);
    _missionDispatcher = new SwarmMissionDispatcher(this);
    _healthManager = new SwarmHealthManager(_multiVehicleManager, this);
    _radioManager = new SwarmRadioManager(_multiVehicleManager, this);

    // Fleet size: vehicles model append/remove -> countChanged; clear -> modelReset.
    if (QmlObjectListModel* const vehicles = _multiVehicleManager->vehicles()) {
        (void) connect(vehicles, &QmlObjectListModel::countChanged, this, [this](int /*count*/) {
            _updateFleet();
        });
        (void) connect(vehicles, &QAbstractItemModel::modelReset, this, [this]() {
            _updateFleet();
        });
    }

    // Selection: selectedVehicles append/remove -> countChanged; clear -> modelReset.
    if (_selectedVehicles) {
        (void) connect(_selectedVehicles, &QmlObjectListModel::countChanged, this, [this](int /*count*/) {
            _updateSelection();
        });
        (void) connect(_selectedVehicles, &QAbstractItemModel::modelReset, this, [this]() {
            _updateSelection();
        });
    }

    _updateFleet();
    _updateSelection();

    qCDebug(SwarmManagerLog) << "SwarmManager init"
                             << "vehicles=" << vehicleCount()
                             << "selected=" << selectedCount();

    _initialized = true;
}

int SwarmManager::vehicleCount() const
{
    return (_multiVehicleManager && _multiVehicleManager->vehicles()) ? _multiVehicleManager->vehicles()->count() : 0;
}

int SwarmManager::selectedCount() const
{
    return _selectedVehicles ? _selectedVehicles->count() : 0;
}

bool SwarmManager::allSelected() const
{
    const int count = vehicleCount();
    return count > 0 && selectedCount() == count;
}

QVariantList SwarmManager::selectedSysIds() const
{
    QVariantList ids;
    if (_selectedVehicles) {
        const int count = _selectedVehicles->count();
        ids.reserve(count);
        for (int i = 0; i < count; i++) {
            if (Vehicle* const vehicle = qobject_cast<Vehicle*>(_selectedVehicles->get(i))) {
                ids.append(vehicle->id());
            }
        }
    }
    return ids;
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

void SwarmManager::_updateFleet()
{
    emit fleetChanged();
}

void SwarmManager::_updateSelection()
{
    emit selectionChanged();
}
