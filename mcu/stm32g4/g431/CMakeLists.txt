# STM32G431 MCU package. Sources are INTERFACE so they compile with the
# consumer's configuration headers (app or boot) and panic policy.

set(MCU_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(MCU_VENDOR "${MCU_ROOT}/vendor/st")
set(MCU_COMMON "${MCU_ROOT}/common")

set(FLASH_BOOT_ADDR "0x08000000" CACHE INTERNAL "Boot flash base address")
set(FLASH_BOOT_SIZE "0x4000"     CACHE INTERNAL "Boot flash size (16 KB)")
set(FLASH_APP_ADDR  "0x08000000" CACHE INTERNAL "App flash base address")
set(FLASH_APP_SIZE  "0x18000"    CACHE INTERNAL "App flash size (96 KB)")
set(MCU_LINKER_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/linker_script.ld" PARENT_SCOPE)

add_library(cmsis_core INTERFACE)
target_include_directories(cmsis_core INTERFACE ${MCU_VENDOR}/CMSIS)

add_library(cpu_flags INTERFACE)
target_compile_options(cpu_flags INTERFACE
	-mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb
)
target_link_options(cpu_flags INTERFACE
	-mcpu=cortex-m4 -mfloat-abi=hard -mfpu=fpv4-sp-d16
	-Wl,-cref
	-Wl,-u,Reset_Handler
	-Wl,--defsym=malloc_getpagesize_P=0x80
	-Wl,-Map=${CMAKE_SOURCE_DIR}/${BUILD_DIR}/${FW_PLATFORM}.map
)

file(GLOB_RECURSE SOURCES_VENDOR CONFIGURE_DEPENDS
	"${MCU_VENDOR}/HAL/src/*.c"
	"${MCU_VENDOR}/LL/src/*.c"
)

add_library(mcu_stm32g431 INTERFACE)
target_sources(mcu_stm32g431 INTERFACE
	${CMAKE_CURRENT_LIST_DIR}/startup.s
	${MCU_VENDOR}/system_stm32g4xx.c
	${SOURCES_VENDOR}
	${MCU_COMMON}/sys.c
	${MCU_COMMON}/int.c
	${MCU_COMMON}/tim.c
	${MCU_COMMON}/mcu_platform.c
	${MCU_COMMON}/delay.c
	${MCU_COMMON}/cordic.c
)
target_include_directories(mcu_stm32g431 INTERFACE
	${CMAKE_SOURCE_DIR}/shared
	${MCU_COMMON}
	${MCU_VENDOR}
	${MCU_VENDOR}/CMSIS
	${MCU_VENDOR}/HAL/inc
	${MCU_VENDOR}/HAL/inc/Legacy
	${MCU_VENDOR}/LL/inc
)
target_compile_definitions(mcu_stm32g431 INTERFACE
	USE_FULL_ASSERT
	HSE_VALUE=8000000U
	STM32G431xx
	USE_FULL_LL_DRIVER
	FLASH_BOOT_ADDR=${FLASH_BOOT_ADDR}
	FLASH_BOOT_SIZE=${FLASH_BOOT_SIZE}
	FLASH_APP_ADDR=${FLASH_APP_ADDR}
	FLASH_APP_SIZE=${FLASH_APP_SIZE}
)
target_link_libraries(mcu_stm32g431 INTERFACE cpu_flags cmsis_core)
