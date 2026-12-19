# Grow Castle Progress Tracker — Documentation

Hi, here are all the maths behind the game that I use in the code. The formulas
are generally taken from the game itself. If you have any questions or spot an
error, please get in touch!

## Table of Contents

1. [Data and Storage](#1-data-and-storage)
   - [Local files](#local-files)
   - [player_data.csv](#player_datacsv)
   - [settings.json](#settingsjson)
   - [Updating from version 5](#updating-from-version-5)
2. [Numbers and Display](#2-numbers-and-display)
3. [Player Data and the Wave API](#3-player-data-and-the-wave-api)
   - [Wave from the game server](#wave-from-the-game-server)
   - [Current wave](#current-wave)
4. [Ratios](#4-ratios)
   - [Progress history chart](#progress-history-chart)
5. [Colony Gold](#5-colony-gold)
6. [Investment and Cost](#6-investment-and-cost)
7. [Gold Power](#7-gold-power)
8. [Pace](#8-pace)
   - [Pace calculator](#pace-calculator)
   - [Historical pace and downtime](#historical-pace-and-downtime)
   - [Current season (observed)](#current-season-observed)
9. [Season Model](#9-season-model)
   - [How GAB, TAB and FAB are modelled](#how-gab-tab-and-fab-are-modelled)
   - [Season pace](#season-pace)
   - [Gold income](#gold-income)
   - [Unknown Contracts and IC](#unknown-contracts-and-ic)
   - [IC progression](#ic-progression)
10. [GPW (Gold per Wave)](#10-gpw-gold-per-wave)
11. [Upgrade Costs](#11-upgrade-costs)

---

## 1. Data and Storage

### Local files

```text
data/player_data.csv   player progress history
data/settings.json     everything else (heroes, pace, season, GPW, API, preferences)
```

The `data` folder is always the one next to the executable, whatever the
working directory (`app_paths`: path of the running executable + `data`). If
that path cannot be read, the app falls back to `data` in the working
directory. The folder is created on the first save; the build does not copy
any data into it, and `data/` is ignored by git. The **Info** tab shows the
resolved path.

Copy both files to back up or move your data. Do not edit them by hand: make
every change through the app, which checks the values before saving them.

### player_data.csv

Each record holds a timestamp, wave, Infinity Castle, Leader, Town Archer,
Castle and the three target ratios. The CSV format is unchanged from earlier
versions, and the wave API never writes to this file.

Saving requires a wave and levels greater than 0 and ratios in `(0, 10]`.
Loading is more permissive, so older rows still open (a wave or level of 0, a
ratio above 10). When the last record does not follow the save rules, Player
Data shows a warning asking you to check the values and save again.

### settings.json

`settings.json` is new in version 6 (`schema_version` 1). Every write goes
through a verified temporary file, and the previous valid file is kept as
`settings.json.bak` before the replacement.

| Section | Content |
|---|---|
| `custom_heroes` | `name`, `target_ratio`, `level` |
| `pace` | `dh_level`, `golden_horn`, `horn`, `game_speed`, `chrono` (`none`, `passive`, `yellow`, `blue`), `ob`, `mbf` |
| `season` | `closed_hours`, `dragon_hm_hours`, `tab_hours`, `skips`, `kill_seconds`, `world1_complete`, `wheel`, `whip`, `fab_hours`, `owned_days`, `custom_golden_tree_hours`, `golden_tree_hours`, `seasonal_gold_mode` (`auto`, `manual`), `seasonal_gold_per_tick`, `wave_reference` (`sheet`, `precise`), `uc_planner_hours`, `uc_to_use`, `ic_period_days` (default 25), `unused_uc` (default 0) |
| `gpw_samples` | ordered samples with `timestamp`, `wave`, `gold` |
| `api` | `nickname` (empty = feature off, otherwise 2–40 characters), `fetch_on_launch` (default `true`), `last_attempt` (`null` or `{at, status, message}`) |
| `season_window` | `null` or `{start, end}` (UTC ISO-8601) |
| `wave_samples` | at most 2000 samples sorted by `server_time`: `server_time`, `fetched_at`, `wave`, `score` (raw, never used), `source` (`"api"`), optional `flag` and `time_flag` |
| `economy` | calculator inputs that change economy results: `gold_power` {`use_calculated_income`, `pace_source` (`historical`, `pace_results`), `season_income`, `include_saved_gold`, `saved_gold`, `include_saved_tab_hours`, `saved_tab_hours`, `use_manual_desired_gold`, `manual_desired_gold`}, `investment` {`pace_source` (`historical`, `pace_results`, `season_model`), `projection_days` (≥ 1, default 5)}, `observed_season` {`use_correction`, `skips_done`, `tab_hours_used`} |
| `settings` | display preferences: `mode`, `palette_id`, `text_size`, background colour, separators, `decimal_places`, `high_contrast`, `gold_distribution_chart` (`bars`, `histogram`, `pie`) |

A missing or unknown display preference falls back to its default. A file
without the `economy` section opens with its defaults (the app's values before
they were saved: calculated income, Pace results WPH for Gold Power, Season model
pace and 5 projection days for Investment, no correction). A file with another
`schema_version` or with unknown fields is not opened and is left untouched.

Pace settings, season inputs and the `economy` inputs are saved automatically:
a checkbox or a list as soon as it changes, a text field when you leave it or
close the app. Invalid season inputs are not saved; the Season tab shows the reason. An
`include_*` flag that is switched off keeps its value for the next time.

### Updating from version 5

When `settings.json` does not exist, the application imports the version 5
files once: `custom_heroes.csv`, `pace_data.csv` (and `season_data.csv`,
`gpw_samples.csv` when present). The result is validated and saved as
`settings.json`. The old files are kept but no longer read.

---

## 2. Numbers and Display

Gold amounts reach 10^15–10^18. Costs, investments, Gold Power, GPW, colony
gold and the season model are calculated in `long double` (80-bit on
GCC/MinGW: every integer up to about 1.8 × 10^19 is exact). Gold inputs in the
Gold Power panel are 64-bit integers. Ratios are 32-bit floats. With MSVC
`long double` equals `double`, so the full precision is guaranteed only with
GCC/MinGW builds.

Large values are shown with K / M / B / T / Q suffixes. A result that is not a
finite number is shown as "Out of range".

Optional inputs count as 0 or absent, and the results that depend on them are
not shown until they are provided.

---

## 3. Player Data and the Wave API

### Wave from the game server

With an in-game name saved in the **In-game name** bar at the top of Player
Data, the application sends one background request at launch (and when
**Update Wave** is pressed, at most once every 10 seconds) to the official
Grow Castle season API:

```text
GET https://raongames.com/growcastle/restapi/season/now/players/{nickname, percent-encoded}
```

- 8 s timeout; one retry after 2 s, for network errors only.
- Windows builds use WinHTTP (part of the system); other builds report the API
  as unavailable and keep working with manual data.
- Only an exact, case-insensitive nickname match is accepted.
- A sample with the same `server_time` as the last one is not stored again.
- A wave lower than the last known wave is rejected.
- A missing or invalid server date is replaced by the request time
  (`server_time_missing`); a date more than 5 minutes in the future as well
  (`server_time_suspect`).

### Current wave

The API never writes `player_data.csv`. The wave used by every calculation is:

```text
manual = last player_data.csv record (timestamp, wave, levels)
api    = latest wave sample (server_time, wave)
current wave = api.wave    if api.server_time > manual.timestamp and api.wave >= manual.wave
             = manual.wave otherwise
levels = always those of the last CSV record
```

Player Data shows the source and age of the wave and, when the levels are
older than the wave, the date of the levels. The wave field is prefilled with
the current wave and stays editable. Saving the target ratios while the form
shows the API wave rewrites the last record with its own wave and timestamp.

---

## 4. Ratios

```text
current ratio = unit level / current wave
level gap     = current level - (current wave * target ratio)
```

The Infinity Castle ratio is shown **×1000** everywhere in the interface
(IC 18 000 at wave 3 000 000 → `6.00`). Every calculation keeps
`IC level / wave`.

A target ratio of 0 counts as not provided. Until it is above 0:

- the Ratios tab shows no above/below indicator and no level gap for that unit;
- the Investment table shows "Set ratio" instead of its costs to target;
- the totals that need every ratio (total cost to target, automatic desired
  gold, season surplus / deficit) are not shown.

Custom hero levels start at 1.

### Progress history chart

The **IC & Progress** tab draws the ratio of every saved `player_data.csv` row
(the latest 5, 10, 20 or 50):

```text
IC ratio shown   = IC level / wave * 1000      (left axis)
unit ratio       = unit level / wave           (Leader, Town Archer, Castle)
target line      = desired ratio saved with that row
```

- **Series.** IC is shown by default; Leader, Town Archer and Castle are turned
  on with their own chips or all at once with **Show units / Hide units**.
  Custom units are not in the CSV, so they are not in the chart. A row without
  unit levels (fewer than six columns) has no point for the units.
- **Axes.** IC has its own axis on the left, because it is shown ×1000. The
  units share the axis on the right (on the left when IC is hidden). Ticks are
  round values (1, 2 or 5 × 10ⁿ) and get as many decimals as the step needs.
- **X axis.** One column per saved row, labelled with the wave in compact form
  (`3.09M`) and its date. Wave labels get up to 3 decimals so neighbouring
  labels differ; when that is not enough the full wave is shown.
- **Target ratios.** Dashed line per unit, flat while the saved value does not
  change, with a thin step where it changes. One button turns all of them on
  or off. Units with the same target share the line: its dashes alternate the
  unit colours, and the legend shows them together (`Leader = Castle 0.0450`).
- **Log scale.** Each ×10 step takes the same height, so units whose ratios
  differ by 10× or more stay readable; the chart suggests it in that case.
  A ratio of 0 cannot be drawn on a log scale and is counted in a warning.
- **Colours.** Leader, Town Archer and Castle use the same colours as the Gold
  Distribution chart; each series also has its own marker shape.

---

## 5. Colony Gold

```text
base colony gold  = 5400 * Infinity Castle level
                  + 1400000 if World 1 is complete (I deliberately rounded it slightly upward)
XP skill gold     = base colony gold * 1.20
```

Core Metrics (IC & Progress tab) shows the base gold and the XP skill gold. The
Whip factor `1.125` over the XP-skill colony income is applied only in the
season model.

---

## 6. Investment and Cost

```text
target level           = target ratio * current wave
projected wave         = current wave + WPH * projection hours
projected target level = target ratio * projected wave

investment                 = cost(current level)
cost to target now         = max(cost(target level) - investment, 0)
cost to target next period = max(cost(projected target level) - cost(target level), 0)
investment percentage      = unit investment / total investment
```

The WPH source defaults to **Season model pace** (`pace / 120` per hour, from
the Season Model), so with the default five projection days the projected
wave is exactly `wave + pace`. `displayed WPH * 120` is not used for a season
projection: it counts the bands for every hour (they only apply during TAB)
and ignores closed time, Dragon/HM and IC kill time.

The cost to keep the target ratios over the next season always uses the model
pace, and the Season Model compares it with the income:

```text
maintenance cost = sum over units of
    max(cost(target ratio * (wave + pace)) - cost(target ratio * wave), 0)
season balance   = income_per_season - maintenance cost
```

A positive balance means the income covers the gold needed to keep the target
ratios; a negative one shows by how much it falls short.

---

## 7. Gold Power

Gold Power uses the current wave, the total gold invested, a pace source and
the gold income per season (from the Season Model, or entered by hand).

```text
gp                 = total_gold_invested / (wave^2 * K)
future_gp_no_spend = total_gold_invested / ((wave + pace)^2 * K)
gp_loss_per_season = future_gp_no_spend - gp
gp_loss_pct        = 1 - (future_gp_no_spend / gp)

max_gp          = (income_per_season / pace) / (K * wave * 2)
gp_gain         = income_per_season / ((wave + pace)^2 * K)
gp_gain_pct     = gp_gain / gp
max_gp_gold_gap = (max_gp - gp) * (wave^2 * K)
```

Optional inputs (shown only when provided; gold inputs do not accept negative
values):

```text
saved_tab_gold = rwph * 456 * wave * saved_tab_hours
gp_plus_saved  = (total_gold_invested + saved_gold_equivalent + saved_tab_gold) / (wave^2 * K)
saved_gold_gap = (gp_plus_saved - gp) * (wave^2 * K)
```

GP + Saved is shown when at least one of saved gold equivalent and saved TAB
hours is provided; a missing one counts as zero.

The desired gold is calculated from the target ratios. A manual value replaces
it until **Use automatic** is pressed (both are saved in `economy.gold_power`):

```text
desired_gold_auto = sum over units of cost(target ratio * wave)
gp_desired        = desired_gold / (wave^2 * K)
desired_gold_gap  = (gp_desired - gp) * (wave^2 * K)
```

The first table row shows the GP values; the second the gold gaps, or the
loss/gain percentage for GP Loss and GP Gain. A negative desired gold gap means
the target has already been exceeded.

Only GP Gain and Max GP use the season income. Without it they show what is
missing, and the other values are still calculated. With the Season Model
income, they need saved GPW samples (see [GAB without GPW samples](#how-gab-tab-and-fab-are-modelled)).

---

## 8. Pace

The **Pace** tab holds the pace calculator and the historical pace. The
observed season and the season model are in the **Season** tab.

### Pace calculator

```text
bonus multiplier   = Chrono * Golden Horn * Horn
base time per wave = (100 / game speed) / bonus multiplier + 4
rwph = 3600 / base time per wave
RWPH = round(rwph)

band_skip   = (0.20 if OB) + (0.40 if MBF)
WPH_nb      = rwph * (Devil Horn level + 1)              # without bands
display WPH = rwph * (Devil Horn level + 1 + band_skip)
```

- Game speed: `2.00x` or `3.00x`; Chrono changes the effective speed.
- Chrono: None `1.00`, Passive `1.10`, Yellow `1.14`, Blue `1.20`.
- Golden Horn `10/7`, Horn `10/9`.
- The bands (OB, MBF) are the TAB heroes: they only apply during TAB.

### Historical pace and downtime

```text
start            = first record (All Time), or the beginning of the selected period
start wave       = linear interpolation at the start between the last record before
                   it and the first one after it; without a record before the start,
                   the first record of the period with its own time
actual WPH       = (last wave - start wave) / elapsed hours
expected hours   = completed waves / WPH_nb
lost_h           = max(elapsed hours - expected hours, 0)
lost percentage  = lost_h / elapsed hours * 100
```

`lost_h` counts all time without wave progress: closed game, Dragon/Hell Mode
and Infinity Castle farming. It is not a direct estimate of closed game time.
The expected hours use `WPH_nb`, without the OB and MBF bands, because the bands
only apply during TAB; the **Expected Pace** card shows the displayed WPH.
Elapsed hours end at the last record, not at the current time. A period with no
record inside it has no result. Investment & Cost and Gold Power use the All Time pace.

### Current season (observed)

The first panel of the **Season** tab. It uses the season window and one series
made of CSV records and non-anomalous API samples:

```text
start wave   = linear interpolation between the last point before the start and
               the first point after it; without a point before the start, the
               first point of the season with its own time ("partial")
observed WPH = (last wave - start wave) / (last time - start time)
lost_h       = max(elapsed - waves / WPH_nb, 0)
```

Optional correction (shown only when enabled; saved in `economy.observed_season`):

```text
corrected_waves  = waves - skips_done * (30 - (DH + 1)) - rwph * band_skip * tab_hours_used
corrected lost_h = max(elapsed - corrected_waves / WPH_nb, 0)
```

---

## 9. Season Model

The **Season** tab, below the observed season. A season lasts five days (`120`
hours). Inputs for closed time, Dragon/Hell Mode, IC kill duration, TAB, skips,
FAB and seasonal colonies are optional (absent = 0). Seasonal-colony ownership defaults to 10 days (range 1–10).

### How GAB, TAB and FAB are modelled

There is no GAB switch: the model assumes you use **GAB (Gold Auto Battle)**
whenever you play waves.

- **Only GAB**: leave TAB and FAB hours at 0.
- **TAB hours**: the same waves, without the 456 fee.
- **FAB hours**: colony gold only, no GAB.

TAB and FAB are exclusive modes over the same wave hours, so
`tab_h + fab_h <= uptime_h`. Golden Tree hours default to `uptime_h`; an
override is capped at `uptime_h`. RC are not part of the model.

GAB gold needs **saved GPW samples** (Investments tab). Without them the GAB,
the total income, the income shares, the season surplus / deficit and, in Gold
Power, GP Gain and Max GP are not shown; everything else still is.

### Season pace

```text
available_h  = 120 - closed_h - dragon_hm_h
extra        = skips * (30 - (DH + 1)) + rwph * band_skip * tab_h
k            = ((IC level / wave) / 20) * kt / 3600
pace         = (available_h * WPH_nb + extra) / (1 + k * WPH_nb)
ic_h         = k * pace
uptime_h     = available_h - ic_h
game_open_h  = 120 - closed_h
wasted_s     = 2 * rwph * uptime_h
mid_wave     = wave + pace / 2
waves_fought = rwph * uptime_h
```

### Gold income

`wave_reference` is `sheet` by default (current wave for TAB, Golden Tree and
seasonal colonies; mid-wave for GAB). `precise` uses the mid-wave for all
wave-scaled sources.

```text
GAB_waves   = max(rwph * (uptime_h - fab_h) - skips, 0)
GAB         = (gpw - 456) * GAB_waves * mid_wave
            + skips * mid_wave * (gpw * 3 - 456)
TAB         = rwph * 456 * reference_wave * min(uptime_h, tab_h)
Golden Tree = max(0, rwph / 2 * 47 * reference_wave * min(golden_tree_hours, uptime_h))
cycle_gold  = 5400 * IC level + (1400000 if World 1 is complete else 0)
IC          = cycle_gold * ((game_open_h - wasted_h) * 3600 * game_speed + wasted_s) / 54
FAB         = (cycle_gold * whip_factor * game_speed / cooldown - IC / (game_open_h * 3600))
              * fab_h * 3600
seasonal    = gold_per_tick * 144 * owned_days / 2
income_per_season = GAB + TAB + Golden Tree + FAB + IC + seasonal
```

- FAB hours are excluded from GAB waves: in FAB there is no monster gold and
  no GAB fee; the colony gold earned during FAB is in the FAB term.
- The TAB term returns the 456 fee on waves already counted in GAB, so TAB
  waves earn `gpw` per wave in total.
- Wheel changes the FAB cooldown from 54 to 47 seconds; Whip sets the FAB
  multiplier to `1.125`.
- Auto seasonal gold is `260 * reference_wave` per tick; manual mode takes the
  total gold per tick of the colonies owned.

The **Gold Income Per Season** panel lists each source with its gold and its
share of `income_per_season`, with the total, the GAB range, the cost to
sustain the target ratios and the surplus / deficit below the table. Beside it,
an "Income by source" donut of the same shares shows the total income in its
centre; hovering a slice or a row highlights both, shows that source's name and
gold in the centre and opens a tooltip with its gold and share. Optional
sources appear only when they are set (TAB hours, FAB hours). Without GPW samples GAB is not
estimated, so neither the shares nor the donut are shown.

### Unknown Contracts and IC

```text
boss_number       = {0: 0.2, 1: 2, 2: 3, 3: 4, 4: 4, 5: 4}[DH]
uc_per_hour       = rwph * 0.4 * boss_number
uc_per_season     = uc_per_hour * uptime_h
uc_needed         = pace * IC_level / wave * 10
uc_surplus        = uc_per_season - uc_needed
maintenance_time  = (pace * IC_level / wave) / 20 * kt
time_to_use(uc)   = uc / 200 * kt
uc_used(hours)    = hours * 200 * 3600 / kt
return_point_days = (rwph * 456 * wave * kt / 3600)
                  / ((20 * 5400) * 86400 * game_speed / 54)
```

Kill-time planning is shown only when `kt` is provided.

### IC progression

Every UC is turned into IC levels (10 UC per level). The period is chosen from
1 week, 2 weeks, 25 days (5 seasons, default), 1 month, 3 months, 6 months,
1 year and 2 years (maximum).

```text
waves_per_period = period_days * pace / 5
uc_per_period    = uc_per_season * period_days / 5
level_0          = IC level + unused_uc / 10
wave_0           = wave
level_{i+1}      = level_i + uc_per_period / 10
wave_{i+1}       = wave_i + waves_per_period
ratio_i          = level_i / wave_i              (shown x1000)
change_i         = (ratio_i - ratio_{i-1}) / ratio_i
max_ic_ratio     = uc_per_season / (10 * pace)   (shown x1000)
```

The table shows ten periods, one row each, labelled by its day from today
(0, 25, 50... with the default period); the ratio tends to `max_ic_ratio`, the maximum
sustainable with the current pace. A period outside the allowed range hides
only this table, not the rest of the Season Model.

---

## 10. GPW (Gold per Wave)

GAB samples are saved in `gpw_samples` with their timestamp, wave and gold.
Each sample is normalized by its own wave, so samples from different dates can
be compared.

```text
sample GPW      = sample gold / wave saved with that sample
GPW avg/max/min = over all samples
profit per wave = GPW - 456
```

GAB is profitable when the average profit per wave is above zero. Fewer than
five samples show a reliability warning.

**Delete All Samples** removes every saved sample after a confirmation; the
other settings are not changed. The previous `settings.json`, with the samples,
stays in `settings.json.bak` until the next save. Without samples, GAB is left
out of the season income (see the Season Model).

---

## 11. Upgrade Costs

```text
Castle cost(level)      = 1250 * level^2
Town Archer cost(level) = 500 * level^2
upgrade cost            = max(cost(to level) - cost(from level), 0)
```

For Leader, Hero, Tower and Custom Hero, with `T(n) = n(n - 1) / 2`:

```text
hero cost(n) = 3000 * T(min(n, 5001))
             + 4000 * (T(min(n, 10001)) - T(5001)),  when n > 5001
             + 5000 * (T(n) - T(10001)),             when n > 10001
```

Since `T(n+1) - T(n) = n`, the upgrade from level `n` to `n+1` costs
`tier * n`, and the tier depends on the starting level: up to 5000 it is 3000,
up to 10000 it is 4000, above that 5000. Levels 5000 and 10000 are still paid
at the lower tier.

Known limit: below about level 1500 the game is cheaper than this formula. The
exact low-level function has not been provided, so it is not modelled.
