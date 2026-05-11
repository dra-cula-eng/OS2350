Param()

$ErrorActionPreference = "Stop"

function Test-Tool($Path, $Label) {
    if (Test-Path $Path) {
        Write-Host "[OK] $Label -> $Path"
    } else {
        Write-Host "[MISSING] $Label expected at: $Path"
    }
}

$root = (Resolve-Path "$PSScriptRoot\..").Path
$user = $env:USERPROFILE

$cmake = "$user\.pico-sdk\cmake\v3.31.5\bin\cmake.exe"
$ninja = "$user\.pico-sdk\ninja\v1.12.1\ninja.exe"
$gcc = "$user\.pico-sdk\toolchain\14_2_Rel1\bin\arm-none-eabi-gcc.exe"
$objcopy = "$user\.pico-sdk\toolchain\14_2_Rel1\bin\arm-none-eabi-objcopy.exe"
$sdk = "$root\pico-sdk\pico_sdk-src"
$toolchainFile = "$sdk\cmake\preload\toolchains\pico_arm_cortex_m33_gcc.cmake"

Write-Host "OS2350 dependency doctor (Windows)"
Test-Tool $cmake "CMake"
Test-Tool $ninja "Ninja"
Test-Tool $gcc "ARM GCC"
Test-Tool $objcopy "ARM objcopy"
Test-Tool $sdk "Pico SDK checkout"
Test-Tool $toolchainFile "Pico toolchain file"

Write-Host ""
Write-Host "If missing, install/configure with Raspberry Pi Pico VS Code extension."
