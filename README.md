# EVE Dashboard

A free, native-Windows dashboard that shows your **live EVE Online mining stats** while you
play - per-pilot yield, volume, and ISK/hour - by reading the game's own log files. No
automation, no account login, no interaction with the game client.

> EVE Dashboard is a read-only observer. It never plays the game for you, never touches the
> EVE client, and never logs into your account.

## What it does

- **Nothing to set up, nothing to start** - the first ore any of your pilots mines starts the session, a
  break pauses it, and the next ore resumes it. Each EVE day gets its own session.
- **Nothing to forget** - it can keep recording as a small icon beside the clock, and start with Windows if
  you want. What you mined while it was closed is read from the gamelogs the next time it starts.
- **Live** - ISK per hour, what you have earned, and for every pilot the rate, ore, crits and more, about a
  second after EVE writes it. You choose the columns and how wide they are. A sound says when mining stops.
- **ISK values** - your ore is worth what it refines into, at Jita or a station you choose, from public
  market data.
- **Sessions** - search, compare and add up everything you ever mined, see where the pauses were, and export
  a session to a file someone else can import.
- **Build from game logs** - pick days on a calendar and get a session for each, from as far back as your
  logs go. Or combine sessions you have. The originals are archived, never deleted.
- **Sell** - paste an inventory from EVE, or pick sessions, and see which station pays the most.
- **Crystals** - which mining crystal each ore of a deposit needs.
- **Normal windows** - size and dock them however you like (works great with FancyZones on an ultrawide).
  Sessions, Sell and Crystals can each have a window of their own. It is not an overlay and is never forced
  on top.

## Download

Get the latest Windows build from the
**[Releases page](https://github.com/wolfthefallen/EVEDashboard/releases/latest)**.

It is a single `.exe` of about 15 MB - no installer, and nothing else to install. Download it, run it, done.

Every release is built by GitHub Actions from the tagged commit on `master`; what changed in each
version is in [`CHANGELOG.md`](CHANGELOG.md).

**To update:** right-click the icon beside the clock (it may be behind the **^** arrow), choose **Quit**,
replace the `.exe`, and start it. Windows does not let you replace it while it runs. The app looks for a newer
version by itself and says so. It never downloads or installs anything.

**Coming from version 0.1?** Your sessions are all still there. The first start makes a backup beside your
data (`session.sqlite.pre-blood-*.bak`) before anything is changed.

**To remove it:** switch off **Start with Windows** in Settings if you had it on, quit from the icon, and
delete the `.exe`. Your data stays in `%APPDATA%\EveDashboard\` until you delete that too.

**Requirements:** 64-bit Windows 10 or 11, a processor from about 2013 or later (it needs AVX2), and EVE
Online launched at least once on this PC (so your gamelog folder exists).

## Your data stays on your PC

EVE Dashboard is built to be private:

- It reads your **local** EVE gamelog files and stores everything it tracks in its own database
  under `%APPDATA%\EveDashboard\` on your machine.
- It **never uploads your data**, never logs into your EVE account, and never sends anything
  about you anywhere.
- The only network traffic is **read-only public data**: market prices (from the GoonMetrics API by
  default, or CCP's public ESI if you select it in Settings, and always for Sell - neither needs a login),
  EVE's Static Data Export (from everef.net), and a look at the public GitHub Releases API for a newer
  version. None of it is personal.

## Is this allowed? (EVE Online ToS)

Yes. EVE Dashboard only does things CCP's Terms of Service permit for third-party tools: it
**reads log files the game writes** and **calls public data APIs**. It never reads the game's
memory, never modifies the client, and never sends input (clicks or keys) to EVE. See the
[technical reference](docs/technical.md#eve-online-tos-posture) for the full breakdown.

## For developers

It is written in [Blood](https://github.com/anomalyco/blood). The architecture, build steps, data schema,
and internals live in **[docs/technical.md](docs/technical.md)**.

```powershell
blood\build.ps1               # check, lint, test and build into blood\.build\EVEDashboard.exe
blood\build.ps1 -BuildOnly    # only build
```

## License

Released under the [MIT License](LICENSE) - (c) 2026 Erik Daguerre. Third-party dependency
licenses are listed in [THIRD-PARTY-NOTICES](THIRD-PARTY-NOTICES).

## Legal

EVE Online and the EVE logo are the registered trademarks of CCP hf. All rights are reserved
worldwide. All other trademarks are the property of their respective owners. EVE Online, the
EVE logo, EVE and all associated logos and designs are the intellectual property of CCP hf.
All artwork, screenshots, characters, vehicles, storylines, world facts or other recognizable
features of the intellectual property relating to these trademarks are likewise the
intellectual property of CCP hf. CCP hf. has granted permission to EVE Dashboard to use EVE
Online and all associated logos and designs for promotional and information purposes but does
not endorse, and is not in any way affiliated with, EVE Dashboard. CCP is in no way
responsible for the content on or functioning of this application, nor can it be liable for
any damage arising from the use of this application.
