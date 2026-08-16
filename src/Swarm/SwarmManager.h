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

class MultiVehicleManager;
class QmlObjectListModel;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(SwarmManagerLog)

/// Business-object layer over MultiVehicleManager::selectedVehicles().
///
/// A08 selection surface only: select-all / clear-selection and a reactive
/// selectedCount. Group command orchestration, health aggregation and
/// per-vehicle execution state are later stages and are intentionally NOT here.
class SwarmManager : public QObject
{
    Q_OBJECT

    Q_MOC_INCLUDE("QmlObjectListModel.h")
    Q_MOC_INCLUDE("MultiVehicleManager.h")
    Q_MOC_INCLUDE("Vehicle.h")

    Q_PROPERTY(QmlObjectListModel* selectedVehicles READ selectedVehicles CONSTANT)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectedCountChanged)

public:
    explicit SwarmManager(QObject* parent = nullptr);
    ~SwarmManager() override;

    static SwarmManager* instance();
    static void registerQmlTypes();

    void init();

    QmlObjectListModel* selectedVehicles() const { return _selectedVehicles; }
    int selectedCount() const;

    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();

signals:
    void selectedCountChanged();

private slots:
    void _vehicleAdded(Vehicle* vehicle);
    void _vehicleRemoved(Vehicle* vehicle);
    void _activeVehicleChanged(Vehicle* vehicle);
    void _updateSelection();

private:
    MultiVehicleManager* _multiVehicleManager = nullptr;
    QmlObjectListModel* _selectedVehicles = nullptr;
    bool _initialized = false;
};
