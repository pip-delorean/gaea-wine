# Gaea 3.0 on Linux with Wine/Proton and Heroic

Tested with Gaea 3.0.0.3000 Community, GE-Proton11-7 (proton-cachyos-11.0 behaves the same), and Heroic Games Launcher with umu/pressure-vessel. With these fixes the UI, 3D viewport, GPU HIP previews/renders, license window, and Swarm builds with GPU compute on the AMD Radeon RX 6900 XT work.

## Problems and fixes

| Problem | Cause | Fix |
|---|---|---|
| The 3D viewport never initializes or is black | `GLWpfControl` requires `WGL_NV_DX_interop`, which Proton does not provide | Build patched `GLWpfControl.dll` from upstream 4.3.6 with a framebuffer copy-mode fallback and install it. |
| GPU compute is unavailable | `hipSYCL/rt-backend-hip.dll` imports `amdhip64_7.dll`, which Gaea does not ship | Build and install the Wine HIP 7 shim; it forwards to host ROCm `/opt/rocm/lib/libamdhip64.so.7`. |
| GPU still disappears in Heroic launches | Steam Runtime/pressure-vessel lacks host libraries needed by the ROCm runtime | The HIP shim build bundles `libfmt`, `libglog`, `libnuma`, and `libgflags` beside the Unix shim and resolves them through an `$ORIGIN` RPATH. |
| Builds crash at the Colorize node when the GUI is open | AdaptiveCpp tries to replace a shared `.jit.dll` that the GUI has mapped | Set `ACPP_RT_NO_JIT_CACHE_POPULATION=1` in Heroic's per-game environment, or close the GUI before building. |
| `Gaea.exe -build` waits instead of building | It opens the Swarm Build Runner window and waits for its Execute Build button; standalone `Gaea.Swarm.exe` requires Professional Edition (exit 45 in Community) | Use the Build Runner and click Execute Build. With an activated Professional license, `Gaea.Swarm.exe` should not have this restriction. |
| License/Authorize window crashes with "a major error occurred" | `System.Management` cannot find `.NET Framework v4.0.30319` `wminet_utils.dll` and the `InstallRoot` registry value | Run `license-fix.sh` to install Wine's builtin helper and set the registry value. |

## Setup

Replace `$PREFIX` with your Gaea 3.0 Wine prefix. The commands below use the Heroic default.

```bash
export PREFIX="$HOME/Games/Heroic/Prefixes/Gaea 3.0"
```

### 1. Install Gaea in Heroic

Install Gaea 3.0 through Heroic Games Launcher (sideload it if needed) into a fresh 64-bit Windows 10 prefix using GE-Proton11-7 (or another GE-Proton/Proton 11 runner). Gaea is framework-dependent .NET 10, so install the Microsoft .NET 10 Desktop Runtime (x64) into the same prefix. Verified with 10.0.16.

### 2. Build and install the patched GLWpfControl.dll

Close Gaea first. The build script needs a host .NET SDK, clones upstream GLWpfControl tag 4.3.6, applies the patch, and builds with the assembly identity Gaea expects:

```bash
./scripts/gaea-3/glwpfcontrol/build.sh
./scripts/gaea-3/glwpfcontrol/install.sh "$PREFIX"
```

The installer backs up the original as `GLWpfControl.dll.orig` beside Gaea's `GLWpfControl.dll`. To roll back, copy that backup over `GLWpfControl.dll`.

### 3. Build and install the HIP shim

```bash
./scripts/hip-shim/build.sh
./scripts/hip-shim/install.sh 7 "$PREFIX"
```

The Gaea 3 PE is installed as `amdhip64_7.dll` in the prefix's `system32`. The build also copies the host runtime libraries it needs into `scripts/hip-shim/dist/x86_64-unix`.

### 4. Fix the license window

The host `wine` package provides the builtin `wminet_utils.dll` that GE-Proton lacks. Run with the Wine binary for the Gaea 3 prefix:

```bash
WINE_BIN="$HOME/.local/share/Steam/compatibilitytools.d/GE-Proton11-7-x86_64/files/bin/wine" \
  ./scripts/gaea-3/license-fix.sh "$PREFIX"
```

Adjust the GE-Proton path if yours lives under `~/.steam/root/compatibilitytools.d/` or elsewhere. If the builtin DLL is somewhere else, set `WMINET_DLL=/path/to/wminet_utils.dll`.

### 5. Set Heroic environment variables

In Heroic, open Gaea 3.0's settings, go to the Advanced tab, and add these per-game environment variables. Use absolute paths to this repository:

| Variable | Value |
|---|---|
| `WINEDLLPATH` | `<repo>/scripts/hip-shim/dist` |
| `ACPP_RT_NO_JIT_CACHE_POPULATION` | `1` |

`WINEDLLPATH` is required for the HIP backend to load. The AdaptiveCpp variable prevents the JIT-cache collision when building while the GUI is open. `GAEA_HIP_SHIM_LOG=Z:\path\to\shim.log` is an optional diagnostic.

### 6. Enable the GPU in Gaea

In Gaea's Compute preferences, enable the GPU backend (`AdaptiveCpp/GpuDiscrete/HIP/AMD/AMD Radeon RX 6900 XT/1022`) and keep the CPU backend enabled as fallback. Restart Gaea after changing settings.

### 7. Verify and build

- 3D viewport: open a project. The viewport should render terrain through the copy-mode fallback.
- GPU compute: launch with `-verbose` or check the session log for `Executing ... on device: AMD Radeon RX 6900 XT (HIP)`.
- Swarm build: use the Build Runner helper (it sets `ACPP_RT_NO_JIT_CACHE_POPULATION=1`, `WINEDLLPATH`, and cleans host .NET variables):

```bash
./scripts/gaea-3/run-build-runner.sh 'Z:\path\to\project.terrain'
```

This opens the `Gaea - Swarm Build Runner` window; click Execute Build. Swarm builds are confirmed to work on the AMD Radeon RX 6900 XT: GPU builds complete with zero failed nodes and write `Export.exr`, `Mesher.obj`, and `report.txt`. Set `WINE_BIN`, `PROTON_DIR`, or `GAEA_DIR` if your paths differ from the defaults. Standalone `Gaea.Swarm.exe` is not usable in the Community edition.

## Known limitations

- `Gaea.Swarm.exe` reports that Build Swarm requires Professional Edition and exits with code 45 in Community; use `Gaea.exe -build` and the Build Runner. This should not be an issue if you have an activated Professional license.
- CPU and GPU builds produce numerically different color `Export.exr` files (about 0.02 RMS in testing), while `Mesher.obj` is identical. Both complete with zero failed nodes.
- The AdaptiveCpp override leaves harmless `*.jit.tmp.*.dll` files in the app's `jit-cache` directory; they can be deleted at any time.
