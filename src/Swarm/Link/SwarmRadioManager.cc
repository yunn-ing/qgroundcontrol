/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "SwarmRadioManager.h"

#include "SwarmRadioEndpoint.h"

#include "MultiVehicleManager.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"

#include <QHash>
#include <QList>


SwarmRadioManager::SwarmRadioManager(
    MultiVehicleManager* multiVehicleManager,
    QObject* parent)
    : QObject(parent)
    , _multiVehicleManager(multiVehicleManager)
    , _radios(this)
{
    //
    // A12 V1 contract:
    //
    // RADIO-1 <-> SYSID 1
    // RADIO-2 <-> SYSID 2
    // RADIO-3 <-> SYSID 3
    // RADIO-4 <-> SYSID 4
    //
    for (int i = 1; i <= 4; ++i) {
        _radios.append(
            new SwarmRadioEndpoint(
                i,
                this));
    }

    if (!_multiVehicleManager) {
        return;
    }

    connect(
        _multiVehicleManager.data(),
        &MultiVehicleManager::vehicleAdded,
        this,
        [this](Vehicle* vehicle) {
            _wireVehicle(vehicle);
            _refresh();
        });

    connect(
        _multiVehicleManager.data(),
        &MultiVehicleManager::vehicleRemoved,
        this,
        [this](Vehicle*) {
            _refresh();
        });

    QmlObjectListModel* vehicles =
        _multiVehicleManager->vehicles();

    if (vehicles) {
        for (int i = 0;
             i < vehicles->count();
             ++i) {

            Vehicle* vehicle =
                qobject_cast<Vehicle*>(
                    vehicles->get(i));

            if (vehicle) {
                _wireVehicle(vehicle);
            }
        }
    }

    _refresh();
}


void SwarmRadioManager::_wireVehicle(
    Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    VehicleLinkManager* linkManager =
        vehicle->vehicleLinkManager();

    if (!linkManager) {
        return;
    }

    //
    // We only consume semantic Vehicle link information.
    //
    // No SerialLink / LinkManager / MAVLinkProtocol access here.
    //
    connect(
        linkManager,
        &VehicleLinkManager::primaryLinkChanged,
        this,
        &SwarmRadioManager::_refresh,
        Qt::UniqueConnection);

    connect(
        linkManager,
        &VehicleLinkManager::communicationLostChanged,
        this,
        &SwarmRadioManager::_refresh,
        Qt::UniqueConnection);

    connect(
        linkManager,
        &VehicleLinkManager::linkNamesChanged,
        this,
        &SwarmRadioManager::_refresh,
        Qt::UniqueConnection);

    connect(
        vehicle,
        &QObject::destroyed,
        this,
        &SwarmRadioManager::_refresh,
        Qt::UniqueConnection);
}


SwarmRadioEndpoint*
SwarmRadioManager::_radio(
    int index)
{
    for (int i = 0;
         i < _radios.count();
         ++i) {

        auto* endpoint =
            qobject_cast<SwarmRadioEndpoint*>(
                _radios.get(i));

        if (endpoint &&
            endpoint->index() == index) {

            return endpoint;
        }
    }

    return nullptr;
}


QObject*
SwarmRadioManager::radio(
    int index)
{
    return _radio(index);
}


bool SwarmRadioManager::allMappingsValid()
{
    for (int i = 1; i <= 4; ++i) {
        SwarmRadioEndpoint* endpoint =
            _radio(i);

        if (!endpoint ||
            endpoint->mappingState() !=
                SwarmRadioEndpoint::Match ||
            endpoint->communicationLost()) {

            return false;
        }
    }

    return true;
}


void SwarmRadioManager::_refresh()
{
    if (!_multiVehicleManager) {
        return;
    }

    //
    // key:
    //   QGC LinkConfiguration logical name
    //
    // value:
    //   all Vehicles currently known to be using that link
    //
    QHash<QString, QList<Vehicle*>>
        vehiclesByLink;

    QmlObjectListModel* vehicles =
        _multiVehicleManager->vehicles();

    if (vehicles) {
        for (int i = 0;
             i < vehicles->count();
             ++i) {

            Vehicle* vehicle =
                qobject_cast<Vehicle*>(
                    vehicles->get(i));

            if (!vehicle) {
                continue;
            }

            VehicleLinkManager* vehicleLinks =
                vehicle->vehicleLinkManager();

            if (!vehicleLinks) {
                continue;
            }

            const QString primaryLinkName =
                vehicleLinks
                    ->primaryLinkName()
                    .trimmed();

            if (primaryLinkName.isEmpty()) {
                continue;
            }

            vehiclesByLink[
                primaryLinkName]
                .append(vehicle);
        }
    }

    for (int radioIndex = 1;
         radioIndex <= 4;
         ++radioIndex) {

        SwarmRadioEndpoint* endpoint =
            _radio(radioIndex);

        if (!endpoint) {
            continue;
        }

        const QString logicalName =
            endpoint->logicalName();

        const QList<Vehicle*> list =
            vehiclesByLink.value(
                logicalName);

        if (list.isEmpty()) {
            endpoint->updateObservation(
                0,
                QString(),
                false,
                0);

            continue;
        }

        //
        // More than one MAVLink system arriving on a point-to-point
        // RADIO-n link is considered invalid for A12 V1.
        //
        if (list.count() > 1) {
            endpoint->updateObservation(
                0,
                logicalName,
                false,
                list.count());

            continue;
        }

        Vehicle* vehicle =
            list.first();

        VehicleLinkManager* vehicleLinks =
            vehicle->vehicleLinkManager();

        endpoint->updateObservation(
            vehicle->id(),
            logicalName,
            vehicleLinks
                ? vehicleLinks
                      ->communicationLost()
                : true,
            1);
    }

    emit statusChanged();
}
