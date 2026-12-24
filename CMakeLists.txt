cmake_minimum_required(VERSION 3.16)
project(VK_LAYER_SPOOF_DYNREND LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(Vulkan REQUIRED)

add_library(spoof_dynrend SHARED main.c)

target_include_directories(spoof_dynrend PRIVATE ${Vulkan_INCLUDE_DIRS})

set_target_properties(spoof_dynrend PROPERTIES
    OUTPUT_NAME "spoof_dynrend"
)

if(WIN32)
    target_compile_definitions(spoof_dynrend PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

if(NOT DEFINED VK_LAYER_INSTALL_DIR)
    if(CMAKE_HOST_WIN32)
        if(NOT DEFINED ENV{APPDATA} OR "$ENV{APPDATA}" STREQUAL "")
            message(FATAL_ERROR "APPDATA is not set; pass -DVK_LAYER_INSTALL_DIR=... explicitly")
        endif()
        file(TO_CMAKE_PATH "$ENV{APPDATA}/Vulkan/implicit_layer.d" VK_LAYER_INSTALL_DIR)
    elseif(CMAKE_HOST_UNIX)
        if(DEFINED ENV{XDG_DATA_HOME} AND NOT "$ENV{XDG_DATA_HOME}" STREQUAL "")
            set(_xdg_data_home "$ENV{XDG_DATA_HOME}")
        elseif(DEFINED ENV{HOME} AND NOT "$ENV{HOME}" STREQUAL "")
            set(_xdg_data_home "$ENV{HOME}/.local/share")
        else()
            message(FATAL_ERROR "Neither XDG_DATA_HOME nor HOME is set; pass -DVK_LAYER_INSTALL_DIR=... explicitly")
        endif()
        set(VK_LAYER_INSTALL_DIR "${_xdg_data_home}/vulkan/implicit_layer.d")
    endif()
endif()

if(WIN32)
    set(VK_LAYER_LIB_FILE "spoof_dynrend.dll")
else()
    set(VK_LAYER_LIB_FILE "libspoof_dynrend.so")
endif()

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/VK_LAYER_SPOOF_DYNREND.json.in"
    "${CMAKE_CURRENT_BINARY_DIR}/VK_LAYER_SPOOF_DYNREND.json"
    @ONLY
)

install(TARGETS spoof_dynrend
    LIBRARY DESTINATION "${VK_LAYER_INSTALL_DIR}"
    RUNTIME DESTINATION "${VK_LAYER_INSTALL_DIR}"
)

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/VK_LAYER_SPOOF_DYNREND.json"
    DESTINATION "${VK_LAYER_INSTALL_DIR}"
)

message(STATUS "VK_LAYER_SPOOF_DYNREND will be installed to: ${VK_LAYER_INSTALL_DIR}")
message(STATUS "  library: ${VK_LAYER_LIB_FILE}")
message(STATUS "  manifest: ${VK_LAYER_INSTALL_DIR}/VK_LAYER_SPOOF_DYNREND.json")
