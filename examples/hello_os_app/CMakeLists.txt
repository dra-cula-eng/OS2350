cmake_minimum_required(VERSION 3.16)

# Cross compile: bypass host Windows link try_compile
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Stand-alone guest (flat .bin): no Pico SDK bootstrap.
project(hello_os_guest C)

set(APP hello_os_app)
add_executable(${APP}.elf main.c)

set(GUEST_COMMON_FLAGS
    -mcpu=cortex-m33
    -mthumb
    -mfloat-abi=softfp
    -mfpu=fpv5-sp-d16
    -ffunction-sections
    -fdata-sections
    -ffreestanding
    -fno-builtin
    -Wall
)

target_compile_options(${APP}.elf PRIVATE ${GUEST_COMMON_FLAGS})

target_include_directories(${APP}.elf PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)

set(LD_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/hello_guest.ld)

get_filename_component(_arm_gcc_bin "${CMAKE_C_COMPILER}" DIRECTORY)
find_program(APP_OBJCOPY NAMES arm-none-eabi-objcopy HINTS ${_arm_gcc_bin} REQUIRED)

target_link_options(${APP}.elf PRIVATE
    ${GUEST_COMMON_FLAGS}
    -T${LD_SCRIPT}
    -nostartfiles
    -nostdlib
    LINKER:--gc-sections
)

target_link_libraries(${APP}.elf PRIVATE gcc)

add_custom_command(TARGET ${APP}.elf POST_BUILD
    COMMAND ${APP_OBJCOPY} -O binary $<TARGET_FILE:${APP}.elf> $<TARGET_FILE_DIR:${APP}.elf>/${APP}.bin
    COMMENT "objcopy → ${APP}.bin"
)
