## Hello guest (OS2350 USB executable)

Builds a small flat **ARM Thumb-2** image that OS2350 copies from the USB stick into RAM and runs (`run` / `exec` commands over TCP).

### Prerequisites

Arm GNU toolchain (same family as Pico: `arm-none-eabi-gcc`, `objcopy`). If you use the Raspberry Pi Pico VS Code toolchain, compilers live under `%USERPROFILE%\\.pico-sdk\\toolchain\\14_2_Rel1\\bin\\`.

### Build

Configure with Ninja (example Windows path — adjust yours):

```text
cmake -S . -B build -G Ninja "-DCMAKE_MAKE_PROGRAM=%USERPROFILE%\.pico-sdk\ninja\v1.12.1\ninja.exe" "-DCMAKE_C_COMPILER=%USERPROFILE%\.pico-sdk\toolchain\14_2_Rel1\bin\arm-none-eabi-gcc.exe"
cmake --build build
```

Output: **`build/hello_os_app.bin`**

### Copy to the USB volume

Put the binary where you want on the FAT drive that the Pico mounts, for example:

- `examples/hello_os_app/hello_os_app.bin`

### Run from PuTTY (raw TCP)

1. Connect on port **1234** (same IP as firmware provides).
2. Use `pwd`, `ls`, `cd examples/hello_os_app` (if you used that folder).
3. Run:

```text
run hello_os_app.bin
```

(or `exec` — same.)

You should see a `(guest)` line and **`ipc:`** showing the greeting string copied into the IPC buffer before the binary returns.

### Limitations

- No loader/ELF ABI: guests must match the Cortex-M33 ABI, link address **0x20060100**, and use **Tiny** Thumb entry (`run` jumps with the Thumb LSBit set).
- No OS services beyond the IPC scratch area at **0x20060000** (see `os_guest.h`).
