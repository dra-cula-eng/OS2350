/* OS2350 guest blob: Thumb-2 code loaded at OS_GUEST_IMAGE_BASE (see os_guest.h). */

MEMORY {
  RAM (rwx) : ORIGIN = 0x20060100, LENGTH = 130816
}

ENTRY(os_app_main)

SECTIONS {
  .text : {
    *(.text*)
  } > RAM

  .rodata : {
    *(.rodata*)
  } > RAM

  .data : {
    *(.data*)
  } > RAM

  .bss (NOLOAD) : {
    *(.bss*)
    *(COMMON)
  } > RAM
}
