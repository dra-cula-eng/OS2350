# OS2350

`OS2350` is a Raspberry Pi Pico 2 W firmware that combines:
- Wi-Fi networking (lwIP + DHCP/static fallback)
- USB mass-storage FAT filesystem access
- A remote shell over TCP (`PuTTY` in Raw mode, port `1234`)
- Persistent Wi-Fi configuration
- A proof-of-concept guest app loader that runs flat ARM Thumb-2 binaries from USB

## What This Project Demonstrates

- Boot-time Wi-Fi configuration from embedded `wifi.txt`, with USB override/persistence.
- Remote filesystem operations (`pwd`, `ls`, `cd`, `cat`, `write`, `append`, `edit`, `mkdir`, `rm`).
- Loading and executing a simple RAM guest binary from USB using `run` / `exec`.

## Quick Start (Windows, easiest path)

### 1) Install dependencies

The easiest path is using the Raspberry Pi Pico VS Code extension tooling, which installs:
- ARM GNU Toolchain (`arm-none-eabi-*`)
- CMake
- Ninja
- Pico SDK
- picotool / OpenOCD

If you already use Pico extension defaults, this repo's `.vscode` settings are aligned with:
- `%USERPROFILE%\.pico-sdk\cmake\v3.31.5\bin\cmake.exe`
- `%USERPROFILE%\.pico-sdk\ninja\v1.12.1\ninja.exe`
- `%USERPROFILE%\.pico-sdk\toolchain\14_2_Rel1\bin\arm-none-eabi-gcc.exe`

Optional sanity check:

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\doctor_windows.ps1
```

### 2) Clone

```bash
git clone https://github.com/dra-cula-eng/OS2350.git
cd OS2350
```

### 3) Configure Wi-Fi defaults

Edit `wifi.txt`:

```text
YOUR_WIFI_SSID
YOUR_WIFI_PASSWORD
YOUR_GATEWAY_IP
YOUR_SUBNET_MASK
YOUR_STATIC_IP_OPTIONAL
```

### 4) Build firmware

From project root (one-command helper):

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\build_windows.ps1
```

Manual CMake equivalent:

```bash
cmake -S . -B build -G Ninja ^
  "-DCMAKE_MAKE_PROGRAM=%USERPROFILE%\.pico-sdk\ninja\v1.12.1\ninja.exe" ^
  "-DCMAKE_TOOLCHAIN_FILE=%CD%\pico-sdk\pico_sdk-src\cmake\preload\toolchains\pico_arm_cortex_m33_gcc.cmake" ^
  "-DPICO_TOOLCHAIN_PATH=%USERPROFILE%\.pico-sdk\toolchain\14_2_Rel1"
cmake --build build
```

Output UF2:
- `build/os2350.uf2`

### 5) Flash

- Hold `BOOTSEL`, plug Pico 2 W into USB.
- Drag/drop `build/os2350.uf2` to the mounted `RPI-RP2` drive.

## Runtime Usage

### Connect shell

1. Watch boot logs to get assigned IP.
2. Open PuTTY:
   - Connection type: `Raw`
   - Host: `<pico-ip>`
   - Port: `1234`
3. Prompt should be `OS2350>`.

### Useful shell commands

- `help`
- `pwd`, `cd <dir>`, `ls [dir]`
- `cat <file>`
- `write <file> <line>`
- `append <file> <line>`
- `edit <file>` (finish with line containing only `.`)
- `mkdir <dir>`, `rm <path>`
- `run <file.bin>` / `exec <file.bin>`

## Guest App Example (run binary from USB)

See:
- `examples/hello_os_app/README.md`

Produces:
- `examples/hello_os_app/build/hello_os_app.bin`

Copy that `.bin` to your USB drive, connect to shell, then:

```text
run /examples/hello_os_app/hello_os_app.bin
```

## Wi-Fi Configuration Behavior

- `wifi.txt` is embedded into firmware at build time.
- If a newer `wifi.txt` is present on USB at boot and valid, it is applied and saved to onboard flash.
- Saved settings are reused on later boots.

## License

Apache 2.0 — see `LICENSE`.
