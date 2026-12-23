# Device drivers. Each chip/driver builds as its own target and depends only on
# its transport/interface contract; a board selects which drivers to link.

add_library(drivers_common STATIC common/module.cpp)
target_include_directories(drivers_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/common)
target_link_libraries(drivers_common PRIVATE app_core)

add_library(driver_encoder STATIC encoder/encoder.cpp)
target_include_directories(driver_encoder PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/encoder)
target_link_libraries(driver_encoder PUBLIC drivers_common PRIVATE app_core)

add_library(driver_as5600 STATIC as5600/as5600.cpp)
target_include_directories(driver_as5600 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/as5600)
target_link_libraries(driver_as5600 PUBLIC driver_encoder PRIVATE app_core)
