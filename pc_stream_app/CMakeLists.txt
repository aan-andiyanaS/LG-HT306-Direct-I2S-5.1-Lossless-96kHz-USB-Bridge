cmake_minimum_required(VERSION 3.20)
project(ht306_desktop_app C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

# ==============================================================================
# Target: ht306_desktop_app (Native C++ WebView2 Desktop Application)
# ==============================================================================
set(DESKTOP_APP_SOURCES
    src/main_webview.cpp
    src/app_state.cpp
    src/audio_capture.cpp
    src/usb_transport.cpp
    src/audio_endpoint_helper.cpp
    src/audio_policy_manager.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../firmware/src/lossless_codec.c
)

if(WIN32)
    enable_language(RC)
    list(APPEND DESKTOP_APP_SOURCES resources/ht306.rc)
endif()

add_executable(ht306_desktop_app WIN32
    ${DESKTOP_APP_SOURCES}
)

target_include_directories(ht306_desktop_app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/build/native/include
    ${CMAKE_CURRENT_LIST_DIR}/../firmware/include
)

target_compile_definitions(ht306_desktop_app PRIVATE
    WEBVIEW_BUILD=1
    WEBVIEW_MSWEBVIEW2_BUILTIN_IMPL=1
)

target_link_libraries(ht306_desktop_app PRIVATE
    ole32
    oleaut32
    shlwapi
    version
    dwmapi
    winmm
    avrt
    setupapi
    winusb
    shell32
    ksuser
    uuid
)

if(MSVC)
    target_compile_options(ht306_desktop_app PRIVATE /O2 /W3)
else()
    target_compile_options(ht306_desktop_app PRIVATE -O3 -Wall)
    target_link_options(ht306_desktop_app PRIVATE -static-libgcc -static-libstdc++)
endif()

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tools/bundle_ui.py)
    add_custom_target(bundle_ui
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bundle_ui.py --inline-scripts
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:ht306_desktop_app>/ui
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/ui/index.html
            $<TARGET_FILE_DIR:ht306_desktop_app>/ui/index.html
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Assembling modular UI views and scripts into self-contained index.html"
    )
    add_dependencies(ht306_desktop_app bundle_ui)
else()
    message(WARNING "Python3 not found or bundle_ui.py missing; ui/index.html will not be re-bundled.")
endif()

add_custom_command(TARGET ht306_desktop_app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:ht306_desktop_app>/ui
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/ui/index.html
        $<TARGET_FILE_DIR:ht306_desktop_app>/ui/index.html
)

# ==============================================================================
# Target: test_audio_rate_dsp (Host Unit Tests for DSP, 7.1/4.0, Polyphase LUT, & 24-bit Codec)
# ==============================================================================
enable_testing()

add_executable(test_audio_rate_dsp
    tests/test_audio_rate_dsp.cpp
    src/app_state.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../firmware/src/lossless_codec.c
)

target_include_directories(test_audio_rate_dsp PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_LIST_DIR}/../firmware/include
)

if(MSVC)
    target_compile_options(test_audio_rate_dsp PRIVATE /O2 /W3)
else()
    target_compile_options(test_audio_rate_dsp PRIVATE -O3 -Wall -Wextra)
    target_link_options(test_audio_rate_dsp PRIVATE -static-libgcc -static-libstdc++)
endif()

add_test(NAME AudioRateDspTests COMMAND test_audio_rate_dsp)
