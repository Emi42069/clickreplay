# Click Replay GUI

A Windows desktop application for recording and replaying mouse click timing
datasets.

The project started as a single `click_replay_gui.cpp` file and was refactored
into smaller components without putting GUI code into the replay logic.

## Features

- CSV dataset loading and saving
- Mouse click dataset recording
- Dataset shuffling
- Configurable replay speed
- Dry-run mode
- CPS and interval statistics
- Replay analytics
- Configurable hotkeys
- Low-level mouse input tracking
- Windows / DirectX 11 desktop GUI
- Dear ImGui interface

## Project structure

- `AppState` owns the application components and current page.
- `ReplayConfig` contains settings for one replay run.
- `ReplayEngine` owns the replay thread and scheduler.
- `ReplaySnapshot` is the read-only state exposed to the GUI.
- `Recorder` captures physical LEFTDOWN-to-LEFTDOWN intervals and writes them through `Dataset`.
- `RecordingSnapshot` is the read-only recorder state exposed to the GUI.
- `Dataset` loads and shuffles CSV intervals.
- `Input` handles keyboard state and the low-level mouse hook.
- `Platform` handles `SendInput` and the `javaw.exe` foreground check.
- `Statistics` stores interval/CPS history and logs.
- `gui/*` contains the Dear ImGui pages and DirectX 11 setup.

The replay engine does not include or reference `AppState`. When `start()` is
called, it copies the supplied `ReplayConfig`. The GUI reads replay state
through `ReplayEngine::snapshot()` rather than accessing individual runtime
fields.

## Requirements

- Windows 10 or later
- Visual Studio with MSVC C++ support
- CMake 3.20 or later
- Internet access on the first CMake configure, so CMake can fetch Dear ImGui

## Build

From a Developer PowerShell or a terminal with MSVC available:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Visual Studio can also open the repository as a CMake project directly.

The project targets Windows and uses Win32, DirectX 11, and Dear ImGui.

## Recording a dataset

Open the **Recorder** page and press **Start Recording**, or use the recording
hotkey (F7 by default). The first physical left-button press starts the timing
sequence; every following physical press adds one DOWN-to-DOWN interval.
Injected mouse input is ignored by the low-level hook, so replay-generated
clicks are not recorded.

Stop the recording and use **Save Dataset** to write the captured intervals to
a CSV file. The saved file can be loaded directly by the replay engine.

## Dataset format

Datasets are CSV files. The replay engine uses the interval value from the
third column. Rows with malformed or non-positive intervals are ignored when
the dataset is loaded.

The recorder writes a small header and three columns:

```csv
index,timestamp_ms,interval_ms
0,0,83
1,83,91
2,174,77
```

Only the third column is required by the current loader.

## Replay timing

Replay scheduling uses DOWN-to-DOWN intervals and absolute deadlines. This
keeps the intended timing from accumulating scheduler drift over a long
replay.

Clicks are sent through the Windows input API only while the configured
conditions are satisfied, including the foreground `javaw.exe` check and the
physical mouse-button state.

## Dry-run mode

Dry-run mode exercises the replay scheduler without sending mouse clicks.
It is useful for checking a dataset and the configured timing before using
real input.

## License

Copyright (c) 2026 Emi.

This project is released under the **Click Replay GUI Non-Commercial Source
License 1.0**. You may use, modify, and redistribute the project for
non-commercial purposes, including free redistribution of modified versions.
Selling the software, licensing it for payment, bundling it into a paid
product or service, or other commercial use requires prior written permission
from the copyright holder.

See [`LICENSE`](LICENSE) for the complete terms.

**Important:** this is a custom source-available, non-commercial license. It is
not an OSI-approved Open Source license.

## Third-party software

This project uses [Dear ImGui](https://github.com/ocornut/imgui), which is
licensed under the MIT License. Dear ImGui is fetched by CMake at configure
time rather than vendored in this repository.

Third-party software remains subject to its own license terms. This project’s
non-commercial license does not change the license of any third-party
component.

## Status

This is a Windows desktop project. The repository is intended to remain small
and straightforward rather than provide a general-purpose replay framework.


## Hotkeys

Each hotkey can be disabled with the `X` button in Settings. Disabling `Inventory pause` leaves replay running while the inventory is open.

