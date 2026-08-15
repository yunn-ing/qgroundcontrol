/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#pragma once

#include <QtCore/QHash>
#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QTimer>

#include <functional>

class MultiVehicleManager;
class QmlObjectListModel;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(SwarmManagerLog)

/// Business-object layer over MultiVehicleManager::selectedVehicles().
///
/// Turns the raw selected-vehicle list into a swarm-level command surface
/// (arm/disarm/pause/RTL/land all selected vehicles) and keeps an independent
/// execution state per vehicle so commands are never fire-and-forget.
///
/// This is the V1 surface only: it reuses the existing Vehicle command API and
/// intentionally does NOT implement Leader/Follower orchestration (V2) or any
/// RF / frequency-band awareness.
class SwarmManager : public QObject
{
    Q_OBJECT

    Q_MOC_INCLUDE("QmlObjectListModel.h")
    Q_MOC_INCLUDE("MultiVehicleManager.h")
    Q_MOC_INCLUDE("Vehicle.h")

    Q_PROPERTY(QmlObjectListModel* selectedVehicles READ selectedVehicles CONSTANT)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectedCountChanged)

public:
    /// Per-vehicle execution state of the last swarm group command.
    enum ExecState {
        ExecIdle = 0,   ///< No group command in flight for this vehicle.
        ExecSent,       ///< Command issued, awaiting ACK/confirmation.
        ExecSuccess,    ///< Command acknowledged/succeeded.
        ExecAckTimeout, ///< No ACK received within the timeout window.
        ExecError,      ///< Command failed.
    };
    Q_ENUM(ExecState)

    explicit SwarmManager(QObject* parent = nullptr);
    ~SwarmManager() override;

    static SwarmManager* instance();
    static void registerQmlTypes();

    void init();

    QmlObjectListModel* selectedVehicles() const { return _selectedVehicles; }
    int selectedCount() const;

    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void armSelected();
    Q_INVOKABLE void disarmSelected();
    Q_INVOKABLE void pauseSelected();
    Q_INVOKABLE void rtlSelected();
    Q_INVOKABLE void landSelected();

    /// Execution state of the last group command issued for the given vehicle id.
    Q_INVOKABLE int execState(int vehicleId) const;

signals:
    void selectedCountChanged();
    void vehicleExecStateChanged(int vehicleId, int execState);

private slots:
    void _vehicleAdded(Vehicle* vehicle);
    void _vehicleRemoved(Vehicle* vehicle);
    void _activeVehicleChanged(Vehicle* vehicle);

private:
    void _setVehicleExecState(int vehicleId, ExecState state);
    void _ackTimeout();
    void _runArmCommand(bool arm);
    void _runSimpleCommand(const std::function<void(Vehicle*)>& command);

    MultiVehicleManager* _multiVehicleManager = nullptr;
    QmlObjectListModel* _selectedVehicles = nullptr;
    QHash<int, ExecState> _vehicleExecState;    ///< vehicleId -> exec state of last group command.
    QHash<int, bool> _pendingArmState;          ///< vehicleId -> target armed state, used to confirm arm/disarm.
    QTimer _ackTimeoutTimer;
    bool _initialized = false;

    static constexpr int kAckTimeoutMs = 2000;
};
