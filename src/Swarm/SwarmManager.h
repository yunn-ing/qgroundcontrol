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
#include <QtCore/QVariant>

class MultiVehicleManager;
class QmlObjectListModel;
class SwarmCommandDispatcher;
class SwarmMissionDispatcher;
class SwarmHealthManager;
class SwarmRadioManager;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(SwarmManagerLog)

/// Cluster business center over MultiVehicleManager (A08 framework only).
///
/// It delegates to MultiVehicleManager's real models (vehicles /
/// selectedVehicles) and exposes a small reactive surface for QML. It does NOT
/// keep a second selection list, and it does NOT send any MAVLink command —
/// group command orchestration, health aggregation and per-vehicle execution
/// state belong to later stages (A09/A11).
class SwarmManager : public QObject
{
    Q_OBJECT

    Q_MOC_INCLUDE("QmlObjectListModel.h")
    Q_MOC_INCLUDE("MultiVehicleManager.h")
    Q_MOC_INCLUDE("Vehicle.h")
    Q_MOC_INCLUDE("SwarmCommandDispatcher.h")
    Q_MOC_INCLUDE("SwarmMissionDispatcher.h")
    Q_MOC_INCLUDE("Health/SwarmHealthManager.h")
    Q_MOC_INCLUDE("Link/SwarmRadioManager.h")

    Q_PROPERTY(QmlObjectListModel*     selectedVehicles  READ selectedVehicles  CONSTANT)
    Q_PROPERTY(SwarmCommandDispatcher* commandDispatcher READ commandDispatcher CONSTANT)
    Q_PROPERTY(SwarmMissionDispatcher* missionDispatcher READ missionDispatcher CONSTANT)
    Q_PROPERTY(SwarmHealthManager*  healthManager    READ healthManager    CONSTANT)
    Q_PROPERTY(SwarmRadioManager*   radioManager     READ radioManager     CONSTANT)
    Q_PROPERTY(int                     vehicleCount      READ vehicleCount      NOTIFY fleetChanged)
    Q_PROPERTY(int                     selectedCount     READ selectedCount     NOTIFY selectionChanged)
    Q_PROPERTY(bool                    allSelected       READ allSelected       NOTIFY selectionChanged)
    Q_PROPERTY(QVariantList            selectedSysIds    READ selectedSysIds    NOTIFY selectionChanged)

public:
    explicit SwarmManager(QObject* parent = nullptr);
    ~SwarmManager() override;

    static SwarmManager* instance();
    static void registerQmlTypes();

    void init();

    QmlObjectListModel* selectedVehicles() const { return _selectedVehicles; }
    SwarmCommandDispatcher* commandDispatcher() const { return _commandDispatcher; }
    SwarmMissionDispatcher* missionDispatcher() const { return _missionDispatcher; }
    SwarmHealthManager*  healthManager()    const { return _healthManager; }
    SwarmRadioManager*   radioManager()     const { return _radioManager; }
    int          vehicleCount()   const;
    int          selectedCount()  const;
    bool         allSelected()    const;
    QVariantList selectedSysIds() const;

    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();

signals:
    void fleetChanged();
    void selectionChanged();

private slots:
    void _updateFleet();
    void _updateSelection();

private:
    MultiVehicleManager*     _multiVehicleManager = nullptr;
    QmlObjectListModel*      _selectedVehicles    = nullptr;
    SwarmCommandDispatcher*  _commandDispatcher   = nullptr;
    SwarmMissionDispatcher*  _missionDispatcher   = nullptr;
    SwarmHealthManager*     _healthManager      = nullptr;
    SwarmRadioManager*      _radioManager       = nullptr;
    bool _initialized = false;
};
