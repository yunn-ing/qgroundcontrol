target_sources(${CMAKE_PROJECT_NAME}
    PRIVATE
        LinkStatusModel.cc
        LinkStatusModel.h
        SwarmManager.cc
        SwarmManager.h
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

qt_add_library(SwarmModule STATIC)

qt_add_qml_module(SwarmModule
    URI QGroundControl.Swarm
    VERSION 1.0
    RESOURCE_PREFIX /qml
    QML_FILES
        qml/FleetPanel.qml
        qml/FleetVehicleItem.qml
    NO_PLUGIN # Required by Qt 6.6.3. TODO: Remove when no longer supported.
)
