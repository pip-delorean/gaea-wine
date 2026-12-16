# Gaea 2.0 on Linux with Wine and Heroic

Tested with Gaea 2.3.1.0 Community, Wine 11.23, and Heroic Games Launcher. With these fixes the UI, Unity 3D viewport, GPU HIP previews/renders, and GPU `Gaea.Swarm.exe` builds work.

## Problems and fixes

| Problem | Cause | Fix |
|---|---|---|
| WPF text renders poorly | Wine's default font substitutes | `prefix-fixes.sh` sets Wine font replacements. |
| WPF rendering glitches | WPF hardware acceleration under Wine | `prefix-fixes.sh` sets `DisableHWAcceleration=1`. |
| OpenCL/NVIDIA helper probes misbehave | App-local vendor OpenCL and NVAPI probes | `prefix-fixes.sh` forces Wine's builtin OpenCL and disables NVAPI for `Gaea.Nv.exe`; Heroic sets DXVK NVAPI variables. |
| 3D viewport pane is black | Wine rejects cross-process `SetParent` when `Gaea.exe` and `Gaea.Viewport.exe` use different DPI awareness | `viewport-dpi/apply.sh` sets `gaea.viewport.exe` to `~ HIGHDPIAWARE`; restart Gaea. |
| Right-drag pan, middle-drag zoom, and wheel stop working after clicking the main UI | Stock Wine does not focus the embedded Unity window or deliver its raw input while the main window is active | Build patched Wine 11.23 with `wine-viewport-input/build-wine.sh` and select it in Heroic. |
| GPU compute is unavailable | Gaea 2's HIP backend imports `amdhip64_6.dll`, which is not shipped | Build and install the Wine HIP shim; it forwards to host ROCm `/opt/rocm/lib/libamdhip64.so.7`. |
| Heroic launch does not offer the GPU | `WINEDLLPATH` is not passed to the launch | Add `WINEDLLPATH` to Heroic's per-game environment. |
| GPU Swarm build hangs before kernels run | ROCm's `libLLVM.so` replaces Wine's alternate signal stack, breaking CoreCLR GC suspension | Build the `sigguard.so` preload library and add it to `LD_PRELOAD` in Heroic. |

## Setup

Replace `$PREFIX` with your Gaea 2.0 Wine prefix. The commands below use the Heroic default.

```bash
export PREFIX="$HOME/Games/Heroic/Prefixes/Gaea 2.0"
```

### 1. Install Gaea in Heroic

Install Gaea 2.0 through Heroic Games Launcher (sideload it if needed) into a fresh 64-bit Windows 10 prefix. Keep DXVK enabled.

### 2. Build and install the helper libraries

```bash
./scripts/hip-shim/build.sh
./scripts/hip-shim/install.sh 6 "$PREFIX"
./scripts/gaea-2/sigguard/build.sh
```

The script builds both HIP shim versions into `scripts/hip-shim/dist/`. The Gaea 2 PE is installed as `amdhip64_6.dll` in the prefix's `system32`.

### 3. Apply the prefix fixes

Close Gaea first. Run these with the Wine prefix selected (`WINE_BIN` defaults to `wine` in `PATH`; set it if you want a specific Wine binary):

```bash
WINEPREFIX="$PREFIX" ./scripts/gaea-2/prefix-fixes.sh
WINEPREFIX="$PREFIX" ./scripts/gaea-2/viewport-dpi/apply.sh
```

Revert the DPI flag with `WINEPREFIX="$PREFIX" ./scripts/gaea-2/viewport-dpi/revert.sh`.

### 4. Optional: build patched Wine for viewport input

Under stock Wine the viewport renders and left-drag rotates, but right-drag pan, middle-drag zoom, and wheel zoom fail after focus returns to the main window. Build the patched Wine 11.23 runtime:

```bash
./scripts/gaea-2/wine-viewport-input/build-wine.sh
```

This builds from Wine 11.23 source into `~/.local/share/gaea-wine/wine-11.23-viewport-input/` and creates `bin/wine` and `bin/wineserver`. It needs Wine's usual build dependencies (flex, bison, pkgconf, and the library development headers). In Heroic, add that `bin/wine` as a custom Wine version and select it for Gaea 2.0, then restart Heroic. You can skip this step if you accept the stock input limitation.

### 5. Set Heroic environment variables

In Heroic, open Gaea 2.0's settings, go to the Advanced tab, and add these per-game environment variables. Use absolute paths to this repository:

| Variable | Value |
|---|---|
| `WINEDLLPATH` | `<repo>/scripts/hip-shim/dist` |
| `LD_PRELOAD` | `<repo>/scripts/gaea-2/sigguard/dist/sigguard.so` |
| `DXVK_ENABLE_NVAPI` | `1` |
| `DXVK_NVAPI_ALLOW_OTHER_DRIVERS` | `1` |

`WINEDLLPATH` is required for the HIP backend to load. `LD_PRELOAD` is required for GPU-enabled Swarm builds. Do not add `DOTNET_gcServer=0`; disabling server GC is not a GPU fix.

### 6. Enable the GPU in Gaea

In Gaea, open the Compute preferences and enable both the CPU backend and the `AMD Radeon RX 6900 XT` HIP device. The device benchmark can show `Unknown` because its WMI query fails under Wine; that does not prevent enabling or using the backends. Restart Gaea after changing settings.

### 7. Verify

- 3D viewport: open a project. Terrain should render in the viewport. Test left-drag rotate, right-drag pan, middle-drag zoom, and wheel zoom both after clicking the graph area and directly from the viewport.
- GPU compute: run a preview or render. In the Gaea log (verbose or session log), terrain nodes should report `Executing ... on device: AMD Radeon RX 6900 XT (HIP)`.
- Swarm build: use the helper script (it sets the shim, guard, DXVK variables, and unsets host .NET paths):

```bash
./scripts/gaea-2/run-swarm.sh \
  --Filename 'C:\users\<user>\Documents\Gaea\Projects\project.terrain' \
  --buildpath 'C:\users\<user>\Documents\Gaea\Builds\out' \
  --resolution 1024 --ignorecache --silent --verbose
```

Set `WINE_BIN` or `GAEA_DIR` in the environment if you want a different Wine binary or Gaea install path. `GAEA_HIP_SHIM_LOG` and `SIGGUARD_LOG` are optional diagnostics for tracing HIP calls and preserved signal stacks.

## License activation

Gaea 2's GUI licensing dialogs don't always work cleanly under Wine. The Manage License key-entry path can fail with `System.InvalidCastException: Specified cast is not valid.` The CLI form `Gaea.exe -activate <key>` bypasses that dialog and talks to the license server directly. `scripts/gaea-2/activate.sh` runs that command with the Gaea 2 prefix and the same shim, signal guard, and environment variables used in the Heroic setup:

```bash
./scripts/gaea-2/activate.sh 'XXXX-XXXX-XXXX-XXXX'
```

Close Gaea first. Set `WINE_BIN`, `WINEPREFIX`, or `GAEA_DIR` if your paths differ from the defaults. The script requires the HIP shim and signal guard from step 2, and the key appears in the process list while Gaea runs.

> **Note:** Repeated failed activation attempts can get your IP address blocked by the license server. Run the script only with your real key, and don't retry it in a loop.

## Known limitations

- GPU and CPU builds can differ slightly in color output (for example `Export.exr`) due to floating-point backend differences.
- Without the signal guard, GPU-enabled `Gaea.Swarm.exe` hangs before launching HIP kernels.
- On a fresh Untitled project the lower node graph area can appear white or unpainted under Wine; loading an existing project renders it normally.
- The viewport input patch is tied to Wine 11.23. Rebuilding Wine later requires reapplying the patch and updating Heroic's custom Wine path.
