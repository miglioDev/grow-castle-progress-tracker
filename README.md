![Grow Castle Progress Tracker banner](screenshots/banner.jpeg)

**A free, open-source progress tracker and calculator for Grow Castle: waves, ratios, upgrade costs and season gold.**

[![Version](https://img.shields.io/badge/Version-6.0.0-orange.svg)](https://github.com/miglioDev/grow-castle-progress-tracker/releases)
[![GitHub stars](https://img.shields.io/github/stars/miglioDev/grow-castle-progress-tracker?style=flat&logo=github)](https://github.com/miglioDev/grow-castle-progress-tracker/stargazers)
[![MIT License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)
![C Language](https://img.shields.io/badge/Language-C-blue.svg)
![C++ Language](https://img.shields.io/badge/Language-C%2B%2B-blue.svg)

The first and only public app of its kind, with automatic wave updates from the official Grow Castle API.

**[Download for Windows](https://github.com/miglioDev/grow-castle-progress-tracker/releases/latest)** · If it helps you, please leave a ⭐ so other players can find it.

## Table of Contents

- [Features](#features)
- [Screenshots](#screenshots)
- [Download & Installation](#download--installation)
- [Updating from Version 5](#updating-from-version-5)
- [How to Use](#how-to-use)
- [Your Data](#your-data)
- [FAQ](#faq)
- [Build from Source](#build-from-source)
- [Formulas & Documentation](#formulas--documentation)
- [Why I Built This](#why-i-built-this)
- [Feedback & Contact](#feedback--contact)
- [License](#license)

## Features

- **Automatic wave update**: reads your current wave from the official game API at launch, or whenever you press **Update Wave**.
- **Ratio calculator**: compares your Leader, Town Archer, Castle, hero and tower levels with your target ratios and shows the level gap for each one.
- **Upgrade cost calculator**: the gold cost of any upgrade for the Castle, Town Archers, Leaders, heroes and towers.
- **Investment planner**: gold spent on each unit, and gold needed to reach your targets now and in the next season.
- **Gold Power (GP)**: measures your invested gold against your wave, and how it changes each season.
- **Gold per Wave (GPW)**: save your Gold Auto Battle (GAB) runs and check whether GAB is profitable.
- **Pace calculator**: waves per hour (WPH) from Devil Horn, game speed, Chrono and horns, compared with your actual pace and lost time.
- **Season income**: estimates your gold per season from GAB, TAB, FAB, Golden Tree, Infinity Castle and seasonal colonies, and tells you if it covers your upgrades.
- **Infinity Castle (IC) planner**: Unknown Contracts, IC progression and the highest IC ratio you can sustain.
- **Progress charts**: the history of your ratios and targets over time.
- **Your data stays with you**: everything is saved on your computer, with no account. Light and dark themes included.

## Screenshots

### Player Data

Your wave and unit levels in one place, with the wave updated from the official Grow Castle API.

![Grow Castle Progress Tracker: player data and automatic wave update](screenshots/01_player_data.png)

### Ratios

Current and target ratios, with the level gap for every unit.

![Grow Castle ratio calculator for leader, town archer, castle and heroes](screenshots/02_ratios.png)

### Investments and Gold Power

How much gold you have invested, what your targets cost and how strong your account is for its wave.

![Grow Castle investment, upgrade cost and gold distribution](screenshots/03_investments.png)

![Grow Castle Gold Power calculator](screenshots/04_gold_power.png)

### Pace

Your expected waves per hour, day and season, compared with your actual pace.

![Grow Castle pace calculator: waves per hour, day and season](screenshots/05_pace.png)

### Season

Follow the current season: time left, observed pace and lost hours.

![Grow Castle current season tracker with observed pace](screenshots/06_season.png)

Then estimate the gold from each source over a whole season, compared with the cost of keeping your ratios.

![Grow Castle gold income per season by source](screenshots/07_season_income.png)

### IC & Progress

Infinity Castle production and the history of your ratios.

![Grow Castle progress history chart with Infinity Castle ratio](screenshots/08_progress_history.png)

## Download & Installation

A ready-to-run build is available for Windows: no installer and no account needed. Linux and macOS users can [build from source](#build-from-source).

### Windows

1. Download the latest Windows ZIP file from the [Releases](https://github.com/miglioDev/grow-castle-progress-tracker/releases/latest) page.
2. Extract the ZIP file to your preferred location.
3. Open the extracted folder and run `GrowCastleProgressTracker.exe`.

Windows may show a "Windows protected your PC" warning because the application is not digitally signed.

This is expected for independent open-source applications. The source code is publicly available on GitHub, and anyone can inspect how the application works.

Click:
`More info` → `Run anyway`

Your progress is stored in a `data` folder next to the executable. The app creates it the first time you save.

---

Installation tutorial (valid from version 3 onwards):

[![Windows Installation Guide](https://img.youtube.com/vi/GamVHt7rb6Y/maxresdefault.jpg)](https://www.youtube.com/watch?v=GamVHt7rb6Y)

## Updating from Version 5

1. Extract version 6 to a new folder.
2. Copy your old `data` folder next to `GrowCastleProgressTracker.exe`.
3. Start the app.

On the first start, version 6 imports your version 5 files once: your
progress history (`player_data.csv`, unchanged), your custom heroes and your
pace settings. Everything except the progress history is then saved in the new
`data/settings.json`. Your old files are kept, untouched, as a backup.

## How to Use

1. **Player Data**
   - *(Optional)* Type your in-game name in the **In-game name** bar and press **Save**. From then on the app reads your current wave from the official Grow Castle API at launch. Untick **Update at launch** to turn it off, or press **Update Wave** (at most once every 10 seconds). Only the wave is read: your levels always come from what you save.
   - Enter your wave and unit levels and press **Save Player Data**. One accurate snapshot per day gives better pace and downtime results than many rushed ones. A wrong snapshot can be removed right away with **Delete Last Saved Data**. Values of 0 or below cannot be saved.
   - Add custom heroes or towers in **Add Custom Unit** (name, target ratio, level). Update their levels in **Your Custom Units**.
2. **Ratios** compare your current ratios with your targets and press **Save Ratios** after changing them. A target ratio of 0 counts as "not set": the results that need it are hidden until you set it. The Infinity Castle ratio is shown ×1000.
3. **Investments**
   - **Investment & Cost** shows how much gold you have spent and how much you need to reach your targets now and after the projection period.
   - **Gold Power** compares your invested gold with your wave. It can use the season income from the Season Model or a value you enter.
   - **Gold Per Wave**: enter the gold earned from GAB runs and save the samples. 456 gold per wave is the breakeven point. **Save at least one sample**: the Season Model needs it to estimate GAB gold and the total income.
4. **Pace** choose Devil Horn, game speed (2x or 3x), Chrono, Golden Horn, Horn and the TAB heroes OB and MBF. The results show your waves per hour and your actual pace from Player Data.
5. **Season**
   - **Current Season (observed)**: your real pace since the season started (needs your in-game name). You can correct it for the skips and TAB hours used.
   - **Season Model Inputs**: enter the hours the game is closed, Dragon/Hell Mode, TAB and FAB hours, skips, IC kill time, World 1 and colony details. Changes are saved automatically.
   - There is no "GAB" option: the model assumes you play with GAB. If you only use GAB, leave TAB and FAB at 0. The (?) next to **Pace Settings** and **Time & Pace** explains this.
   - The results show the season pace, the gold from each source, the surplus or deficit against your target ratios, Unknown Contracts and the IC progression.
6. **IC & Progress** Infinity Castle gold production and the history of your progress. In Player Data, enter the Infinity Castle level itself (not the defence).
7. **Upgrades** pick the unit type, enter the starting and target levels and press **Compute Cost**.
8. **Settings** appearance and number formatting. Changes are saved immediately.
9. **Info** information about the app and your local data files.

## Your Data

All your data is stored locally in the `data` folder next to the executable (the **Info** tab shows its full path):

- `player_data.csv`: your progress history;
- `settings.json`: custom heroes, pace and season inputs, Gold Power and Investment inputs, GPW samples, wave update and display settings.

> **Do not edit these files by hand.** Make every change through the app: it checks the values before saving, and it may refuse to open a file that was changed manually.

To back up or move your data, close the app and copy the whole `data` folder. Every save of `settings.json` is written safely: the new file is verified first and the previous version is kept as `settings.json.bak`.

## FAQ

**Is it free?**
Yes. It is free and open source under the MIT License.

**Where does the automatic wave come from?**
From the official Grow Castle API, on the game server. The app sends your in-game name and reads your current wave: it never asks other information. This is optional: without it, only the observed season is unavailable and the rest of the app works offline.

**Are my levels updated automatically too?**
No, only the wave. Enter your unit levels in **Player Data** when you upgrade.

**Does it work on Linux, macOS or Android?**
It is a desktop app. Linux and macOS users can build it from source, without the automatic wave update. There is no Android version.

## Build from Source

This section explains how to compile the application directly from the source code.
Download the repository and open a terminal in its root directory. The project uses CMake to build the graphical application.

### Dependencies

- **All platforms:** Git, CMake 3.16 or newer, and a C/C++ compiler
- **Linux:** GCC or Clang, Ninja (or another CMake generator), and OpenGL development libraries
- **macOS:** Xcode Command Line Tools, Ninja (or another CMake generator), and an OpenGL-compatible development environment
- **Windows:** MinGW (recommended) or Visual Studio Build Tools, plus Ninja if using the Ninja generator

The graphical CMake build downloads GLFW and ImGui during configuration through CMake FetchContent.

The automatic wave update uses WinHTTP, which is part of Windows. On Linux and
macOS the app works normally and shows the wave update as unavailable.

### CMake Build

Configure and build with Ninja:

```bash
cmake -S . -B build -G Ninja
cmake --build build
```

This creates an optimized Release build by default.

Run the tests:

```bash
ctest --test-dir build
```

Run the GUI on Linux or macOS:

```bash
./build/bin/GrowCastleProgressTracker
```

On Windows PowerShell, run:

```powershell
.\build\bin\GrowCastleProgressTracker.exe
```

With Visual Studio instead of Ninja, omit `-G Ninja`, build with `cmake --build build --config Release`, and run `build\bin\Release\GrowCastleProgressTracker.exe` on Windows.

The app always uses the `data` folder next to the executable (here
`build/bin/data`), whatever folder you start it from. The build never copies
or overwrites it, and `data/` is ignored by git.

> **Precision note:** gold is calculated in `long double`. With GCC/MinGW this is
> 80-bit and exact for gold up to 10^18. With Visual Studio `long double` is the
> same as `double`, so very large values can lose their last digits.

## Formulas & Documentation

Every formula used by the app is described in [DOCUMENTATION.md](DOCUMENTATION.md).

## Why I Built This

I'm a CS student and a long-time Grow Castle player. I built this project to organize and share the metrics, formulas and tools I've found useful for tracking progress. Hopefully it can help other players too!

## Feedback & Contact

Have feedback, suggestions, or found a bug? [Open an issue](https://github.com/miglioDev/grow-castle-progress-tracker/issues) on GitHub, or find me on the official Grow Castle Discord server under **@miglioDev**.

## License

This project is licensed under the MIT License. See [LICENSE](LICENSE) for details.

---

⭐ Enjoying the tracker? [Give it a star](https://github.com/miglioDev/grow-castle-progress-tracker) and share it with your guild. Thanks for checking out my project!

*Grow Castle Progress Tracker is an independent open-source project and is not affiliated with the official Grow Castle game developers.*
