# Gaea 2.0 and 3.0 on Linux with Wine

An unofficial guide and helper scripts for running QuadSpinner Gaea 2.0 and 3.0 under Wine/Proton on Linux. Both guides cover the 3D viewport and Radeon GPU compute through HIP for previews and Swarm builds.

The guides are written with Heroic Games Launcher in mind because it is a convenient GUI program for managing Wine prefixes, runners, and per-game environment variables. Heroic is not strictly necessary; any setup that provides an equivalent 64-bit Windows 10 Wine/Proton prefix and environment works.

I suggest pointing your own AI agent at this guide so it can make any adjustments needed for your specific hardware and software configuration, such as paths, runner versions, or GPU backend identifiers.

Tested on Arch-based Linux (CachyOS), AMD Radeon RX 6900 XT, Mesa RADV, ROCm HIP 7.17 (`hip-runtime-amd`), and Heroic Games Launcher.

## Read this first

1. This is not officially supported by QuadSpinner. I make no guarantees that it will work, offer no support, and provide this only as a helpful guide so people know it is possible under certain circumstances.
2. This in no way circumvents any licensing requirements. A valid Gaea license is still required to use the software.
3. I am in no way affiliated with QuadSpinner.
4. This guide and its patches were entirely AI generated (specifically DeepSeek V4.1 Flash 1214).

## Guides

- [Gaea 2.0 guide](gaea-2.md)
- [Gaea 3.0 guide](gaea-3.md)

## What is included

This repository contains guides and helper scripts only. It ships no patched DLLs, prebuilt tools, or other binary artifacts. Every workaround is built locally from source or applied to a Wine prefix by the scripts.

The Gaea 3.0 viewport fix replaces one bundled file in the Gaea install, `GLWpfControl.dll`, and backs up the original first. All other fixes live in the Wine prefix, Heroic environment variables, or helper libraries.

## Common prerequisites

- An AMD GPU supported by the host ROCm HIP runtime (tested with RX 6900 XT / gfx1030).
- Arch packages: `hip-runtime-amd`, `base-devel`, `mingw-w64-gcc`, `wine`, `git`, `curl`.
- Gaea 3.0 only: host `dotnet-sdk` (10.x) to build `GLWpfControl.dll`, and the Microsoft .NET 10 Desktop Runtime (x64) installed inside the Gaea 3.0 prefix.
- Heroic Games Launcher (recommended for the walkthroughs, but not required) with Gaea 2.0 and/or 3.0 installed, each in a 64-bit Windows 10 prefix. The guides assume the default paths `~/Games/Heroic/Prefixes/Gaea 2.0` and `~/Games/Heroic/Prefixes/Gaea 3.0`.
- A valid Gaea license.

## Helper scripts

| Path | Purpose |
|---|---|
| `scripts/hip-shim/` | Builds `amdhip64_6.dll` (Gaea 2) and `amdhip64_7.dll` (Gaea 3) Wine HIP shims and installs one into a prefix. Shared by both guides. |
| `scripts/gaea-2/prefix-fixes.sh` | Prefix fonts, WPF acceleration, builtin OpenCL, and NVIDIA helper overrides. |
| `scripts/gaea-2/viewport-dpi/` | Applies or reverts the DPI compatibility flag that lets the Unity viewport attach. |
| `scripts/gaea-2/wine-viewport-input/` | Patches and builds Wine 11.23 so viewport pan, zoom, and wheel work after main-window focus changes. |
| `scripts/gaea-2/sigguard/` | Builds the `LD_PRELOAD` signal-stack guard that prevents GPU Swarm deadlocks. |
| `scripts/gaea-2/run-swarm.sh` | Runs `Gaea.Swarm.exe` with the GPU shim, signal guard, and required environment. |
| `scripts/gaea-2/activate.sh` | Calls `Gaea.exe -activate <key>` through the Gaea 2 Wine environment when the GUI license dialog fails. |
| `scripts/gaea-3/glwpfcontrol/` | Builds the patched `GLWpfControl.dll` from upstream source and installs it with a backup. |
| `scripts/gaea-3/license-fix.sh` | Installs Wine's builtin WMI helper and sets the registry value needed by the license window. |
| `scripts/gaea-3/run-build-runner.sh` | Launches `Gaea.exe -build` with the required environment for the Swarm Build Runner. |
