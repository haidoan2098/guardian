# Guardian — Design

> A minimalist health guardian for developers: after a work interval it reminds
> you to stand up and take a short break. Ubuntu only. Runs invisibly. Featherweight.

## 1. Design principles

1. **Maximally simple** — exactly one loop: *work → break → work*. No
   "short break / long break" confusion.
2. **Remind, don't punish** — there is always a **Skip** button. Guardian is a
   companion, not a warden.
3. **Good defaults, tweak only if needed** — works out of the box (Pomodoro: 25 min / 5 min).
4. **Invisibly light** — 0% CPU while idle (real timer, no polling); GTK is loaded
   only for the break window, then fully released; nothing persistent in memory.

## 2. Scope

- **Ubuntu only** (GNOME / Wayland). No cross-platform.
- **Language:** C. GTK4 is used **only** for the break overlay.
- **Scheduling:** **systemd user timer** — no hand-written daemon.

## 3. Architecture

```text
  ╔══════════════════════════════════════════════════════════════════════╗
  ║  USER PROCESSES                                                      ║
  ║                                                                      ║
  ║  ┌──────────┐  exec   ┌─────────────────────┐                       ║
  ║  │ Terminal │────────►│  guardian  (CLI)     │                       ║
  ║  └──────────┘         │  C · GLib · no GTK   │                       ║
  ║                       └──────┬──────────┬────┘                       ║
  ║                              │          │                            ║
  ║                         file │          │ systemctl --user           ║
  ║                         I/O  │          │ (D-Bus socket)             ║
  ╚══════════════════════════════╪══════════╪════════════════════════════╝
                                 │          │
  ╔══════════════════════════════╪══════════╪════════════════════════════╗
  ║  SYSTEM SERVICES             │          │                            ║
  ║                              ▼          ▼                            ║
  ║  ┌───────────────────┐    ┌─────────────────────┐                   ║
  ║  │ ~/.config/        │    │   systemd --user     │                   ║
  ║  │ guardian/         │    │                      │                   ║
  ║  │   config          │    │   guardian.timer  ◄──┼── kernel timer    ║
  ║  │   apps.txt        │    │   guardian.service   │   (0% CPU idle)   ║
  ║  │                   │    └──────────┬───────────┘                   ║
  ║  │ systemd/user/     │               │ fork/exec                     ║
  ║  │   guardian.timer  │◄──────────────┘                               ║
  ║  │   guardian.service│                                               ║
  ║  └────────┬──────────┘                                               ║
  ╚═══════════╪══════════════════════════════════════════════════════════╝
              │
  ╔═══════════╪══════════════════════════════════════════════════════════╗
  ║  USER PROCESSES (break time only)                                    ║
  ║           │                                                          ║
  ║           ▼   file I/O                                               ║
  ║  ┌─────────────────────────────┐   exec    ┌─────────────────────┐  ║
  ║  │  guardian-break  (GTK4)     │──────────►│  pgrep -x <app>    │  ║
  ║  │  short-lived · exits after  │           │  (coding app up?)   │  ║
  ║  │  Skip / Esc / timeout       │           └─────────────────────┘  ║
  ║  └──────────────┬──────────────┘                                     ║
  ║                 │ Wayland protocol                                    ║
  ║                 │ ($XDG_RUNTIME_DIR/wayland-0)                       ║
  ║                 ▼                                                    ║
  ║        ┌──────────────────┐                                          ║
  ║        │ GNOME compositor │──► fullscreen overlay on display         ║
  ║        └──────────────────┘                                          ║
  ╚══════════════════════════════════════════════════════════════════════╝
```

| Interface | Mechanism |
| --- | --- |
| guardian → systemd | `systemctl --user` via D-Bus socket |
| guardian → filesystem | write unit files + config (GLib file API) |
| systemd → kernel | timerfd (hardware timer, no polling) |
| systemd → guardian-break | fork/exec (oneshot service) |
| guardian-break → filesystem | read `config` + `apps.txt` |
| guardian-break → pgrep | fork/exec, check exit code |
| guardian-break → compositor | Wayland socket (`wayland-0`) |

**No daemon:** between breaks there is no Guardian process — RAM and CPU are
zero, owned by the OS scheduler.

**No polling:** systemd uses `timerfd` backed by a hardware timer interrupt.

**No focus detection:** `pgrep` checks if the process exists, not which window
is focused. Focus detection on GNOME Wayland requires a Shell extension.

## 4. Configuration

File: `~/.config/guardian/config` — a simple `key=value` file (GLib `GKeyFile`),
exactly **two settings**:

```ini
[guardian]
work_minutes=25
break_seconds=300
```

The coding-app allowlist lives in `~/.config/guardian/apps.txt` (one process name
per line, `#` comments). Edit both files by hand and run `guardian restart`.

## 5. Break overlay — exactly three things

```text
   ╔════════════════════════════╗
   ║                            ║
   ║    Time for a break        ║   ← one message
   ║                            ║
   ║            18              ║   ← one countdown (with progress ring)
   ║                            ║
   ║         [ Skip ]           ║   ← one button
   ║                            ║
   ╚════════════════════════════╝
```

- Dimmed, semi-transparent full-screen background (not pitch black).
- On timeout → **closes itself**, back to work.
- **Skip** / **Esc** → closes immediately, next cycle starts.
- No sound, no pre-warning, no exercise tips, no snooze.

## 6. Components

| Binary | Role | Dependencies |
| --- | --- | --- |
| `guardian` | CLI: `setup` / `status` / `start` / `stop` / `restart` / `preview` / `help` | GLib |
| `guardian-break` | GTK4 break overlay (short-lived, spawned by systemd) | GTK4 |
| `guardian.service` + `guardian.timer` | systemd user units (generated by `guardian start`) | — |


