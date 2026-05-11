# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
cmake_minimum_required(VERSION 3.13)

set(CMAKE_SUPPRESS_REGENERATION TRUE)

# Force fetch SDK v2.0+ from git because v1.5.1 doesn't support Pico 2 W
set(ENV{PICO_SDK_PATH} "")
set(PICO_SDK_FETCH_FROM_GIT OFF CACHE BOOL "" FORCE)
set(PICO_SDK_FETCH_FROM_GIT_TAG "a1438df" CACHE STRING "" FORCE)
set(PICO_SDK_PATH ${CMAKE_CURRENT_LIST_DIR}/pico-sdk/pico_sdk-src CACHE PATH "" FORCE)
set(PICO_SDK_FETCH_FROM_GIT_PATH ${CMAKE_CURRENT_LIST_DIR}/pico-sdk CACHE FILEPATH "" FORCE)
set(PICO_BOARD pico2_w CACHE STRING "Board type" FORCE)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON CACHE BOOL "" FORCE)

include(pico_sdk_import.cmake)

project(os2350 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

# Define FatFs path based on the downloaded SDK
set(TUSB_FATFS_DIR ${PICO_SDK_PATH}/lib/tinyusb/lib/fatfs/source)

add_executable(os2350
    main.c
    kernel.c
    tcp_server.c
    cli.c
    vfs_path.c
    os_user_exec.c
    config_store.c
    usb_fs.c
    ${PICO_SDK_PATH}/lib/tinyusb/lib/fatfs/source/ff.c
    ${PICO_SDK_PATH}/lib/tinyusb/lib/fatfs/source/ffsystem.c
    ${PICO_SDK_PATH}/lib/tinyusb/lib/fatfs/source/ffunicode.c
)

# Embed wifi.txt as binary data using objcopy (CMAKE_OBJCOPY is often unset on Windows ARM GCC)
get_filename_component(_pico_gcc_dir "${CMAKE_C_COMPILER}" DIRECTORY)
set(_wifi_objcopy_names arm-none-eabi-objcopy)
if(CMAKE_OBJCOPY)
    list(PREPEND _wifi_objcopy_names "${CMAKE_OBJCOPY}")
endif()
find_program(PICO_OBJCOPY
    NAMES ${_wifi_objcopy_names}
    HINTS "${_pico_gcc_dir}"
    DOC "GNU objcopy for embedding wifi.txt")
if(NOT PICO_OBJCOPY)
    message(FATAL_ERROR "Could not find arm-none-eabi-objcopy (needed to embed wifi.txt). Install ARM GNU toolchain or set CMAKE_OBJCOPY.")
endif()

set(WIFI_OBJ ${CMAKE_CURRENT_BINARY_DIR}/wifi_txt.o)
add_custom_command(
    OUTPUT ${WIFI_OBJ}
    COMMAND ${PICO_OBJCOPY} -I binary -O elf32-littlearm -B arm wifi.txt ${WIFI_OBJ}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/wifi.txt
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

add_custom_target(wifi_txt_binary ALL DEPENDS ${WIFI_OBJ})

# Add the embedded object to the target
target_sources(os2350 PRIVATE ${WIFI_OBJ})
add_dependencies(os2350 wifi_txt_binary)

# USB serial is disabled because the Pico is running in USB host mode for the flash drive.
# Keep UART enabled so boot messages remain visible during development.
pico_enable_stdio_usb(os2350 0)
pico_enable_stdio_uart(os2350 1)

# Add our project directory to include paths
target_include_directories(os2350 PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
    ${PICO_SDK_PATH}/lib/tinyusb/lib/fatfs/source
)

target_link_libraries(os2350
    pico_stdlib
    pico_cyw43_arch_lwip_threadsafe_background
    pico_lwip
    hardware_gpio
    hardware_flash
    hardware_sync
    tinyusb_host
    tinyusb_board
)

target_compile_definitions(os2350 PRIVATE
    PICO_CYW43_ARCH_DEBUG_ENABLED=1
)

# Bypass host build tools which fail without a Windows C++ compiler
pico_set_linker_script(os2350 ${CMAKE_CURRENT_SOURCE_DIR}/link/os2350_memmap.ld)
pico_add_extra_outputs(os2350)
