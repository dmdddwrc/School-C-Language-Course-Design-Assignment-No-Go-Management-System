cmake_minimum_required(VERSION 3.16)

project(nogo_manager LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(CTest)

option(NOGO_BUILD_GUI "Build the optional Win32 graphical interface (Windows only)" OFF)

function(nogo_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    endif()
endfunction()

# 核心库只依赖 C 标准库；界面层中的 UTF-8 控制台设置是可选的平台适配。
# 默认构建不依赖任何图形库；可选的 Win32 图形界面作为独立目标链接本库。
add_library(nogo_core STATIC
    src/model.c
    src/index.c
    src/manager.c
    src/storage.c
    src/ui.c
)
target_include_directories(nogo_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
nogo_enable_warnings(nogo_core)

add_executable(nogo src/main.c)
target_link_libraries(nogo PRIVATE nogo_core)
nogo_enable_warnings(nogo)

if(NOGO_BUILD_GUI)
    if(NOT WIN32)
        message(FATAL_ERROR "NOGO_BUILD_GUI is only supported on Windows.")
    endif()
    add_executable(nogo_gui WIN32 src/gui_win32.c)
    target_link_libraries(nogo_gui PRIVATE nogo_core comctl32 gdi32 user32)
    nogo_enable_warnings(nogo_gui)
endif()

if(BUILD_TESTING)
    add_executable(nogo_tests
        tests/test_support.c
        tests/test_main.c
        tests/test_model.c
        tests/test_manager.c
        tests/test_storage.c
        tests/test_index.c
        tests/test_ui.c
    )
    target_link_libraries(nogo_tests PRIVATE nogo_core)
    target_include_directories(nogo_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests
    )
    nogo_enable_warnings(nogo_tests)

    add_test(NAME nogo_unit_tests COMMAND nogo_tests)
    set_tests_properties(nogo_unit_tests PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        TIMEOUT 30
    )

    find_program(POWERSHELL_EXECUTABLE NAMES pwsh powershell)
    if(POWERSHELL_EXECUTABLE)
        add_test(NAME nogo_console_roundtrip
            COMMAND "${POWERSHELL_EXECUTABLE}" -NoProfile -ExecutionPolicy Bypass
                    -File "${CMAKE_CURRENT_SOURCE_DIR}/tests/console_roundtrip.ps1"
                    "$<TARGET_FILE:nogo>"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/players.txt"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/games.txt"
                    "${CMAKE_CURRENT_BINARY_DIR}/console_roundtrip_data"
        )
        set_tests_properties(nogo_console_roundtrip PROPERTIES
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
            TIMEOUT 30
        )

        if(TARGET nogo_gui)
            add_test(NAME nogo_gui_smoke
                COMMAND "${POWERSHELL_EXECUTABLE}" -NoProfile -ExecutionPolicy Bypass
                        -File "${CMAKE_CURRENT_SOURCE_DIR}/tests/gui_smoke.ps1"
                        -Exe "$<TARGET_FILE:nogo_gui>"
                        -Players "${CMAKE_CURRENT_SOURCE_DIR}/tests/players.txt"
                        -Games "${CMAKE_CURRENT_SOURCE_DIR}/tests/games.txt"
                        -WorkDir "${CMAKE_CURRENT_BINARY_DIR}/gui_smoke_data"
            )
            set_tests_properties(nogo_gui_smoke PROPERTIES
                WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
                TIMEOUT 30
            )

            add_test(NAME nogo_gui_add_smoke
                COMMAND "${POWERSHELL_EXECUTABLE}" -NoProfile -ExecutionPolicy Bypass
                        -File "${CMAKE_CURRENT_SOURCE_DIR}/tests/gui_add_smoke.ps1"
                        -Exe "$<TARGET_FILE:nogo_gui>"
                        -Players "${CMAKE_CURRENT_SOURCE_DIR}/tests/players.txt"
                        -Games "${CMAKE_CURRENT_SOURCE_DIR}/tests/games.txt"
                        -WorkDir "${CMAKE_CURRENT_BINARY_DIR}/gui_add_smoke_data"
            )
            set_tests_properties(nogo_gui_add_smoke PROPERTIES
                WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
                TIMEOUT 30
            )
        endif()
    endif()
endif()
