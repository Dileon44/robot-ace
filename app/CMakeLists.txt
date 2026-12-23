# Board-independent application code. It has no dependency on mcu/ or boards/.
file(GLOB_RECURSE SOURCES_APP CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/*.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)

add_library(app_core STATIC ${SOURCES_APP})

target_include_directories(app_core PUBLIC
	${CMAKE_CURRENT_SOURCE_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/domain
	${CMAKE_CURRENT_SOURCE_DIR}/ports
	${CMAKE_CURRENT_SOURCE_DIR}/services/log
	${CMAKE_CURRENT_SOURCE_DIR}/features/health_check
	${CMAKE_CURRENT_SOURCE_DIR}/features/watchdog
	${CMAKE_CURRENT_SOURCE_DIR}/features/shell
)

target_include_directories(app_core PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/conf
	${CMAKE_SOURCE_DIR}/shared
)

target_compile_definitions(app_core PUBLIC
	FW_PROJECT="${FW_PROJECT}"
	FW_TARGET="${FW_TARGET}"
	FW_VER_MAJOR=${FW_VER_MAJOR}
	FW_VER_MINOR=${FW_VER_MINOR}
	FW_VER_BUILD=${FW_VER_BUILD}
	FW_TAG="${FW_TAG}"
	FW_PLATFORM="${FW_PLATFORM}"
	FW_BSP="${FW_BSP}"
	FW_GIT_HASH="${FW_GIT_HASH}"
	FW_GIT_BRANCH="${FW_GIT_BRANCH}"
)

target_link_libraries(app_core PUBLIC
	cpu_flags
	cmsis_core
	shared
	libs
	wsh_shell
	freertos_kernel
)
