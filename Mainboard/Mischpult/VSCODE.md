# VS Code AVR build and debug

Open this `Mischpult` folder as the VS Code workspace. The build tasks use the
AVR GCC 5.4.0 toolchain and XMEGAA device pack installed with Microchip Studio
7. If they are installed elsewhere, set `AVR_TOOLCHAIN_PATH` and
`AVR_DFP_PATH` to the corresponding installation directories.

- Build outputs are written to `.vscode-build/Debug` and
  `.vscode-build/Release`, separate from the legacy Microchip Studio outputs.
- `Ctrl+Shift+B` builds the Debug configuration; select `Build AVR (Release)`
  from **Tasks: Run Task** for a release build.
- **Run and Debug** builds, flashes, and starts GDB for the JTAGICE mkII.
  The flash and debugger tasks use the JTAG interface configured by the
  original project. Connect the debugger and target before starting.
- The debug workflow requires `avarice` on `PATH`. AVaRICE is not included
  with Microchip Studio and is not installed on this machine. Install a
  Windows/Cygwin-compatible AVaRICE build before using the debug launch
  configuration. `atprogram` is already installed and is used by the flash
  task.

The AVR toolchain and device-pack paths in `.vscode/launch.json`,
`.vscode/c_cpp_properties.json`, and the flash task may also need updating if
Microchip Studio is installed in a different location.
