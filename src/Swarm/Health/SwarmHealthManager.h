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

Q_DECLARE_LOGGING_CATEGORY(SwarmHealthManagerLog)

/// Basic per-vehicle health (A08H).
///
/// Three independent dimensions, kept deliberately simple (see D-012):
///   - online:       vehicle is present / connected (not an offline-editing vehicle).
///   - alive:        heartbeat received within the timeout (not communication lost).
///   - controllable: online && alive. This is the *basic* eligibility only; the full
///                   ControlAuthority (MANUAL/MISSION/GUIDED/OFFBOARD/FAILSAFE)
///                   classification is added in A11.
class SwarmVehicleHealth : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int   vehicleId    READ vehicleId    CONSTANT)
    Q_PROPERTY(bool  online       READ online       NOTIFY onlineChanged)
    Q_PROPERTY(bool  alive        READ alive        NOTIFY aliveChanged)
    Q_PROPERTY(bool  controllable READ controllable NOTIFY controllableChanged)

public:
    explicit SwarmVehicleHealth(Vehicle* vehicle, QObject* parent = nullptr);

    int   vehicleId()    const { return _vehicleId; }
    bool  online()       const { return _online; }
    bool  alive()        const { return _alive; }
    bool  controllable() const { return _controllable; }

    void setOnline(bool online);
    void setAlive(bool alive);

signals:
    void onlineChanged();
    void aliveChanged();
    void controllableChanged();

private:
    void _recomputeControllable();

    int  _vehicleId = 0;
    bool _online = false;
    bool _alive = false;
    bool _controllable = false;
};

/// QML-facing model of basic per-vehicle health.
///
/// Tracks MultiVehicleManager::vehicleAdded/vehicleRemoved and, for each live
/// vehicle, mirrors VehicleLinkManager::communicationLostChanged into the alive
/// flag. Exposed to QML as "QGroundControl.swarmHealthManager".
class SwarmHealthManager : public QObject
{
    Q_OBJECT

    Q_MOC_INCLUDE("QmlObjectListModel.h")
    Q_MOC_INCLUDE("MultiVehicleManager.h")
    Q_MOC_INCLUDE("Vehicle.h")

    Q_PROPERTY(QmlObjectListModel* vehicles READ vehicles CONSTANT)

public:
    explicit SwarmHealthManager(QObject* parent = nullptr);
    ~SwarmHealthManager() override;

    static SwarmHealthManager* instance();
    static void registerQmlTypes();

    void init();

    QmlObjectListModel* vehicles() { return _vehicles; }

    Q_INVOKABLE SwarmVehicleHealth* healthForVehicle(int vehicleId) const;
    Q_INVOKABLE bool isAlive(int vehicleId) const;
    Q_INVOKABLE bool isOnline(int vehicleId) const;
    Q_INVOKABLE bool isControllable(int vehicleId) const;

signals:
    void vehicleHealthChanged(int vehicleId);

private slots:
    void _vehicleAdded(Vehicle* vehicle);
    void _vehicleRemoved(Vehicle* vehicle);

private:
    SwarmVehicleHealth* _healthForVehicle(int vehicleId) const;
    SwarmVehicleHealth* _createHealthItem(Vehicle* vehicle);

    MultiVehicleManager* _multiVehicleManager = nullptr;
    QmlObjectListModel* _vehicles = nullptr;
    bool _initialized = false;
};
