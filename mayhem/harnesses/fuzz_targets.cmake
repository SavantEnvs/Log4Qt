# Fuzz harness targets, injected into the upstream Log4Qt CMake project by
# mayhem/build.sh (-DCMAKE_PROJECT_Log4Qt_INCLUDE=.../fuzz_inject.cmake), which
# defers this file to the end of the top-level CMakeLists.txt so the log4qt
# target and every upstream setting exist. Upstream files are not modified.
set(LOG4QT_FUZZ_HARNESSES
    property_configurator json_configurator xml_configurator
    pattern_layout cron_expression properties)
add_library(log4qt_fuzz_lsan_off OBJECT ${LOG4QT_FUZZ_LSAN_OFF})  # mayhem/lsan_off.cc, from build.sh
add_library(log4qt_fuzz_standalone_main OBJECT $ENV{STANDALONE_FUZZ_MAIN})
set_source_files_properties($ENV{STANDALONE_FUZZ_MAIN} PROPERTIES LANGUAGE C)
# The hook must stay a global (T) symbol; upstream sets hidden visibility.
set_target_properties(log4qt_fuzz_lsan_off log4qt_fuzz_standalone_main PROPERTIES
    CXX_VISIBILITY_PRESET default C_VISIBILITY_PRESET default AUTOMOC OFF)
foreach(h ${LOG4QT_FUZZ_HARNESSES})
    foreach(kind fuzz standalone)
        if(kind STREQUAL "fuzz")
            set(t fuzz_${h})
        else()
            set(t fuzz_${h}-standalone)
        endif()
        add_executable(${t} ${CMAKE_CURRENT_LIST_DIR}/fuzz_${h}.cpp $<TARGET_OBJECTS:log4qt_fuzz_lsan_off>)
        target_link_libraries(${t} PRIVATE log4qt Qt6::Core)
        set_target_properties(${t} PROPERTIES AUTOMOC OFF RUNTIME_OUTPUT_DIRECTORY ${LOG4QT_FUZZ_OUT})
        if(h MATCHES "_configurator$")
            # Write confinement for appender files (fuzz_config_common.h).
            target_sources(${t} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/fuzz_fs_confine.cpp)
        endif()
        if(kind STREQUAL "fuzz")
            target_link_options(${t} PRIVATE $ENV{LIB_FUZZING_ENGINE})
        else()
            target_sources(${t} PRIVATE $<TARGET_OBJECTS:log4qt_fuzz_standalone_main>)
        endif()
    endforeach()
endforeach()
