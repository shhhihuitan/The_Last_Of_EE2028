# Building in STM32CubeIDE

This source tree is an STM32CubeIDE/Eclipse managed-build project. Import it using **File → Import → General → Existing Projects into Workspace**, selecting the directory that contains `.project` and `.cproject`.

The project metadata targets the STM32L4S5VITx and uses the `STM32L4S5VITX_FLASH.ld` linker script for the normal Flash build. A RAM linker script is also included. The board/debug launch settings target the B-L4S5I-IOT01A board through ST-LINK/OpenOCD.

After import, select the appropriate build configuration (Debug or Release) and build in the IDE. Connect the B-L4S5I-IOT01A board before launching the debugger. The exact toolchain/OpenOCD path is supplied by the local STM32CubeIDE installation, so it should not be hard-coded into the repository.

The `.ioc` CubeMX project file was not present in the supplied archive. Keep a separate backup of the original `.ioc` if you have it; it is useful for graphical pin/peripheral reconfiguration and code regeneration.
