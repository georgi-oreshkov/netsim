# One library per layer. The link lines enforce the layer rules:
#   core         plain C++ only, no Qt (can't even include a Qt header)
#   simulation   core + QtCore (signals) + threads
#   persistence  core + QtSql
#   netsim (app) everything + QtWidgets; the only place with GUI code

add_library(netsim_core STATIC
  core/Validation.cpp
  core/NetworkDevice.cpp
  core/devices/Router.cpp
  core/devices/Switch.cpp
  core/devices/Hub.cpp
  core/devices/Server.cpp
  core/devices/Workstation.cpp
  core/DeviceFactory.cpp
  core/Link.cpp
  core/Network.cpp
  core/Routing.cpp
  core/commands/CommandHistory.cpp
  core/commands/DeviceCommands.cpp
  core/commands/LinkCommands.cpp
)
target_include_directories(netsim_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(netsim_core PROPERTIES AUTOMOC OFF AUTOUIC OFF)

add_library(netsim_simulation STATIC
  simulation/NetworkSimulator.cpp
)
target_link_libraries(netsim_simulation PUBLIC netsim_core Qt6::Core Threads::Threads)

add_library(netsim_persistence STATIC
  persistence/Database.cpp
  persistence/ProjectRepository.cpp
)
target_link_libraries(netsim_persistence PUBLIC netsim_core Qt6::Sql)

qt_add_executable(netsim
  main.cpp
  gui/MainWindow.cpp
  gui/TopologyScene.cpp
  gui/DeviceItem.cpp
  gui/LinkItem.cpp
  gui/PacketItem.cpp
  gui/DevicePropertiesDialog.cpp
)
target_link_libraries(netsim PRIVATE netsim_simulation netsim_persistence Qt6::Widgets)
