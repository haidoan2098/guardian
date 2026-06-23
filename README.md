# Guardian

A lightweight health reminder for developers. After a work interval, it shows a
brief full-screen overlay prompting you to take a break — then gets out of your
way.

- **Minimal** — two settings, one loop: *work → break → work*.
- **Invisible while idle** — a systemd user timer handles scheduling; no Guardian
  process runs between breaks (0% CPU, 0 MB RAM).
- **Ubuntu / GNOME (Wayland)**, written in C with a GTK4 overlay.

See [DESIGN.md](DESIGN.md) for the architecture and rationale.

![Break overlay](docs/screenshot.png)

---

## Requirements

```bash
sudo apt install build-essential libgtk-4-dev libglib2.0-dev
```

## Installation

```bash
git clone https://github.com/haidoan2098/guardian
cd guardian
make install        # builds and copies binaries to ~/.local/bin
```

> `~/.local/bin` is on `PATH` by default on Ubuntu 20.04+. If `guardian` is not found after install, log out and back in.

## First-time setup

```bash
guardian setup
```

An interactive wizard that shows suggested work/break intervals and lets you
enter your own. Press **Enter** to accept the Pomodoro default (25 min work /
5 min break). At the end it asks whether to start the timer right away.

---

## Commands

```bash
guardian setup      # interactive first-time configuration
guardian status     # show current config, timer state, and active apps
guardian start      # enable the break timer (also starts on next login)
guardian stop       # disable the break timer
guardian restart    # reload config/apps and restart the timer
guardian preview    # show the break overlay right now (for testing)
guardian help       # show command reference
```

## Configuration

Settings are stored in plain text files — edit them by hand, then run
`guardian restart` to apply.

**`~/.config/guardian/config`** — work interval and break length:

```ini
[guardian]
work_minutes=25
break_seconds=300
```

**`~/.config/guardian/apps.txt`** — which apps count as "coding" (one process
name per line, `#` for comments):

```text
# ~/.config/guardian/apps.txt
code
# cursor
# codium
```

A break only appears when one of these apps is running. The default is VS Code
(`code`). An empty list means breaks appear regardless of what is running.

> Detection is by process name (`pgrep -x`), not focused window. If VS Code is
> open during a meeting, the overlay can still appear — just press Skip.

## Presets

Not sure what to pick? Here are three research-informed starting points:

| Method | Work / Break | Based on |
| --- | --- | --- |
| Pomodoro *(default)* | 25 min / 5 min | 25 min focus blocks, then a real rest |
| Eyes (20-20-20) | 20 min / 20 sec | Every 20 min, look ~6 m away for 20 s to reduce eye strain |
| Move | 30 min / 2 min | Stand and stretch every 30 min to break up prolonged sitting |

Set them manually in `config`, then `guardian restart`.

## Resource usage

Guardian is designed to have zero impact while idle.

| State | CPU | RAM |
| --- | --- | --- |
| Between breaks (idle) | 0% | 0 MB |
| Break overlay on screen | ~0% | ~30 MB (GTK4) |

Between breaks there is no Guardian process running at all — scheduling is
handled entirely by the OS (a systemd kernel timer). GTK4 is loaded only when
the overlay appears (~20 s per cycle), then fully released.

## Uninstall

```bash
guardian stop
rm ~/.local/bin/guardian ~/.local/bin/guardian-break
rm -rf ~/.config/guardian
rm -f ~/.config/systemd/user/guardian.timer ~/.config/systemd/user/guardian.service
systemctl --user daemon-reload
```
