# EVE Dashboard — Session Schema

The shape of the SQLite database that holds **session / pilot / event / settings** data at runtime. Companion file to [`sde-schema.md`](sde-schema.md) (which covers the SDE store). Canonical reference for any code that reads, writes, or migrates the session store.

**Source:** the application itself. Every row comes from this app, written by the recorder as it reads gamelogs, or by building, combining and importing sessions.

**Why this shape:** SQLite is the live substrate, not just persistence. Every line of mining lands in `log` within a second, and the screens add up what is in it. So everything shown can be worked out again from `log` and the game data.

---

## Visual diagram

```
┌─────────────────────────────────────────┐
│ session                                 │
│─────────────────────────────────────────│
│ session_id TEXT PK (sha256 hex)         │◄────────┐
│ name        TEXT NOT NULL               │         │
│ notes       TEXT                        │         │ FK
└─────────────────────────────────────────┘         │ (referenced from
                                                     │  session_time,
┌─────────────────────────────────────────┐         │  session_pilot,
│ session_time                            │         │  log)
│─────────────────────────────────────────│         │
│ session_time_id INTEGER PK AUTOINC      │         │
│ session_id      TEXT NOT NULL     FK────┼─────────┤
│ start_time      TEXT NOT NULL           │         │  ISO-8601 UTC string
│ stop_time       TEXT                    │         │  NULL = currently in this state
│ is_pause        INTEGER NOT NULL        │         │  0 = active period, 1 = pause
│ IDX(session_id)                         │         │
└─────────────────────────────────────────┘         │
                                                     │
┌─────────────────────────────────────────┐         │
│ pilot                                   │         │
│─────────────────────────────────────────│         │
│ pilot_id INTEGER PK                     │◄───┐    │  EVE character ID (NOT auto-inc)
│ name      TEXT NOT NULL                 │    │    │  display name from Listener: header
└─────────────────────────────────────────┘    │    │
                                                │    │
┌─────────────────────────────────────────┐    │    │
│ session_pilot                           │    │    │
│─────────────────────────────────────────│    │    │
│ session_id TEXT NOT NULL FK─────────────┼─────────┤
│ pilot_id   INTEGER NOT NULL FK──────────┼────┤    │
│ role       TEXT NOT NULL DEFAULT 'Miner'│    │    │   Miner / Booster / Cyno / Combat
│ PRIMARY KEY (session_id, pilot_id)      │    │    │
│ IDX(pilot_id)                           │    │    │   finds a pilot's sessions
└─────────────────────────────────────────┘    │    │
                                                │    │
┌─────────────────────────────────────────┐    │    │
│ log                                     │    │    │
│─────────────────────────────────────────│    │    │
│ log_id        INTEGER PK AUTOINCREMENT  │    │    │
│ session_id    TEXT NOT NULL FK──────────┼─────────┘
│ pilot_id      INTEGER NOT NULL FK───────┼────┘
│ eve_timestamp TEXT NOT NULL             │           ISO-8601 UTC; from [YYYY.MM.DD HH:MM:SS] prefix
│ event_kind    TEXT NOT NULL             │           Tick / Crit / Residue / Depleted
│ type_id       INTEGER                   │           NULL for Residue (the log line carries no ore name)
│ units         INTEGER                   │           raw count from the log line (Residue included)
│ volume_m3     REAL                      │           NULL for Residue; denormalized = units * SDE volume_per_unit
│ role          TEXT NOT NULL DEFAULT     │           event-time role (Miner / Booster / Cyno / Combat)
│               'Miner'                   │
│ IDX(session_id, pilot_id)               │
│ IDX(session_id, type_id)                │
└─────────────────────────────────────────┘

┌─────────────────────────────────────────┐
│ setting                                 │
│─────────────────────────────────────────│
│ key   TEXT PK                           │           e.g. "theme", "price_mode", "selected_station_id"
│ value TEXT NOT NULL                     │           JSON for complex values
└─────────────────────────────────────────┘

┌─────────────────────────────────────────┐
│ fleet                        (schema v2)│
│─────────────────────────────────────────│
│ fleet_id   TEXT PK (sha256 hex)         │◄───┐      content hash of name + sorted "pilotId:role"
│ name       TEXT NOT NULL  UNIQUE idx    │    │      trimmed; unique display name
│ created_at TEXT NOT NULL                │    │      ISO-8601 UTC
└─────────────────────────────────────────┘    │ FK
                                                │
┌─────────────────────────────────────────┐    │
│ fleet_pilot                  (schema v2)│    │
│─────────────────────────────────────────│    │
│ fleet_id   TEXT NOT NULL FK─────────────┼────┘
│ pilot_id   INTEGER NOT NULL FK──────────┼──► pilot(pilot_id)   name reused from pilot, not stored here
│ role       TEXT NOT NULL DEFAULT 'Miner'│      Miner / Booster / Cyno / Combat
│ created_at TEXT NOT NULL                │
│ PRIMARY KEY (fleet_id, pilot_id)        │
│ IDX(fleet_id)                           │
└─────────────────────────────────────────┘
```

> *The tables `market_stations` and `market_data` are in the same file but are described in [`market-schema.md`](market-schema.md).*

---

## SQL DDL (canonical — what the schema initialiser actually emits)

```sql
PRAGMA journal_mode = WAL;
PRAGMA foreign_keys = ON;

CREATE TABLE session (
    session_id  TEXT PRIMARY KEY,         -- SHA-256 hex of (name + 0x1F + first start_time); app-computed, NOT autoincrement
    name        TEXT NOT NULL,
    notes       TEXT,
    archived    INTEGER NOT NULL DEFAULT 0 CHECK (archived IN (0, 1)),  -- 1 = hidden from every listing / report (sources of a combined session are archived, never deleted)
    merged_into TEXT                      -- session_id of the combined session an archived source was folded into; NULL otherwise. Plain text, NOT an FK (foreign_keys is ON; an FK would block deleting the combined session)
);

CREATE TABLE session_time (
    session_time_id INTEGER PRIMARY KEY AUTOINCREMENT,
    session_id      TEXT    NOT NULL REFERENCES session(session_id),
    start_time      TEXT    NOT NULL,
    stop_time       TEXT,
    is_pause        INTEGER NOT NULL CHECK (is_pause IN (0, 1))
);
CREATE INDEX idx_session_time_session_id ON session_time(session_id);

CREATE TABLE pilot (
    pilot_id INTEGER PRIMARY KEY,        -- EVE's character ID; NOT autoincrement
    name     TEXT    NOT NULL
);

CREATE TABLE session_pilot (
    session_id TEXT    NOT NULL REFERENCES session(session_id),
    pilot_id   INTEGER NOT NULL REFERENCES pilot(pilot_id),
    role       TEXT    NOT NULL DEFAULT 'Miner'
                       CHECK (role IN ('Miner','Booster','Cyno','Combat')),
    PRIMARY KEY (session_id, pilot_id)
);
CREATE INDEX idx_session_pilot_pilot ON session_pilot(pilot_id);  -- finds a pilot's sessions

CREATE TABLE log (
    log_id        INTEGER PRIMARY KEY AUTOINCREMENT,
    session_id    TEXT    NOT NULL REFERENCES session(session_id),
    pilot_id      INTEGER NOT NULL REFERENCES pilot(pilot_id),
    eve_timestamp TEXT    NOT NULL,
    event_kind    TEXT    NOT NULL CHECK (event_kind IN ('Tick','Crit','Residue','Depleted')),
    type_id       INTEGER,
    units         INTEGER,
    volume_m3     REAL,
    role          TEXT    NOT NULL DEFAULT 'Miner'                                  -- event-time role
                          CHECK (role IN ('Miner','Booster','Cyno','Combat'))
);
CREATE INDEX idx_log_session_pilot  ON log(session_id, pilot_id);
CREATE INDEX idx_log_session_typeid ON log(session_id, type_id);

CREATE TABLE setting (
    key   TEXT PRIMARY KEY,
    value TEXT NOT NULL
);

-- Schema v2: the saved fleets of version 0.1. Not used any more.
CREATE TABLE fleet (
    fleet_id   TEXT PRIMARY KEY,          -- sha256 hex of (trimmed name + 0x1F + sorted "pilotId:role" list); app-computed
    name       TEXT NOT NULL,
    created_at TEXT NOT NULL
);
CREATE UNIQUE INDEX idx_fleet_name ON fleet(name);   -- display names are unique

CREATE TABLE fleet_pilot (
    fleet_id   TEXT    NOT NULL REFERENCES fleet(fleet_id),
    pilot_id   INTEGER NOT NULL REFERENCES pilot(pilot_id),   -- name reused from the pilot table, not duplicated here
    role       TEXT    NOT NULL DEFAULT 'Miner'
                       CHECK (role IN ('Miner','Booster','Cyno','Combat')),
    created_at TEXT    NOT NULL,
    PRIMARY KEY (fleet_id, pilot_id)
);
CREATE INDEX idx_fleet_pilot_fleet ON fleet_pilot(fleet_id);
```

> *Schema versioning: `setting.schema_version` is `3` (v2 added `fleet` and `fleet_pilot`, v3 `session.archived` and `session.merged_into`). A new store gets all tables at once; an older one gets only the steps it lacks (`store/schema.blood`), and no existing row is touched. The fleet tables are only kept so that version 0.1.5 can still open the store; nothing uses them. A store whose `session.session_id` is still a number, from before content ids, is rebuilt once by `store/legacy.blood`: every id becomes its sha256 id, and each price goes to the one session whose time contains its `fetched_at`, or to the all-zero id when that is not clear. Before the first change to a store of version 0.1 the whole file is copied to `session.sqlite.pre-blood-<time>.bak`.*

---

## How the tables compose

### Session lifecycle

| What happens | What gets written |
|---|---|
| The first ore of a day | A `session` with `session_id` = sha256 of its name and first start, named after the EVE day, and a `session_time` row that begins with that ore, running |
| The first ore of a pilot in it | `pilot` if new, and `session_pilot` with the role `Miner` |
| Nobody mined for `auto_pause_idle_minutes` | The running row ends that many minutes after the last ore, and a pause row begins there |
| Ore after a pause | The pause row ends and a running row begins |
| Ore after a pause on a later EVE day, or some time after that day is over | The session ends. The next ore begins another |
| *Start fresh* | The session ends |

The rules are in `core/machine.blood`, what they write in `store/writer.blood`. There is one transaction per round.

### Sessions of the past

A session built from old gamelogs or combined from saved ones is an ordinary one. Its `log` rows were parsed from the files, copied from the sessions that went into it, or both. Those get `archived = 1` and `merged_into` = the new id, and count nowhere. A pilot's time in a saved session that did not go into it is left out, so nothing counts twice. `session_time` is made as the recorder would have made it: running from the first ore, paused after every gap longer than `auto_pause_idle_minutes`. Deleting a combined session sets the ones it was made of back to `archived = 0`, `merged_into = NULL`.

### Active duration

```sql
-- Total active wall-clock for a session (in seconds)
SELECT
    SUM( (julianday(COALESCE(stop_time, CURRENT_TIMESTAMP)) - julianday(start_time)) * 86400 )
FROM session_time
WHERE session_id = :sid AND is_pause = 0;
```

The same query with `is_pause = 1` gives total paused time. "Currently running?" = `EXISTS (SELECT 1 FROM session_time WHERE session_id = :sid AND stop_time IS NULL AND is_pause = 0)`.

### Recording

`recorder` reads what was added to the gamelogs, lets `core.Machine` decide, and `store/writer.blood` writes:

1. `pilot_id` is the character id in the gamelog's name.
2. `volume_m3` is the game data's volume times the units; `NULL` for residue.
3. Ore the game data does not know is left out. The log says so once for each name.
4. Residue is only kept while a session runs, from pilots who mined in it.

### Stats queries (illustrative)

> The queries here read all of `log` for clarity. The app leaves out some roles; see *Roles* below. It also remembers its sums (`store.Tally`) and reads only new rows, which works because rows are only ever added.

```sql
-- Total m3 mined this session
SELECT COALESCE(SUM(volume_m3), 0)
FROM log
WHERE session_id = :sid;

-- Per-character m3
SELECT pilot_id, COALESCE(SUM(volume_m3), 0)
FROM log
WHERE session_id = :sid
GROUP BY pilot_id;

-- Crit count + biggest crit (m3)
SELECT COUNT(*) AS crit_count, MAX(volume_m3) AS biggest_crit_m3
FROM log
WHERE session_id = :sid AND event_kind = 'Crit';

-- Asteroids depleted
SELECT COUNT(*) FROM log
WHERE session_id = :sid AND event_kind = 'Depleted';

-- Per-product breakdown (joins SDE for the name)
SELECT log.type_id, COALESCE(SUM(log.volume_m3), 0)
FROM log
WHERE log.session_id = :sid AND log.type_id IS NOT NULL
GROUP BY log.type_id;
```

ISK comes from `SUM(units) GROUP BY type_id` of the ore rows, refined by `market/isk.blood` and multiplied by the session's prices.

### Roles

Sessions of version 0.1 have roles, and they still count: **Miner** always, **Cyno** and **Combat** never, and **Booster** only if that pilot has a Booster row with `volume_m3 > 0` in the session. `session_pilot.role` is the role a pilot had last, `log.role` the one at the time of the row. New sessions only have `Miner`.

---

## Filtering and conventions

- **`pilot_id` is the EVE character ID.** Not auto-incremented. This is the same ID written into the gamelog filename and used everywhere downstream.
- **All timestamps are TEXT in ISO-8601 UTC** (`YYYY-MM-DDTHH:MM:SS.fffZ`). This sorts lexicographically and is human-readable in the SQLite CLI. The `eve_timestamp` column carries EVE's own `[YYYY.MM.DD HH:MM:SS]` log line prefix, converted to ISO format at parse time.
- **`stop_time IS NULL`** on a `session_time` row means "currently in this state". A session is running iff its newest `session_time` row has `stop_time IS NULL` and `is_pause = 0`. It is paused iff that newest row has `stop_time IS NULL` and `is_pause = 1`. It has ended iff every row has `stop_time IS NOT NULL`.
- **`volume_m3` is denormalized** at write time from the SDE's `volume_per_unit` for the resolved type id. If a future SDE update changes a type's volume, historical rows keep their original m³ — which correctly reflects what was mined at the time, not what the same units would be valued today.
- **`event_kind` is TEXT** rather than an integer enum. Storage cost is negligible at session-data sizes; debuggability in the SQLite CLI wins.
- **`type_id` is nullable.** `Tick` and `Crit` rows always have one, since ore the game data does not know is not recorded. `Residue` rows have none, because EVE's line does not name the ore (`Additional N units depleted from asteroid as residue`); they have `units` but no `volume_m3`. `Depleted` is allowed by the CHECK but never written, as no such line of EVE is known.
- **`role` is non-null TEXT** on both `session_pilot` and `log`, constrained to `'Miner'` / `'Booster'` / `'Cyno'` / `'Combat'`. `session_pilot.role` carries the **current** role of each pilot in the session; `log.role` carries the **event-time** role (the role this pilot held at the moment this event was INSERTed). The DEFAULT clause is `'Miner'` and is defensive — JSON exports written before the `role` field existed are read as if it said `"Miner"`.
- **`setting.value` is TEXT.** The keys are listed in the [technical reference](technical.md#settings). A missing or unreadable value means the default.

---

## Portable export format

A session can be exported to a JSON file and imported again (`sessionio/file.blood`), also between this version and 0.1. The file has a `_manifest` and one array per table: `session`, `session_time`, `pilot`, `session_pilot`, `log`, `market_stations`, `market_data`. The fields are named like the columns.

Highlights:

- One session per file. A file with none or several is refused.
- `session_id` is the content id described above and is kept. Files from before there were such ids have a number there, or nothing; their session gets the id its name and first `start_time` give. The numbers `session_time_id`, `log_id` and `market_data_id` are given out anew.
- A session that is there already is not imported again, so reading your own backup is safe.
- Pilots and stations that are there already stay as they are. If the file has another name for one, the app says so.
- `_manifest.schema_version` is the version of the file's layout (`1`), not of the database. Only a newer one is refused. `archived` and `merged_into` may be missing; they are kept when they are there, so an archived session stays archived.
- `market_data` holds the session's own prices, and `market_stations` the stations they are from.
- A session that was still under way when it was written ends after its last ore, plus the time after which it would have been paused.
- `log.role` and `session_pilot.role` ride along on every row. **Files from before the `role` field are read as if it said `"Miner"`**, and a `session_id` may be a number or a text.

Deleting a session (`sessionio/remove.blood`) removes its rows from `session`, `session_time`, `session_pilot` and `log` in one transaction, and brings back what was combined into it. Pilots, stations and prices stay; `market_data.session_id` is not a foreign key, and prices nobody owns do no harm. It also writes the setting `catch_up_after`, so the session is not read from the gamelogs again at the next start.

---

## What we deliberately skipped

- **No separate `pause_window` table** — `session_time` with `is_pause` already carries that data.
- **No `pilot.is_active` flag.** Whoever mines is in the session.
- **No `created_at` / `updated_at` audit columns** — the `session_time` rows already serve as the timeline; per-row write timestamps are not used by anything.
- **Market price tables** (`market_stations` + `market_data`) live in this same database file and are documented in [`market-schema.md`](market-schema.md).
- **No SDE tables here** — the SDE lives in its own SQLite file under `%APPDATA%\EveDashboard\sde\`. See [`sde-schema.md`](sde-schema.md).
