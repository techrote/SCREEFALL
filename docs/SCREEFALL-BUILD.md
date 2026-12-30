# Build and development

The first standalone native game is available below; these original commands build the retained Granularity simulator.

## Windows x64 prerequisites

- Git and recursive submodules for GLFW, Dear ImGui, Imath and Alembic (all existing source URLs are absolute).
- Visual Studio 2022 Desktop development with C++, Windows SDK, CMake 3.29+, Ninja, Vulkan SDK with `glslc`, current GPU driver.
- NVIDIA: CUDA Toolkit 13.2, with `CUDA_PATH_V13_2` set for the supplied scripts. For AMD: AMD HIP SDK / ROCm for Windows 7+ and `HIP_PATH`, via the separate AMD build directory.

```powershell
git clone --recurse-submodules https://github.com/techrote/SCREEFALL.git
cd SCREEFALL
```

`build.bat` uses the stock local **SM 89** default. Use [the upstream release build commands](SOURCE.txt) for their tested multi-arch list (including SM 75), or configure a **fresh** single-architecture directory from a VS 2022 x64 Developer PowerShell on the GTX 1650 Super:

```powershell
cmake -S . -B build-sm75 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_ARCHITECTURES=75
cmake --build build-sm75 --target sand-sim
.\build-sm75\bin\sand-sim.exe
```

Use explicit `-DCMAKE_CUDA_COMPILER` with the Toolkit's `nvcc.exe` if detection fails. For AMD, use `scripts\build-amd.bat` and see [SOURCE.txt](SOURCE.txt). The stock shader target uses Vulkan 1.3. The CUDA/NVIDIA and AMD paths have not yet been run for this SCREEFALL seed. To run donor regression targets, build all targets before `ctest --test-dir <build-dir> --output-on-failure`.

## Hourly continuation

One focused owner for one milestone; resume the same game branch, not a new design or duplicate worker. Verify the actual tree and last handoff before writing anything. Start from the roadmap, preserve original editor/source licensing, own only SCREEFALL in an isolated checkout, and publish scoped green or explicitly experimental source increments to one draft PR. Keep compiler-local output, private paths, and captures out of Git. If GPU access is busy, progress independently on input/game-state seams, authoring data, or focused CPU checks; no desktop takeover or cancelling other jobs. No unsupported performance claims. Update [the journal](SCREEFALL-JOURNAL.md), name tests run and what was not tested, and make the next reviewable milestone explicit.

## First playable native checkpoint: Slate Bowl

A separate **screefall-play.exe** uses the donor CUDA particle solver and a simple Win32/GDI isometric presentation. Space retracts the actual held-grain gate and begins the descent. Hold Left/Right to lean, Down to brake, R to reset, Escape to exit. A short (roughly 0.4 second) left lean after drop-in is one viable line, not a prescribed route. The board is a kinematic held-grain contact body; its speed responds to sampled local powder density, not integrated contact forces or torque. Both the original editor and its Vulkan build remain untouched.

In a VS x64 Developer PowerShell with the CUDA toolkit on PATH:

```powershell
cmake -S tests/screefall-native -B build-screefall -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_ARCHITECTURES=75
cmake --build build-screefall
ctest --test-dir build-screefall --output-on-failure
.\build-screefall\screefall-play.exe
```

The standalone test and playable build do not require Vulkan or editor submodules. This checkpoint is CUDA-only; AMD and the original Vulkan renderer have not been qualified. The game window is compiled but has not been manually played or visually reviewed. The headless witness shares its actual Ride implementation.
