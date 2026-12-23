# B-G431B-ESC1 board package.
if(NOT FW_BOARD_VARIANT)
	set(FW_BOARD_VARIANT r0c0)
endif()

set(BOARD_VARIANT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/variants/${FW_BOARD_VARIANT}")
if(NOT EXISTS "${BOARD_VARIANT_DIR}/board_variant.h")
	message(FATAL_ERROR "Unknown board variant '${FW_BOARD_VARIANT}' for board '${FW_BOARD}'")
endif()

file(GLOB_RECURSE SOURCES_BOARD CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/*.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)


set(APP_FULL_NAME ${FW_VER_APP}.${PROJECT_NAME}.app.${FW_TAG}.${FW_PLATFORM}.${FW_BSP}.${FW_GIT_HASH})

add_executable(app ${SOURCES_BOARD} main.cpp)
target_include_directories(app PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/hardware
	${CMAKE_CURRENT_SOURCE_DIR}/bsp
	${CMAKE_CURRENT_SOURCE_DIR}/diagnostics/curr_sens_test
	${BOARD_VARIANT_DIR}
	${CMAKE_SOURCE_DIR}/app
	${CMAKE_SOURCE_DIR}/app/conf
	${CMAKE_SOURCE_DIR}/drivers/common
	${CMAKE_SOURCE_DIR}/drivers/encoder
	${CMAKE_SOURCE_DIR}/drivers/as5600
)
target_link_libraries(app PRIVATE mcu_${FW_MCU} app_core)
target_link_options(app PRIVATE
	-u _printf_float
	-Wno-stringop-overread
	-T${CMAKE_SOURCE_DIR}/${BUILD_DIR}/${FW_PLATFORM}_app_linker_script.ld
	-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/app.map
)

add_custom_command(TARGET app POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_SOURCE_DIR}/artifacts
	COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:app> ${CMAKE_SOURCE_DIR}/artifacts/${APP_FULL_NAME}.elf
	COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:app> ${CMAKE_SOURCE_DIR}/artifacts/${APP_FULL_NAME}.hex
	COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:app> ${CMAKE_SOURCE_DIR}/artifacts/${APP_FULL_NAME}.bin
	COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:app> ${CMAKE_SOURCE_DIR}/${BUILD_DIR}/fw_${FW_MCU}.elf
	COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:app> ${CMAKE_SOURCE_DIR}/${BUILD_DIR}/fw_${FW_MCU}.hex
	COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:app> ${CMAKE_SOURCE_DIR}/${BUILD_DIR}/fw_${FW_MCU}.bin
)
