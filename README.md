# Curfew

Track how long the computer is actively used each day, warn before the time
runs out, and lock the screen when the day's limit is reached. A PIN, held by
your dad, is needed to add time or change the schedule.

- **Active time, not wall-clock.** Curfew only counts seconds where you are
  actually interacting with the computer: on Wayland it asks the compositor
  (ext-idle-notify) and a second stops counting ~15 s after your last keypress
  or mouse movement; on X11 it asks systemd-logind instead. A button in the
  window switches between "Only when input" and counting "All the time" the
  app is open. If neither source is reachable it counts all open time and says
  so in the window.
- **Per-weekday limits.** A separate daily allowance for Monday through Sunday.
- **Holiday periods.** Give a date range its own daily limit (summer, a sick
  week, a trip). When the range ends, Curfew goes straight back to the normal
  weekday schedule with no action needed.
- **Warnings** at 30, 15, and 2 minutes remaining, shown as desktop
  notifications in the corner of the screen as well as in the window.
- **Time's up lock.** A full-screen session lock (through Quickshell on
  Wayland) covers every monitor and blocks other apps; the same screen takes
  the PIN to add time, a one-time-per-day "Two more minutes" button to finish
  up, plus a two-tap "Shut down" button so you can still turn the computer off. Quit and the Dad panel are out of reach while locked.
  If Quickshell isn't available, an in-window lock is shown as a fallback.
- **Survives restart.** Used time and any granted extra time are stored per
  day, so closing and reopening does not reset the count.

## Build, test, install

Omarchy ships the toolchain. If `qmake6` is missing:

```sh
omarchy-pkg-add base-devel qt6-base qt6-declarative qt6-wayland
```

Then:

```sh
chmod +x bin/*   # if the scripts were created without the executable bit
./bin/build      # builds build/curfew
./bin/test       # builds and runs the Qt Test suite offscreen
./bin/install    # makepkg -fsi, installs into the launcher
```

Run it with `build/curfew`. Keep it open (minimised is fine) so it can count.

## Dad commands (no display needed)

```sh
curfew status --json
curfew add --minutes 30 --pin 1234 --json
curfew set-weekday --day 0 --minutes 60 --pin 1234   # 0 = Monday .. 6 = Sunday
curfew skill install
```

The first time, set a PIN in the Dad panel (press `D`). Until a PIN is set,
nobody can add time or change limits.

## Shortcuts

| Key      | Action                        |
|----------|-------------------------------|
| `F1`     | Show shortcuts                |
| `Ctrl+D` | Open the Dad panel            |
| `Esc`    | Close a panel / dismiss       |
| `Ctrl+Q` | Quit (disabled while locked)  |

## How the limit is chosen

1. If a holiday period covers today, its daily limit applies.
2. Otherwise the weekday limit for today applies.
3. Dad can add minutes on top for today.

Limits are held in `~/.config/curfew/config.json`; the day's used time in
`~/.local/state/curfew/state.json`. Writes are atomic. Config changes apply
from the next day; the in-progress day keeps the limit it started with, unless
Dad adds time.

## Notes

- The PIN is stored only as a salted SHA-256 hash, never in plain text.
- Curfew cannot prevent someone from quitting it from a terminal; it is a
  household boundary, not a hardened parental-control agent. Keep it running.

## Licence

MIT. Theme-following and translator code adapted from Omacut and Monologue
(MIT, David Heinemeier Hansson) per the omarchy-app skill.
