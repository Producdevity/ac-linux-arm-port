# Included by the patched Nookery CMakeLists.txt after the acgc target exists.

target_sources(acgc PRIVATE
    ${ACGC_PORT_DIR}/controller_defaults.cpp
    ${ACGC_PORT_DIR}/frame_pacing.cpp
    ${ACGC_PORT_DIR}/overlay_settings.cpp
    ${ACGC_PORT_DIR}/runtime_log.cpp
    ${ACGC_PORT_DIR}/second_screen.cpp
)
set_source_files_properties(
    ${ACGC_PORT_DIR}/controller_defaults.cpp
    ${ACGC_PORT_DIR}/frame_pacing.cpp
    ${ACGC_PORT_DIR}/overlay_settings.cpp
    ${ACGC_PORT_DIR}/runtime_log.cpp
    ${ACGC_PORT_DIR}/second_screen.cpp
    PROPERTIES COMPILE_OPTIONS "${PC_CXX_WARN_FLAGS}"
)
target_include_directories(acgc PRIVATE ${ACGC_PORT_DIR}/include ${ACGC_PORT_DIR}/game)
if (ACGC_PROFILE_GENERATE)
    target_sources(acgc PRIVATE ${ACGC_PORT_DIR}/profile_dump.cpp)
endif ()

if (AURORA_STARLET_DIR)
    target_compile_definitions(acgc PRIVATE ACGC_STARLET=1)
    if (TARGET spo::static)
        target_link_libraries(acgc PRIVATE spo::static)
        target_compile_definitions(acgc PRIVATE ACGC_SECOND_SCREEN=1)
    endif ()
endif ()
