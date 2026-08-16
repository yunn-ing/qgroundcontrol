target_sources(${CMAKE_PROJECT_NAME}
    PRIVATE
        SwarmManager.cc
        SwarmManager.h
        Command/SwarmCommandDispatcher.cc
        Command/SwarmCommandDispatcher.h
        Command/SwarmCommandTransaction.cc
        Command/SwarmCommandTransaction.h
        Mission/SwarmMissionDispatcher.cc
        Mission/SwarmMissionDispatcher.h
        Mission/SwarmMissionTransaction.cc
        Mission/SwarmMissionTransaction.h
        Mission/SwarmMissionStartTransaction.cc
        Mission/SwarmMissionStartTransaction.h
        Health/SwarmHealthManager.cc
        Health/SwarmHealthManager.h
        Link/RadioLinkStatusAdapter.cc
        Link/RadioLinkStatusAdapter.h
        Link/SwarmRadioEndpoint.cc
        Link/SwarmRadioEndpoint.h
        Link/SwarmRadioManager.cc
        Link/SwarmRadioManager.h
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/Command
    ${CMAKE_CURRENT_SOURCE_DIR}/Mission
    ${CMAKE_CURRENT_SOURCE_DIR}/Health
    ${CMAKE_CURRENT_SOURCE_DIR}/Link
)

qt_add_library(SwarmModule STATIC)

qt_add_qml_module(SwarmModule
    URI QGroundControl.Swarm
    VERSION 1.0
    RESOURCE_PREFIX /qml
    QML_FILES
        qml/FleetPanel.qml
        qml/FleetVehicleItem.qml
        qml/RadioLinkStatusPanel.qml
        qml/RadioLinkStatusItem.qml
        qml/SwarmActionPanel.qml
        qml/SwarmCommandResultPanel.qml
        qml/SwarmMissionResultPanel.qml
        qml/SwarmMissionStartResultPanel.qml
        qml/SwarmHealthPanel.qml
        qml/SwarmRadioPanel.qml
    NO_PLUGIN # Required by Qt 6.6.3. TODO: Remove when no longer supported.
)
