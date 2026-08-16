/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#pragma once

#include <QObject>
#include <QPointer>

#include "QmlObjectListModel.h"

class MultiVehicleManager;
class Vehicle;

class SwarmRadioEndpoint;


class SwarmRadioManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(
        QmlObjectListModel* radios
        READ radios
        CONSTANT)

    Q_PROPERTY(
        bool allMappingsValid
        READ allMappingsValid
        NOTIFY statusChanged)

public:
    explicit SwarmRadioManager(
        MultiVehicleManager* multiVehicleManager,
        QObject* parent = nullptr);

    QmlObjectListModel* radios()
    {
        return &_radios;
    }

    bool allMappingsValid();

    Q_INVOKABLE QObject* radio(
        int index);

signals:
    void statusChanged();

private:
    void _wireVehicle(Vehicle* vehicle);
    void _refresh();

    SwarmRadioEndpoint* _radio(
        int index);

private:
    QPointer<MultiVehicleManager>
        _multiVehicleManager;

    QmlObjectListModel _radios;
};
