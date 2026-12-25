#[[*****************************************************************************
                        Codegen Annotated Source of Truth
————————————————————————————————————————————————————————————————————————————————

            ░░████████████░░████████████░░████████████░░████████████
            ░░████  ░░████░░████  ░░████░░████  ░░████    ░░████
            ░░████        ░░████  ░░████░░████            ░░████
            ░░████        ░░████████████░░████████████    ░░████
            ░░████        ░░████  ░░████        ░░████    ░░████
            ░░████  ░░████░░████  ░░████░░████  ░░████    ░░████
            ░░████████████░░████  ░░████░░████████████    ░░████

————————————————————————————————————————————————————————————————————————————————
                         FOR YOUR EYES ONLY, DO NOT EDIT
******************************************************************************]]

cmake_minimum_required(VERSION 3.25)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_OBJCXX_STANDARD 17)
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE INTERNAL "")

cmake_host_system_information(RESULT CAST_TOTAL_MEMORY QUERY TOTAL_PHYSICAL_MEMORY)
cmake_host_system_information(RESULT CAST_LOGICAL_CORES QUERY NUMBER_OF_LOGICAL_CORES)
cmake_host_system_information(RESULT CAST_HOST_PROCESSOR QUERY OS_PLATFORM)
math(EXPR CAST_COMPILE_JOBS "${CAST_TOTAL_MEMORY} / 1280")

if(CAST_COMPILE_JOBS GREATER CAST_LOGICAL_CORES)
    set(CAST_COMPILE_JOBS ${CAST_LOGICAL_CORES})
endif()

set_property(GLOBAL PROPERTY JOB_POOLS compile=${CAST_COMPILE_JOBS})
set(CMAKE_JOB_POOL_COMPILE compile)
set(CMAKE_JOB_POOL_PRECOMPILE_HEADER compile)

option(CAST_SIGN "Run the sign/pkg/notarize/staple chain on a Release build" ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "macOS deployment target")

if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "${CAST_HOST_PROCESSOR}" CACHE STRING "macOS architectures")
elseif(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

project(whatdbg
    VERSION "0.0.1"
    LANGUAGES C CXX
    DESCRIPTION "DAP adapter for Windows DbgEng / macOS liblldb"
)

if(APPLE)
    enable_language(OBJC OBJCXX)
endif()

find_program(CAST_CCACHE ccache NO_CACHE REQUIRED)
get_property(CAST_LANGUAGES GLOBAL PROPERTY ENABLED_LANGUAGES)

foreach(CAST_LANGUAGE ${CAST_LANGUAGES})
    set(CMAKE_${CAST_LANGUAGE}_COMPILER_LAUNCHER "${CAST_CCACHE}")
endforeach()

message(STATUS "CAST: configuring ${PROJECT_NAME} ${PROJECT_VERSION}")

set(CMAKE_C_FLAGS_RELEASE "")
set(CMAKE_CXX_FLAGS_RELEASE "")
set(CMAKE_C_FLAGS_DEBUG "")
set(CMAKE_CXX_FLAGS_DEBUG "")

if(APPLE)
    set(CMAKE_OBJC_FLAGS_RELEASE "")
    set(CMAKE_OBJCXX_FLAGS_RELEASE "")
    set(CMAKE_OBJC_FLAGS_DEBUG "")
    set(CMAKE_OBJCXX_FLAGS_DEBUG "")
endif()

if(APPLE)
    set(CAST_RELEASE_COMPILE_FLAGS
-O3
    )
    set(CAST_RELEASE_LINK_FLAGS
-dead_strip;-Wl,-dead_strip_dylibs;-Wl,-exported_symbol,_main
    )
    set(CAST_DEBUG_COMPILE_FLAGS
-O0;-g
    )
elseif(WIN32)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        set(CAST_RELEASE_COMPILE_FLAGS
/wd4456;/wd4100;/wd4244;/permissive-;/Zc:rvalueCast;/W4;/FC;/O2
        )
        set(CAST_RELEASE_LINK_FLAGS
/OPT:REF;/OPT:ICF
        )
        set(CAST_DEBUG_COMPILE_FLAGS
/wd4456;/wd4100;/wd4244;/permissive-;/Zc:rvalueCast;/W4;/FC;/Od
        )
    else()
        set(CAST_RELEASE_COMPILE_FLAGS
/clang:-O3
        )
        set(CAST_RELEASE_LINK_FLAGS
/OPT:REF;/OPT:ICF
        )
        set(CAST_DEBUG_COMPILE_FLAGS
/Z7
        )
    endif()
endif()

set(CAST_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../jam")

find_package(Threads REQUIRED)

add_library(jam_core INTERFACE)
file(GLOB _jam_mod_sources_jam_core CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_core/jam_core.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_core/jam_core_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_core/jam_core.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_core/jam_core_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_core/jam_core.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_core/jam_core_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_core)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_core INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_core INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_core INTERFACE
    JAM_MODULE_AVAILABLE_jam_core=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_events INTERFACE)
file(GLOB _jam_mod_sources_jam_events CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_events/jam_events.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_events/jam_events_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_events/jam_events.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_events/jam_events_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_events/jam_events.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_events/jam_events_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_events)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_events INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_events INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_events INTERFACE
    JAM_MODULE_AVAILABLE_jam_events=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_data_structures INTERFACE)
file(GLOB _jam_mod_sources_jam_data_structures CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_data_structures/jam_data_structures.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_data_structures/jam_data_structures_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_data_structures/jam_data_structures.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_data_structures/jam_data_structures_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_data_structures/jam_data_structures.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_data_structures/jam_data_structures_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_data_structures)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_data_structures INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_data_structures INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_data_structures INTERFACE
    JAM_MODULE_AVAILABLE_jam_data_structures=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_terminal INTERFACE)
file(GLOB _jam_mod_sources_jam_terminal CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_terminal/jam_terminal.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_terminal/jam_terminal_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_terminal/jam_terminal.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_terminal/jam_terminal_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_terminal/jam_terminal.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_terminal/jam_terminal_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_terminal)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_terminal INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_terminal INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_terminal INTERFACE
    JAM_MODULE_AVAILABLE_jam_terminal=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_model_context_protocol INTERFACE)
file(GLOB _jam_mod_sources_jam_model_context_protocol CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_model_context_protocol/jam_model_context_protocol.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_model_context_protocol/jam_model_context_protocol_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_model_context_protocol/jam_model_context_protocol.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_model_context_protocol/jam_model_context_protocol_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_model_context_protocol/jam_model_context_protocol.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_model_context_protocol/jam_model_context_protocol_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_model_context_protocol)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_model_context_protocol INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_model_context_protocol INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_model_context_protocol INTERFACE
    JAM_MODULE_AVAILABLE_jam_model_context_protocol=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)


add_library(jam_document INTERFACE)
file(GLOB _jam_mod_sources_jam_document CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_document/jam_document.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_document/jam_document_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_document/jam_document.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_document/jam_document_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_document/jam_document.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_document/jam_document_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_document)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_document INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_document INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_document INTERFACE
    JAM_MODULE_AVAILABLE_jam_document=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_markdown INTERFACE)
file(GLOB _jam_mod_sources_jam_markdown CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown/jam_markdown.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown/jam_markdown_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown/jam_markdown.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown/jam_markdown_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown/jam_markdown.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown/jam_markdown_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_markdown)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_markdown INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_markdown INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_markdown INTERFACE
    JAM_MODULE_AVAILABLE_jam_markdown=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_graphics INTERFACE)
file(GLOB _jam_mod_sources_jam_graphics CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_graphics/jam_graphics.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_graphics/jam_graphics_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_graphics/jam_graphics.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_graphics/jam_graphics_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_graphics/jam_graphics.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_graphics/jam_graphics_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_graphics)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_graphics INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_graphics INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_graphics INTERFACE
    JAM_MODULE_AVAILABLE_jam_graphics=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_web INTERFACE)
file(GLOB _jam_mod_sources_jam_web CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_web/jam_web.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_web/jam_web_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_web/jam_web.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_web/jam_web_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_web/jam_web.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_web/jam_web_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_web)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_web INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_web INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_web INTERFACE
    JAM_MODULE_AVAILABLE_jam_web=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_style INTERFACE)
file(GLOB _jam_mod_sources_jam_style CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_style/jam_style.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_style/jam_style_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_style/jam_style.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_style/jam_style_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_style/jam_style.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_style/jam_style_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_style)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_style INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_style INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_style INTERFACE
    JAM_MODULE_AVAILABLE_jam_style=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_gui_basics INTERFACE)
file(GLOB _jam_mod_sources_jam_gui_basics CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_gui_basics/jam_gui_basics.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_gui_basics/jam_gui_basics_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_gui_basics/jam_gui_basics.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_gui_basics/jam_gui_basics_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_gui_basics/jam_gui_basics.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_gui_basics/jam_gui_basics_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_gui_basics)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_gui_basics INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_gui_basics INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_gui_basics INTERFACE
    JAM_MODULE_AVAILABLE_jam_gui_basics=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_mermaid_diagram INTERFACE)
file(GLOB _jam_mod_sources_jam_mermaid_diagram CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_mermaid_diagram/jam_mermaid_diagram.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_mermaid_diagram/jam_mermaid_diagram_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_mermaid_diagram/jam_mermaid_diagram.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_mermaid_diagram/jam_mermaid_diagram_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_mermaid_diagram/jam_mermaid_diagram.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_mermaid_diagram/jam_mermaid_diagram_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_mermaid_diagram)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_mermaid_diagram INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_mermaid_diagram INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_mermaid_diagram INTERFACE
    JAM_MODULE_AVAILABLE_jam_mermaid_diagram=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_markdown_graphics INTERFACE)
file(GLOB _jam_mod_sources_jam_markdown_graphics CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown_graphics/jam_markdown_graphics.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown_graphics/jam_markdown_graphics_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown_graphics/jam_markdown_graphics.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown_graphics/jam_markdown_graphics_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown_graphics/jam_markdown_graphics.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_markdown_graphics/jam_markdown_graphics_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_markdown_graphics)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_markdown_graphics INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_markdown_graphics INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_markdown_graphics INTERFACE
    JAM_MODULE_AVAILABLE_jam_markdown_graphics=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)

add_library(jam_tui INTERFACE)
file(GLOB _jam_mod_sources_jam_tui CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_tui/jam_tui.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_tui/jam_tui_*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_tui/jam_tui.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_tui/jam_tui_*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_tui/jam_tui.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../jam/jam_tui/jam_tui_*.cpp")
foreach(_jam_mod_src IN LISTS _jam_mod_sources_jam_tui)
    if(APPLE)
        string(REGEX REPLACE "\\.cpp$" ".mm" _jam_mod_mm "${_jam_mod_src}")
        if(NOT "${_jam_mod_mm}" STREQUAL "${_jam_mod_src}" AND EXISTS "${_jam_mod_mm}")
            set(_jam_mod_src "${_jam_mod_mm}")
        endif()
    endif()
    target_sources(jam_tui INTERFACE "${_jam_mod_src}")
    set_source_files_properties("${_jam_mod_src}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    if("${_jam_mod_src}" MATCHES "\\.c$")
        set_source_files_properties("${_jam_mod_src}" PROPERTIES LANGUAGE C C_STANDARD 11 C_STANDARD_REQUIRED ON)
        if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
            set_source_files_properties("${_jam_mod_src}" PROPERTIES COMPILE_OPTIONS "/experimental:c11atomics")
        endif()
    endif()
endforeach()
target_include_directories(jam_tui INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../jam")
target_compile_definitions(jam_tui INTERFACE
    JAM_MODULE_AVAILABLE_jam_tui=1
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>
)


target_link_libraries(jam_core                   INTERFACE Threads::Threads)
target_link_libraries(jam_events                 INTERFACE jam_core)
target_link_libraries(jam_data_structures        INTERFACE jam_core jam_events)
target_link_libraries(jam_terminal               INTERFACE jam_core jam_events jam_data_structures)
target_link_libraries(jam_model_context_protocol INTERFACE jam_core jam_events jam_data_structures jam_terminal)

target_link_libraries(jam_document          INTERFACE jam_core)
target_link_libraries(jam_markdown          INTERFACE jam_core jam_document jam_web)
target_link_libraries(jam_graphics          INTERFACE jam_core jam_data_structures jam_events jam_style)
target_link_libraries(jam_web               INTERFACE jam_core)
target_link_libraries(jam_style             INTERFACE jam_core)
target_link_libraries(jam_gui_basics        INTERFACE jam_core jam_events jam_graphics jam_data_structures jam_style jam_document)
target_link_libraries(jam_mermaid_diagram   INTERFACE jam_core jam_document jam_web)
target_link_libraries(jam_markdown_graphics INTERFACE jam_core jam_document jam_graphics jam_gui_basics jam_markdown jam_mermaid_diagram jam_style jam_terminal)
target_link_libraries(jam_tui               INTERFACE jam_core jam_events jam_graphics jam_style jam_markdown jam_markdown_graphics jam_gui_basics jam_terminal)

include("${CAST_MODULE_PATH}/generated/jam_Banner.cmake")

function(jam_link_module_libraries CAST_MODULE CAST_MODULE_FRAMEWORKS CAST_MODULE_WINDOWS_LIBS CAST_MODULE_LINUX_LIBS CAST_MODULE_SEARCH_PATHS)
    if(TARGET ${CAST_MODULE})
        string(REGEX MATCHALL "[^, \n]+" CAST_SEARCH_PATHS "${CAST_MODULE_SEARCH_PATHS}")
        list(TRANSFORM CAST_SEARCH_PATHS PREPEND "${CAST_MODULE_PATH}/${CAST_MODULE}/")
        target_include_directories(${CAST_MODULE} INTERFACE ${CAST_SEARCH_PATHS})

        if(APPLE)
            string(REGEX MATCHALL "[^, \n]+" CAST_LIBRARIES "${CAST_MODULE_FRAMEWORKS}")
            list(TRANSFORM CAST_LIBRARIES PREPEND "-framework ")
        elseif(WIN32)
            string(REGEX MATCHALL "[^, \n]+" CAST_LIBRARIES "${CAST_MODULE_WINDOWS_LIBS}")
        else()
            string(REGEX MATCHALL "[^, \n]+" CAST_LIBRARIES "${CAST_MODULE_LINUX_LIBS}")
        endif()

        target_link_libraries(${CAST_MODULE} INTERFACE ${CAST_LIBRARIES})
    endif()
endfunction()

jam_link_module_libraries(jam_animation              ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_audio_basics           "Accelerate"                                                    ""                                                                                         ""       "")
jam_link_module_libraries(jam_audio_devices          "CoreAudio, CoreMIDI, AudioToolbox, CoreFoundation, Foundation" "ole32 winmm avrt ksuser dxguid"                                                           ""       "../sdk/ASIO")
jam_link_module_libraries(jam_audio_processors       "AudioToolbox, CoreFoundation, Cocoa"                           "user32"                                                                                   "dl"     "../sdk/CLAP ../sdk/VST2 ../sdk/VST3")
jam_link_module_libraries(jam_audio_utils            "CoreAudioKit, DiscRecording"                                   "ole32 oleaut32"                                                                           ""       "")
jam_link_module_libraries(jam_core                   "CoreFoundation, CoreServices, IOKit, Security"                 "advapi32 shell32 ole32 version ws2_32 iphlpapi user32 dbghelp"                            ""       "")
jam_link_module_libraries(jam_cryptography           "Security"                                                      "bcrypt"                                                                                   ""       "")
jam_link_module_libraries(jam_data_structures        ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_debug                  ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_document               ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_js                     ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_dsp                    "Accelerate"                                                    ""                                                                                         ""       "")
jam_link_module_libraries(jam_events                 "CoreFoundation, CoreServices"                                  "user32 ws2_32 shell32 ole32"                                                              ""       "")
jam_link_module_libraries(jam_finder                 ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_fuzzy                  ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_git                    ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_graphics               "CoreText, CoreFoundation, CoreGraphics, CoreVideo, ImageIO"    "d2d1 dwmapi dwrite windowscodecs shlwapi ole32 user32"                                    ""       "fonts/freetype/include fonts/harfbuzz unicode/sheenbidi/Headers image_formats/zlib")
jam_link_module_libraries(jam_gui_basics             "Cocoa, CoreGraphics, QuartzCore"                               "dwmapi user32 imm32 gdi32 shell32 comctl32 ole32 oleaut32 runtimeobject uiautomationcore" ""       "")
jam_link_module_libraries(jam_markdown               ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_markdown_graphics      ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_mermaid_diagram        ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_model_context_protocol ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_opentype               ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_pdf                    ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_plugin_client          "AudioToolbox, CoreAudio, CoreFoundation, Cocoa"                ""                                                                                         ""       "../sdk/CLAP ../sdk/VST2 ../sdk/VST3 ../sdk/AAX/Interfaces ../sdk/AAX/Interfaces/ACF")
jam_link_module_libraries(jam_profiler               ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_style                  ""                                                              ""                                                                                         ""       ".")
jam_link_module_libraries(jam_syntax_tree            ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_terminal               ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_tui                    ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_vulkan                 "Cocoa QuartzCore Metal IOSurface"                              "d3d11 dxgi dcomp"                                                                         "vulkan" "")
jam_link_module_libraries(jam_web                    ""                                                              ""                                                                                         ""       ".")
jam_link_module_libraries(jam_analytics              ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_audio_formats          "AudioToolbox, CoreFoundation"                                  "mfplat mfreadwrite mfuuid ole32"                                                          ""       "")
jam_link_module_libraries(jam_box2d                  ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_gui_extra              "Cocoa, UserNotifications"                                      "shell32 ole32"                                                                            ""       "")
jam_link_module_libraries(jam_http                   "Foundation"                                                    "winhttp"                                                                                  ""       "")
jam_link_module_libraries(jam_json_filter            ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_midi_ci                ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_osc                    ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_oversampling           ""                                                              ""                                                                                         ""       "")
jam_link_module_libraries(jam_video                  "AVFoundation, AVKit, CoreMedia, CoreVideo, QuartzCore"         "mf mfplat mfreadwrite mfuuid ole32 oleaut32"                                              ""       "")

message(STATUS "CAST: user modules added from ${CMAKE_CURRENT_SOURCE_DIR}/../jam")

add_executable(${PROJECT_NAME})
set_target_properties(${PROJECT_NAME} PROPERTIES
    OUTPUT_NAME "whatdbg"
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_compile_definitions(${PROJECT_NAME} PUBLIC
    $<$<PLATFORM_ID:Windows>:_CONSOLE=1>
)

file(GLOB_RECURSE CAST_SOURCE_FILES CONFIGURE_DEPENDS
${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp
${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h
)

target_sources(${PROJECT_NAME} PRIVATE ${CAST_SOURCE_FILES})

set(CAST_COMPILE_DEFINITIONS
"$<$<PLATFORM_ID:Windows>:WIN32_LEAN_AND_MEAN=1>"
"$<$<PLATFORM_ID:Windows>:NOMINMAX=1>"
"$<$<PLATFORM_ID:Windows>:_WIN32_IE=0x0A00>"
HAVE_FREETYPE
"$<$<NOT:$<PLATFORM_ID:Windows>>:HAVE_UNISTD_H>"
"$<$<CONFIG:Debug>:DEBUG=1;_DEBUG=1>"
"$<$<NOT:$<CONFIG:Debug>>:NDEBUG=1>"
)

target_compile_definitions(${PROJECT_NAME} PUBLIC ${CAST_COMPILE_DEFINITIONS})

set(CAST_INCLUDE_DIRECTORIES
${CMAKE_CURRENT_SOURCE_DIR}/../jam
${CMAKE_CURRENT_SOURCE_DIR}/Source/generated
"${CMAKE_SOURCE_DIR}/Resources/macos/include"
)

target_include_directories(${PROJECT_NAME} PRIVATE ${CAST_INCLUDE_DIRECTORIES})

set(CAST_HEADER_MODULES_${PROJECT_NAME}
jam_core
jam_events
jam_data_structures
jam_terminal
jam_model_context_protocol
)
set(CAST_HEADER_DIRECTORY_${PROJECT_NAME} "${CMAKE_CURRENT_BINARY_DIR}/jam_header_${PROJECT_NAME}")
set(CAST_HEADER_INCLUDES_${PROJECT_NAME} "")
foreach(CAST_HEADER_MODULE IN LISTS CAST_HEADER_MODULES_${PROJECT_NAME})
    string(APPEND CAST_HEADER_INCLUDES_${PROJECT_NAME} "#include <${CAST_HEADER_MODULE}/${CAST_HEADER_MODULE}.h>\n")
endforeach()
file(CONFIGURE
    OUTPUT "${CAST_HEADER_DIRECTORY_${PROJECT_NAME}}/jam.h"
    CONTENT "#pragma once\n\n${CAST_HEADER_INCLUDES_${PROJECT_NAME}}\n#if __has_include (<BinaryData.h>)\n#include <BinaryData.h>\n#endif\n"
    @ONLY
)
target_include_directories(${PROJECT_NAME} PRIVATE "${CAST_HEADER_DIRECTORY_${PROJECT_NAME}}")
target_precompile_headers(${PROJECT_NAME} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:<jam.h$<ANGLE-R>>")
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(${PROJECT_NAME} PRIVATE "SHELL:-Xclang -fno-pch-timestamp")
endif()

set(CAST_HELP_MODULES
jam_core
jam_events
jam_data_structures
jam_terminal
jam_model_context_protocol
jam_document
jam_markdown
jam_graphics
jam_web
jam_style
jam_gui_basics
jam_mermaid_diagram
jam_markdown_graphics
jam_tui
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
jam_core
jam_events
jam_data_structures
jam_terminal
jam_model_context_protocol
"$<$<PLATFORM_ID:Darwin>:${CMAKE_SOURCE_DIR}/Resources/macos/${CMAKE_OSX_ARCHITECTURES}/liblldb.dylib>"
"$<$<PLATFORM_ID:Windows>:ole32>"
"$<$<PLATFORM_ID:Windows>:oleaut32>"
)

if(MSVC)
    set_source_files_properties("${CAST_MODULE_PATH}/jam_graphics/jam_graphics_FreeType.cpp" PROPERTIES COMPILE_FLAGS "/wd4005 /wd4804")
else()
    set_source_files_properties("${CAST_MODULE_PATH}/jam_graphics/jam_graphics_FreeType.cpp" PROPERTIES COMPILE_FLAGS "-Wno-macro-redefined")
endif()
if(MSVC)
    set_source_files_properties("${CAST_MODULE_PATH}/jam_graphics/jam_graphics_FreeType.mm" PROPERTIES COMPILE_FLAGS "")
else()
    set_source_files_properties("${CAST_MODULE_PATH}/jam_graphics/jam_graphics_FreeType.mm" PROPERTIES COMPILE_FLAGS "-Wno-macro-redefined")
endif()
if(MSVC)
    set_source_files_properties("${CAST_MODULE_PATH}/jam_graphics/jam_graphics_HarfBuzz.cpp" PROPERTIES COMPILE_FLAGS "")
else()
    set_source_files_properties("${CAST_MODULE_PATH}/jam_graphics/jam_graphics_HarfBuzz.cpp" PROPERTIES COMPILE_FLAGS "-Wno-nontrivial-memcall")
endif()
if(MSVC)
    set_source_files_properties("${CAST_MODULE_PATH}/jam_vulkan/jam_vulkan.cpp" PROPERTIES COMPILE_FLAGS "")
else()
    set_source_files_properties("${CAST_MODULE_PATH}/jam_vulkan/jam_vulkan.cpp" PROPERTIES COMPILE_FLAGS "-Wno-nullability-completeness -Wno-nullability-extension -fno-strict-aliasing")
endif()
if(MSVC)
    set_source_files_properties("${CAST_MODULE_PATH}/jam_vulkan/jam_vulkan.mm" PROPERTIES COMPILE_FLAGS "")
else()
    set_source_files_properties("${CAST_MODULE_PATH}/jam_vulkan/jam_vulkan.mm" PROPERTIES COMPILE_FLAGS "-Wno-nullability-completeness -Wno-nullability-extension -fno-strict-aliasing")
endif()

target_compile_options(${PROJECT_NAME} PRIVATE
    $<$<CONFIG:Release>:${CAST_RELEASE_COMPILE_FLAGS}>
    $<$<CONFIG:Debug>:${CAST_DEBUG_COMPILE_FLAGS}>
)

target_link_options(${PROJECT_NAME} PRIVATE
    $<$<CONFIG:Release>:${CAST_RELEASE_LINK_FLAGS}>
)

file(GLOB CAST_HELP_FILES CONFIGURE_DEPENDS
Source/HELP.md
../jam/jam_tui/page/style.css
)

if(NOT CAST_EXECUTABLE)
    find_program(CAST_EXECUTABLE cast REQUIRED)
endif()
set(CAST_BINARY_DATA_DIR_${PROJECT_NAME}_HelpDocuments "${CMAKE_CURRENT_BINARY_DIR}/jam_binarydata_${PROJECT_NAME}_HelpDocuments")
add_custom_command(
    OUTPUT "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_HelpDocuments}/BinaryData.h" "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_HelpDocuments}/BinaryData.cpp"
    COMMAND "${CAST_EXECUTABLE}" --binary "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_HelpDocuments}" --namespace=BinaryData --header=BinaryData.h ${CAST_HELP_FILES}
    DEPENDS ${CAST_HELP_FILES}
    COMMENT "CAST: binary data (${PROJECT_NAME}_HelpDocuments)"
    VERBATIM
)
add_library(${PROJECT_NAME}_HelpDocuments STATIC "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_HelpDocuments}/BinaryData.cpp" "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_HelpDocuments}/BinaryData.h")
target_include_directories(${PROJECT_NAME}_HelpDocuments PUBLIC "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_HelpDocuments}")

add_executable(${PROJECT_NAME}_HelpFrames
    "${CMAKE_CURRENT_SOURCE_DIR}/help/HelpFrames.cpp"
)

set_target_properties(${PROJECT_NAME}_HelpFrames PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_compile_definitions(${PROJECT_NAME}_HelpFrames PRIVATE
    $<$<PLATFORM_ID:Windows>:_CONSOLE=1>
    ${CAST_COMPILE_DEFINITIONS}
    JAM_DISABLE_VERSION_PRINTING=1
)

target_include_directories(${PROJECT_NAME}_HelpFrames PRIVATE ${CAST_INCLUDE_DIRECTORIES})

target_compile_options(${PROJECT_NAME}_HelpFrames PRIVATE
    $<$<CONFIG:Release>:${CAST_RELEASE_COMPILE_FLAGS}>
    $<$<CONFIG:Debug>:${CAST_DEBUG_COMPILE_FLAGS}>
)

target_link_libraries(${PROJECT_NAME}_HelpFrames
    PRIVATE
        ${CAST_HELP_MODULES}
        ${PROJECT_NAME}_HelpDocuments
)

set(CAST_FRAME_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/frames")
file(MAKE_DIRECTORY "${CAST_FRAME_DIRECTORY}")
set(CAST_ERASE_FRAME "erase.frame")
get_filename_component(CAST_FRAME_EXTENSION "${CAST_ERASE_FRAME}" LAST_EXT)
set(CAST_FRAME_FILES "${CAST_FRAME_DIRECTORY}/${CAST_ERASE_FRAME}")

set(CAST_DOCUMENT_NAMES "")
set(CAST_DOCUMENT_FILES "")
foreach(CAST_HELP_FILE ${CAST_HELP_FILES})
    get_filename_component(CAST_DOCUMENT_EXTENSION "${CAST_HELP_FILE}" LAST_EXT)

    if(CAST_DOCUMENT_EXTENSION STREQUAL ".md")
        get_filename_component(CAST_DOCUMENT_NAME "${CAST_HELP_FILE}" NAME)
        get_filename_component(CAST_DOCUMENT_STEM "${CAST_HELP_FILE}" NAME_WLE)
        list(APPEND CAST_DOCUMENT_NAMES "${CAST_DOCUMENT_NAME}")
        list(APPEND CAST_DOCUMENT_FILES "${CAST_HELP_FILE}")
        list(APPEND CAST_FRAME_FILES "${CAST_FRAME_DIRECTORY}/${CAST_DOCUMENT_STEM}${CAST_FRAME_EXTENSION}")
    endif()
endforeach()

add_custom_command(
    OUTPUT ${CAST_FRAME_FILES}
    COMMAND ${PROJECT_NAME}_HelpFrames "${CAST_FRAME_DIRECTORY}" "${CAST_ERASE_FRAME}" ${CAST_DOCUMENT_NAMES}
    DEPENDS ${PROJECT_NAME}_HelpFrames ${CAST_HELP_FILES}
    COMMENT "CAST: help frames"
    VERBATIM
)

set(CAST_HEADER_MODULES_${PROJECT_NAME}_HelpFrames
jam_core
jam_events
jam_data_structures
jam_terminal
jam_model_context_protocol
jam_document
jam_markdown
jam_graphics
jam_web
jam_style
jam_gui_basics
jam_mermaid_diagram
jam_markdown_graphics
jam_tui
)
set(CAST_HEADER_DIRECTORY_${PROJECT_NAME}_HelpFrames "${CMAKE_CURRENT_BINARY_DIR}/jam_header_${PROJECT_NAME}_HelpFrames")
set(CAST_HEADER_INCLUDES_${PROJECT_NAME}_HelpFrames "")
foreach(CAST_HEADER_MODULE IN LISTS CAST_HEADER_MODULES_${PROJECT_NAME}_HelpFrames)
    string(APPEND CAST_HEADER_INCLUDES_${PROJECT_NAME}_HelpFrames "#include <${CAST_HEADER_MODULE}/${CAST_HEADER_MODULE}.h>\n")
endforeach()
file(CONFIGURE
    OUTPUT "${CAST_HEADER_DIRECTORY_${PROJECT_NAME}_HelpFrames}/jam.h"
    CONTENT "#pragma once\n\n${CAST_HEADER_INCLUDES_${PROJECT_NAME}_HelpFrames}\n#if __has_include (<BinaryData.h>)\n#include <BinaryData.h>\n#endif\n"
    @ONLY
)
target_include_directories(${PROJECT_NAME}_HelpFrames PRIVATE "${CAST_HEADER_DIRECTORY_${PROJECT_NAME}_HelpFrames}")
target_precompile_headers(${PROJECT_NAME}_HelpFrames PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:<jam.h$<ANGLE-R>>")
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(${PROJECT_NAME}_HelpFrames PRIVATE "SHELL:-Xclang -fno-pch-timestamp")
endif()

file(GLOB CAST_BINARY_FILES CONFIGURE_DEPENDS
Source/tools.json
)

if(APPLE)
    file(GLOB CAST_SIDECAR_FILES CONFIGURE_DEPENDS
"Resources/macos/${CMAKE_OSX_ARCHITECTURES}/liblldb.dylib"
    )
elseif(WIN32)
    file(GLOB CAST_SIDECAR_FILES CONFIGURE_DEPENDS
"Resources/windows/${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}/dbgeng.dll"
"Resources/windows/${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}/dbghelp.dll"
"Resources/windows/${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}/dbgcore.dll"
"Resources/windows/${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}/symsrv.dll"
    )
endif()

if(NOT CAST_EXECUTABLE)
    find_program(CAST_EXECUTABLE cast REQUIRED)
endif()
set(CAST_BINARY_DATA_DIR_${PROJECT_NAME}_BinaryData "${CMAKE_CURRENT_BINARY_DIR}/jam_binarydata_${PROJECT_NAME}_BinaryData")
add_custom_command(
    OUTPUT "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_BinaryData}/BinaryData.h" "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_BinaryData}/BinaryData.cpp"
    COMMAND "${CAST_EXECUTABLE}" --binary "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_BinaryData}" --namespace=BinaryData --header=BinaryData.h ${CAST_FRAME_FILES} ${CAST_BINARY_FILES} ${CAST_SIDECAR_FILES}
    DEPENDS ${CAST_FRAME_FILES} ${CAST_BINARY_FILES} ${CAST_SIDECAR_FILES}
    COMMENT "CAST: binary data (${PROJECT_NAME}_BinaryData)"
    VERBATIM
)
add_library(${PROJECT_NAME}_BinaryData STATIC "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_BinaryData}/BinaryData.cpp" "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_BinaryData}/BinaryData.h")
target_include_directories(${PROJECT_NAME}_BinaryData PUBLIC "${CAST_BINARY_DATA_DIR_${PROJECT_NAME}_BinaryData}")

target_link_libraries(${PROJECT_NAME} PRIVATE ${PROJECT_NAME}_BinaryData)

include(CheckIPOSupported)

set(CAST_POST_BUILD_DEPENDS $<TARGET_FILE:${PROJECT_NAME}>)

if(APPLE)
    set(CAST_PACK_folder "../Release")
elseif(WIN32)
    set(CAST_PACK_folder "../Release")
endif()
if(APPLE)
    set(CAST_PACK_format "pkg")
elseif(WIN32)
    set(CAST_PACK_format "exe")
endif()
if(APPLE)
    set(CAST_PACK_platform "macOS ${CMAKE_OSX_ARCHITECTURES}")
elseif(WIN32)
    set(CAST_PACK_platform "Windows")
endif()

if(WIN32)
    string(TOLOWER "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}" CAST_PACK_architecture)
    set(CAST_PACK_platform "${CAST_PACK_platform} ${CAST_PACK_architecture}")
endif()

set(CAST_PACK_ARCHIVE "${CMAKE_SOURCE_DIR}/${CAST_PACK_folder}/whatdbg v${PROJECT_VERSION} ${CAST_PACK_platform}.${CAST_PACK_format}")

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    check_ipo_supported(RESULT CAST_IPO_SUPPORTED OUTPUT CAST_IPO_ERROR)

    if(CAST_IPO_SUPPORTED)
        set_target_properties(${PROJECT_NAME} PROPERTIES INTERPROCEDURAL_OPTIMIZATION ON)
        message(STATUS "CAST: LTO enabled")
    else()
        message(WARNING "CAST: LTO not supported — ${CAST_IPO_ERROR}")
    endif()

    if(CAST_SIGN AND APPLE)
        set(CAST_INSTALL_ROOT /opt)
        file(WRITE "${CMAKE_BINARY_DIR}/${PROJECT_NAME}_pkg_scripts/postinstall"
"#!/bin/bash
REAL_USER=$(stat -f \"%Su\" /dev/console)
REAL_HOME=$(eval echo ~$REAL_USER)
sudo -u \"$REAL_USER\" mkdir -p \"$REAL_HOME/.local/bin\"
sudo -u \"$REAL_USER\" ln -sf \"${CAST_INSTALL_ROOT}/${PROJECT_NAME}/${PROJECT_NAME}\" \"$REAL_HOME/.local/bin/${PROJECT_NAME}\"
")
        file(CHMOD "${CMAKE_BINARY_DIR}/${PROJECT_NAME}_pkg_scripts/postinstall" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
        set(CAST_SIGN_STAMP_FILE "${CMAKE_BINARY_DIR}/sign.stamp")
        configure_file("${CMAKE_SOURCE_DIR}/cast/installer/mac/distribution.xml" "${CMAKE_BINARY_DIR}/installer/distribution.xml" @ONLY)
        add_custom_command(OUTPUT "${CAST_SIGN_STAMP_FILE}"
            DEPENDS $<TARGET_FILE:${PROJECT_NAME}>
COMMAND ${CMAKE_STRIP} $<TARGET_FILE:${PROJECT_NAME}>
COMMAND xattr -cr $<TARGET_FILE:${PROJECT_NAME}>
COMMAND codesign --force --options runtime --entitlements "${CMAKE_SOURCE_DIR}/entitlements.plist" --sign "Developer ID Application: Bayu Ardianto \\(9BDSN9TDX3\\)" $<TARGET_FILE:${PROJECT_NAME}>
COMMAND codesign --verify --verbose $<TARGET_FILE:${PROJECT_NAME}>
COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/${PROJECT_NAME}_pkg_root${CAST_INSTALL_ROOT}/${PROJECT_NAME}"
COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${PROJECT_NAME}> "${CMAKE_BINARY_DIR}/${PROJECT_NAME}_pkg_root${CAST_INSTALL_ROOT}/${PROJECT_NAME}/"
COMMAND pkgbuild --root "${CMAKE_BINARY_DIR}/${PROJECT_NAME}_pkg_root${CAST_INSTALL_ROOT}" --install-location "${CAST_INSTALL_ROOT}" --scripts "${CMAKE_BINARY_DIR}/${PROJECT_NAME}_pkg_scripts" --identifier "com.jrengmusic.whatdbg" --version "${PROJECT_VERSION}" "${CMAKE_BINARY_DIR}/${PROJECT_NAME}.pkg"
COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/installer/resources" "${CMAKE_SOURCE_DIR}/${CAST_PACK_folder}"
COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/cast/installer/resources/background.png" "${CMAKE_SOURCE_DIR}/cast/installer/resources/background-dark.png" "${CMAKE_SOURCE_DIR}/LICENSE" "${CMAKE_BINARY_DIR}/installer/resources/"
COMMAND productbuild --distribution "${CMAKE_BINARY_DIR}/installer/distribution.xml" --package-path "${CMAKE_BINARY_DIR}" --resources "${CMAKE_BINARY_DIR}/installer/resources" "${CMAKE_BINARY_DIR}/unsigned.pkg"
COMMAND productsign --sign "Developer ID Installer: Bayu Ardianto \\(9BDSN9TDX3\\)" "${CMAKE_BINARY_DIR}/unsigned.pkg" "${CAST_PACK_ARCHIVE}"
COMMAND xcrun notarytool submit "${CAST_PACK_ARCHIVE}" --keychain-profile "notary" --wait
COMMAND xcrun stapler staple "${CAST_PACK_ARCHIVE}"
COMMAND ${CMAKE_COMMAND} -E touch "${CAST_SIGN_STAMP_FILE}"
            COMMENT "CAST: sign"
        )
        set(CAST_POST_BUILD_DEPENDS "${CAST_SIGN_STAMP_FILE}")
    elseif(CAST_SIGN AND WIN32)
        cmake_host_system_information(RESULT CAST_INSTALLER_KITS_ROOT QUERY WINDOWS_REGISTRY "HKLM/SOFTWARE/Microsoft/Windows Kits/Installed Roots" VALUE KitsRoot10 VIEW 64_32)
        file(GLOB CAST_INSTALLER_KITS_VERSIONS LIST_DIRECTORIES true "${CAST_INSTALLER_KITS_ROOT}bin/10.*")
        list(SORT CAST_INSTALLER_KITS_VERSIONS COMPARE NATURAL ORDER DESCENDING)
        find_program(CAST_INSTALLER_SIGNTOOL signtool PATHS ${CAST_INSTALLER_KITS_VERSIONS} PATH_SUFFIXES x64 NO_DEFAULT_PATH NO_CACHE REQUIRED)
        file(TO_NATIVE_PATH "${CMAKE_SOURCE_DIR}/cast/installer/resources" CAST_INSTALLER_RESOURCES)
        set(CAST_SIGN_STAMP_FILE "${CMAKE_BINARY_DIR}/sign.stamp")
        add_custom_command(OUTPUT "${CAST_SIGN_STAMP_FILE}"
            DEPENDS $<TARGET_FILE:${PROJECT_NAME}>
COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/${CAST_PACK_folder}"
COMMAND makensis "/DARTEFACT=$<SHELL_PATH:$<TARGET_FILE:${PROJECT_NAME}>>" "/DOUTFILE=$<SHELL_PATH:${CAST_PACK_ARCHIVE}>" "/DRESOURCES=${CAST_INSTALLER_RESOURCES}" "/DLICENSE=$<SHELL_PATH:${CMAKE_SOURCE_DIR}/LICENSE>" "/DSIGNTOOL=$<SHELL_PATH:${CAST_INSTALLER_SIGNTOOL}>" "$<SHELL_PATH:${CMAKE_SOURCE_DIR}/cast/installer/win/installer.nsi>"
COMMAND ${CMAKE_COMMAND} -E touch "${CAST_SIGN_STAMP_FILE}"
            COMMENT "CAST: installer"
            VERBATIM
        )
        set(CAST_POST_BUILD_DEPENDS "${CAST_SIGN_STAMP_FILE}")
    endif()
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Release" AND CAST_SIGN)
    set(CAST_POST_BUILD_STAMP_FILE "${CMAKE_BINARY_DIR}/post-build.stamp")
    add_custom_command(OUTPUT "${CAST_POST_BUILD_STAMP_FILE}"
        DEPENDS ${CAST_POST_BUILD_DEPENDS}
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<IF:$<PLATFORM_ID:Windows>,$ENV{USERPROFILE},$ENV{HOME}>/.local/bin"
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${PROJECT_NAME}> "$<IF:$<PLATFORM_ID:Windows>,$ENV{USERPROFILE},$ENV{HOME}>/.local/bin/${PROJECT_NAME}.tmp"
        COMMAND ${CMAKE_COMMAND} -E rm -f "$<IF:$<PLATFORM_ID:Windows>,$ENV{USERPROFILE},$ENV{HOME}>/.local/bin/${PROJECT_NAME}.old"
        COMMAND ${CMAKE_COMMAND} -E touch "$<IF:$<PLATFORM_ID:Windows>,$ENV{USERPROFILE},$ENV{HOME}>/.local/bin/${PROJECT_NAME}${CMAKE_EXECUTABLE_SUFFIX}"
        COMMAND ${CMAKE_COMMAND} -E rename "$<IF:$<PLATFORM_ID:Windows>,$ENV{USERPROFILE},$ENV{HOME}>/.local/bin/${PROJECT_NAME}${CMAKE_EXECUTABLE_SUFFIX}" "$<IF:$<PLATFORM_ID:Windows>,$ENV{USERPROFILE},$ENV{HOME}>/.local/bin/${PROJECT_NAME}.old"
        COMMAND ${CMAKE_COMMAND} -E rename "$<IF:$<PLATFORM_ID:Windows>,$ENV{USERPROFILE},$ENV{HOME}>/.local/bin/${PROJECT_NAME}.tmp" "$<IF:$<PLATFORM_ID:Windows>,$ENV{USERPROFILE},$ENV{HOME}>/.local/bin/${PROJECT_NAME}${CMAKE_EXECUTABLE_SUFFIX}"
        COMMAND ${CMAKE_COMMAND} -E touch "${CAST_POST_BUILD_STAMP_FILE}"
        COMMENT "CAST: post-build"
    )
    add_custom_target(post-build ALL DEPENDS "${CAST_POST_BUILD_STAMP_FILE}")
endif()

message(STATUS "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━")
message(STATUS "CAST: ${PROJECT_NAME} configured")
message(STATUS "Generator: ${CMAKE_GENERATOR}")
message(STATUS "Build directory: ${CMAKE_BINARY_DIR}")
message(STATUS "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━")
