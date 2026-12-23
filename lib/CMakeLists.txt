# Portable data-structure libraries. They have no MCU/board dependencies.
# Sources compile in each consumer's context because headers use lib_cfg.h.
add_library(libs INTERFACE)

target_sources(libs INTERFACE
	${CMAKE_CURRENT_SOURCE_DIR}/rand/rand.c
	${CMAKE_CURRENT_SOURCE_DIR}/ring_buff/ring_buff.c
	${CMAKE_CURRENT_SOURCE_DIR}/ring_list/ring_list.c
	${CMAKE_CURRENT_SOURCE_DIR}/shared_mutex/shared_mutex.c
)

target_include_directories(libs INTERFACE
	${CMAKE_CURRENT_SOURCE_DIR}/rand
	${CMAKE_CURRENT_SOURCE_DIR}/ring_buff
	${CMAKE_CURRENT_SOURCE_DIR}/ring_list
	${CMAKE_CURRENT_SOURCE_DIR}/shared_mutex
)
