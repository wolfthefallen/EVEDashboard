# EVE Dashboard - Technical Reference

A native-Windows, real-time mining dashboard for EVE Online, written in
[Blood](https://github.com/anomalyco/blood). It reads the game's gamelogs as they are written, records what every
pilot mines, and works out what it is worth. For the overview and the download, see the
[README](../README.md).

## Contents

1. [What this is, and what it isn't](#what-this-is-and-what-it-isnt)
2. [Building](#building)
3. [Layout](#layout)
4. [How it runs](#how-it-runs)
5. [From a log line to a session](#from-a-log-line-to-a-session)
6. [What ore is worth](#what-ore-is-worth)
7. [Game data](#game-data)
8. [Sessions of the past](#sessions-of-the-past)
9. [Data stores](#data-stores)
10. [Configuration](#configuration)
11. [Testing](#testing)
12. [Releases](#releases)
13. [EVE Online ToS posture](#eve-online-tos-posture)

## What this is, and what it isn't

**It is**

- A read-only observer. All it takes in are files the game writes and public web data that needs no login.
- A recorder that needs no attention. There is no session to start or stop.
- One exe with nothing beside it, and normal windows.

**It is not, and will not become**

- A bot. It never sends keys, clicks or anything else to the EVE client.
- A memory reader. It never reads or writes the EVE process.
- A market trading tool, a killboard or an intel feed.
- Anything that modifies the EVE client or its files.

## Building

Needed: 64-bit Windows, Blood in the version `blood/workspace.blood` names (in `tools\blood` or on `PATH`), LLVM
with Clang 19 or newer, and the MSVC Build Tools with the Windows SDK.

```powershell
blood\build.ps1               # check, lint, test, build
blood\build.ps1 -BuildOnly    # only build
blood\build.ps1 -To dev       # into blood\.build\dev, beside the usual one
```

The script opens the finished exe and refuses it if it needs a DLL that Windows does not ship, or if it would open a
console window. The compiler's runtime, the game data, the sounds and the icon are inside. The C library is the one that is part of
Windows.

For trying things without touching your own data, the exe takes `--data FOLDER`, `--logs FOLDER`, `--offline` and
`--background`. Copies with different data folders run side by side.

## Layout

```
blood/
  core/        Domain types and all rules: sessions, days, prices, names. No files, network or clock.
  mining/      Finds gamelogs, reads their lines, follows the ones being written, reads finished ones.
  store/       The session store: tables, upgrades, writing, adding up, settings, stations.
  sde/         The game data: download, conversion, lookup.
  market/      GoonMetrics and ESI, prices kept with each session, ISK, hauls.
  recorder/    Ties mining, core and store together: one round reads, decides and writes.
  reporting/   What the saved sessions come to.
  sessionio/   Session files, deleting, combining, building from old logs.
  winhost/     The only C: the icon, dialogs, sound, window places, HTTPS, files inside the exe.
  app/         State, screens, windows and the background tasks.
  parity/      A tool that prints what the app works out, for comparing.
tests/manual/  The one script for checks by hand.
```

Packages depend in one direction: `app` on the others, and all of them on `core`. Blood packages declare what they
may touch, so the compiler enforces that `core` does no input or output. Tests are beside the code, in `*_tests.blood`.

## How it runs

The main thread runs the windows. Beside it are five tasks that talk to it, and to each other, only through channels:

| Task | What it does |
| --- | --- |
| store | The only owner of the open session store. Records mining and carries out everything the user asks of it. |
| game data | Updates the game data and looks for a newer version, at the start and then once a day. |
| prices | Asks for prices. |
| hauls | Prices hauls for *Sell*. |
| past | Reads old gamelogs for *Build from game logs*, and forgets them when that page closes. |

- **One state, one place that changes it.** Screens only read `State`. Everything that can happen is a message, and
  `State.on` handles them all, so tests need no window.
- **Closing the main window** closes all of them, gives the memory back, and leaves the icon. The user can choose
  that it quits instead.
- **One copy per data folder.** A second start finds the first one's hidden window and brings it forward.
- **With no window open** the files are looked at once a second instead of four times, and nothing is drawn. The aim is
  at most 50 MB and 0.3 % of one core.
- **When Windows shuts down** the last lines are saved first. A file named `running` in the data folder says after a
  crash that the last run did not end properly.
- **Failures are values.** Each is handled or logged. A line that cannot be read is a warning, never the end.

### The first start

1. Without a store, an empty one is made. A store of version 0.1 is first copied to
   `session.sqlite.pre-blood-<time>.bak`.
2. The store is brought up to date, and the game data that came with the app is put in place if there is none.
3. The gamelog folder comes from `config.yaml`, or is found under *Documents*. Without one the app asks.
4. What was mined since the last saved ore is caught up with. With an empty store that is only today; everything
   older is offered through *Build from game logs*.

## From a log line to a session

EVE writes one gamelog for each login, named `YYYYMMDD_HHMMSS_<character id>.txt`. `mining.Follower` watches the
newest ones of every pilot, reads only what was added, and keeps half a line until the rest is there. The parser knows
three kinds of lines: ore mined (*Tick*), a critical hit (*Crit*) and residue (*Residue*).

`core.Machine` then decides what they mean. It knows no clock but the lines', so reading live or all at once the next
morning gives the same sessions:

- The first ore of anyone begins a session. The EVE day (UTC) of that moment is its day, and names it.
- After `auto_pause_idle_minutes` without ore from anybody it is paused, from that many minutes after the last ore.
  The next ore resumes it.
- Ore after a pause on a later EVE day ends the session and begins the next. Mining across midnight stays whole.
- Residue counts only while a session runs, and only from pilots who mined in it.
- Ore the game data does not know is not recorded. That includes ice.

Each round is one database transaction, and the store remembers per pilot how far it has got. So a crash loses
nothing, and nothing is written twice. Deleting a session writes `catch_up_after`, or the next start would bring it
back.

## What ore is worth

Ore is valued by what it refines into: units, in whole portions, times the material, times the refining yield, again for
materials that are ore themselves. Each session keeps its own prices in `market_data`, so its value never changes
afterwards. All prices are asked for when a session begins or resumes, and when the station or the source changes. In
between only missing ones are asked for again.

- **GoonMetrics** (the default) or **ESI**, as chosen in Settings, at the chosen station.
- **Buy orders**, **sell orders**, or the middle of both.
- **Sell** always asks ESI, since GoonMetrics does not know every station, and stores nothing.
- Sessions of the past use the average of the prices that were saved in their time, and today's for what is missing.

More in [market-schema.md](market-schema.md).

## Game data

`sde\eve.sqlite` holds the part of EVE's Static Data Export the app needs: names, volumes, what is ore, and what
it refines into. Once a day the app asks everef.net whether there is something newer than what it has, by the
`ETag` and `Last-Modified` of last time. A new archive is unpacked and read piece by piece and replaces the old file
only when it is complete. The exe carries a copy, so everything works without a network.

More in [sde-schema.md](sde-schema.md).

## Sessions of the past

*Build from game logs* reads every gamelog, also those in the folder `old`, and plans days:

- Ore with no gap longer than `auto_pause_idle_minutes` is one run. A run belongs to the EVE day of its first ore,
  and a day's runs become one session with pauses between them.
- A pilot's time in a saved session is left out, so nothing counts twice. With *Combine with saved sessions from the
  same day* those sessions go into the new one instead.
- What the page shows is what gets built. Each day is a transaction of its own.

Combining, here or by ticking sessions, copies the rows into a new session and archives the ones they came from.
Archived sessions count nowhere, and deleting the combined one brings them back.

## Data stores

All in `%APPDATA%\EveDashboard\`:

| File | What it is |
| --- | --- |
| `session.sqlite` | Sessions, ore, prices, settings. See [session-schema.md](session-schema.md) and [market-schema.md](market-schema.md). |
| `sde\eve.sqlite` | Game data. Can be deleted; it comes back. |
| `config.yaml` | Where the gamelogs are. |
| `logs\EveDashboard.log` | What happened, up to 10 MB, and the one before. |
| `*.bak` | Backups from upgrades. Can be deleted when all is well. |

Both stores are ordinary SQLite 3 files in WAL mode. The tables are those of version 0.1.5, which can still open them.
`setting.schema_version` is `3`. A change of shape needs a migration in `store/schema.blood` and a test that upgrades
an old store.

## Configuration

### `config.yaml`

```yaml
gamelog_path: C:\Users\<you>\Documents\EVE\logs\Gamelogs
```

Environment variables such as `%USERPROFILE%` are allowed.

### Settings

Rows of the table `setting`. A missing or unreadable one means the default; a number outside its limits becomes the
nearest one allowed.

| Key | Values | Default |
| --- | --- | --- |
| `theme` | `dark`, `light` | `dark` |
| `ui_text_scale` | percent | `100` |
| `price_source` | `goonmetrics`, `esi` | `goonmetrics` |
| `price_mode` | `buy`, `sell`, `split` | `buy` |
| `selected_station_id` | a station of `market_stations` | `60003760` (Jita) |
| `refining_yield_percent` | 50 to 90.6 | `90.6` |
| `auto_pause_idle_minutes` | 1 to 60 | `5` |
| `auto_pause_sound_enabled` | `true`, `false` | `true` |
| `auto_pause_sound_volume` | 0 to 100 | `65` |
| `keep_running_when_closed` | `true`, `false` | `true` |
| `pilot_table_columns` | the columns of Live, in order | all usual ones |
| `pilot_table_widths` | the widths of Live's columns the user changed, in points at 100 percent text size | none |
| `crystal_diagram_selected_anomaly` | the deposit on *Crystals* | `all` |
| `window_geometry`, `reports_window_geometry`, `sell_window_geometry`, `crystal_diagram_window_geometry` | JSON | none |

The app keeps notes of its own there too: `schema_version`, `blood_first_open`, `catch_up_after`, `prices_wanted`,
`background_note_shown`, `start_with_windows_asked` and `non_sticky_station_defaults_seeded`. Rows of version 0.1 that
it does not use are left alone. Whether it starts with Windows is only in Windows' own list
(`HKCU\Software\Microsoft\Windows\CurrentVersion\Run`).

## Testing

`blood\build.ps1` runs everything. One package or one test, from inside `blood`:

```powershell
blood test core
blood test 'core.only a higher version is newer'
```

- Rules are tested without files or a clock, the store in memory, web answers from saved ones.
- Gamelog lines in tests are real ones. Their shape is never invented.
- `parity` prints what the app works out from a folder of logs or a store. It was compared with version 0.1.5 over
  17 months of real logs. `parity play` plays logs as if they were being written, with random stops and restarts.
- What needs EVE, a real screen or patience is in [manual-tests.md](../tests/manual/manual-tests.md).

## Releases

GitHub Actions makes them (`.github/workflows/`):

- `blood.yml` checks, tests and builds. It runs for the branch `blood`, and `ci.yml` uses it for `master` and
  pull requests. The exe can be downloaded from the run's page.
- On `master`, `ci.yml` reads the version from `blood/app/main.blood`. If there is no tag `v<version>` yet, it
  creates the release with `EVEDashboard.exe`, `EVEDashboard.zip`, and the notes from `CHANGELOG.md`. The app's own
  check for a newer version reads `releases/latest`.
- A version with a suffix, such as `0.2.0-beta.1`, is refused there. Make a pre-release of it by hand from the exe
  of a run. `releases/latest` skips pre-releases, so only the people who were given the link get it, and the app tells
  them when the finished version is out.

## EVE Online ToS posture

EVE Online's ToS permits third-party tools that read files the game writes and that call public APIs. It forbids
automation that interacts with the client and any reading or modifying of the game's process.

| Allowed (this app does this) | Forbidden (this app never does this) |
| --- | --- |
| Read files under `Documents\EVE\logs\Gamelogs\` | Read or write the EVE process memory |
| Call GoonMetrics and the public ESI | Modify the EVE client or its files |
| Download the Static Data Export from everef.net | Send keystrokes or clicks to the EVE window |
| Read an item list the user copied and pasted | Network-protocol reverse engineering |
| Keep its own records in its own files | Anything that plays the game for the user |

If a feature would need anything from the right-hand column, it does not get built.
