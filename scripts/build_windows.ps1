Param(
    [string]$BuildType = "RelWithDebInfo"
)

$ErrorActionPreference = "Stop"

$root = (Resolve-Path "$PSScriptRoot\..").Path
$buildDir = Join-Path $root "build"

$cmake = "$env:USERPROFILE\.pico-sdk\cmake\v3.31.5\bin\cmake.exe"
$ninja = "$env:USERPROFILE\.pico-sdk\ninja\v1.12.1\ninja.exe"
$toolchainPath = "$env:USERPROFILE\.pico-sdk\toolchain\14_2_Rel1"
$toolchainFile = Join-Path $root "pico-sdk\pico_sdk-src\cmake\preload\toolchains\pico_arm_cortex_m33_gcc.cmake"

if (!(Test-Path $cmake)) { throw "Missing CMake: $cmake" }
if (!(Test-Path $ninja)) { throw "Missing Ninja: $ninja" }
if (!(Test-Path $toolchainFile)) { throw "Missing toolchain file: $toolchainFile" }

New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
Push-Location $buildDir

& $cmake -G Ninja `
  "-DCMAKE_MAKE_PROGRAM=$ninja" `
  "-DCMAKE_BUILD_TYPE=$BuildType" `
  "-DCMAKE_TOOLCHAIN_FILE=$toolchainFile" `
  "-DPICO_TOOLCHAIN_PATH=$toolchainPath" `
  ..
if ($LASTEXITCODE -ne 0) { throw "Configure failed." }

& $cmake --build . --parallel
if ($LASTEXITCODE -ne 0) { throw "Build failed." }

Pop-Location

Write-Host "Build complete: $buildDir\os2350.uf2"
