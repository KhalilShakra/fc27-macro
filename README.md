# FC27 Macro Studio

Windows desktop studio for a wired or Bluetooth PS5 DualSense. It reads the controller's raw HID reports, shapes sticks and triggers, remaps buttons, runs non-blocking accessibility macros, and feeds a virtual DualShock 4 for local testing.

The virtual pad stays muted until a DualSense is connected. F8, or **Output → Virtual controller**, releases every virtual button and centers the sticks without closing the app.

## What you need

- Windows 10 or 11, 64-bit
- Visual Studio 2022 or newer, with the Desktop development with C++ workload
- CMake 3.24 or newer
- Git (CMake downloads Dear ImGui, nlohmann/json, and ViGEmClient)
- [ViGEmBus](https://github.com/nefarius/ViGEmBus/releases) if you want the virtual DualShock 4 to appear

The window still opens and shows physical telemetry when ViGEmBus is not installed.

## Build

From this folder, in a Developer PowerShell prompt:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

CMake selects the installed Visual Studio. On Visual Studio 2022 you can pass `-G "Visual Studio 17 2022"` instead.

Run `build\Release\Fc27Macro.exe`.

Profiles and the window layout are stored in `%LOCALAPPDATA%\Fc27Macro`.

## How it is put together

A `std::jthread` at `THREAD_PRIORITY_TIME_CRITICAL` polls HID with overlapped `ReadFile`, shapes the sample, and calls `vigem_target_ds4_update`. `timeBeginPeriod(1)` plus a `QueryPerformanceCounter` spin keeps the loop on a 1 ms cadence. That loop does not allocate. The steady state also does not take a mutex: profiles and telemetry move through a word-sized seqlock.

Dear ImGui (docking branch) draws the studio on DirectX 11 at the display refresh rate. Dragging a slider publishes the profile for the next 1 ms tick.

| Module | Role |
| --- | --- |
| `src/input/DualSenseReader` | HID device `VID_054C` `PID_0CE6`, USB report `0x01` and Bluetooth report `0x31` |
| `src/math/StickProcessor` | Axial and radial deadzones, outer clamp, anti-deadzone, power or dynamic curve |
| `src/math/TriggerProcessor` | Trigger deadzone, curve, anti-deadzone, and range |
| `src/remap/RemapEngine` | Digital button map. Analog sticks and triggers keep their axes |
| `src/macro/MacroEngine` | While-held, toggle, and one-shot steps. Delays are counted, never slept |
| `src/skills/SkillPlayer` | A quick cardinal flick on the right stick plays the skill in that slot. A slow push still aims |
| `src/skills/SkillCatalog` | Named skill moves, rotated so forward matches the way the left stick is running |
| `src/output/VirtualDs4` | `vigem_target_ds4_alloc` virtual DualShock 4 |
| `src/profile/ProfileStore` | JSON profiles |
| `src/ui/Studio` | Live sticks, curves, remap table, macro editor, skill loadout |

## Match profile

The app opens on the Match profile.

- **Left stick** follows the thumb. Exponent 0.90, inner deadzone 0.05, outer clamp 0.96. Full speed arrives just before the shell.
- **Right stick** is linear, with a small inner deadzone so rest drift does not aim.
- **R2** starts a sprint on a light squeeze and still has a jog band.
- **L2** stays a soft jockey until the trigger is pulled in.
- **Right-stick skills** start on the Dribble set: heel to heel, ball roll right, drag back, ball roll left. Switch to Spins, 5-star, or Lane in the Skills panel. The player needs enough skill stars for the move.

F8 mutes the virtual pad. Output stays off until a DualSense is connected.

USB report bytes match the DualSense input report: sticks at bytes 1–4, triggers at 5–6, face buttons and the D-pad at byte 8, shoulders and system buttons at bytes 9–10.

Macros are general button sequences for holds, turbo, and one-button actions. They are not tied to a game. A macro that should pulse its own trigger needs **Suppress trigger**, otherwise the physical hold stays on top of the pulse.
