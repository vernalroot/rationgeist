<div align="center">
  <img src="docs/images/rationgeist.png" width="100%" alt="Rationgeist — Your Codex week, at a glance. The Nightshade dial shows 68% remaining and 2 days, 14 hours to reset.">
  <p><strong>Linux x86_64</strong> &nbsp; · &nbsp; Qt 6 &nbsp; · &nbsp; AppImage &nbsp; · &nbsp; MIT</p>
  <p><a href="https://github.com/vernalroot/rationgeist/releases/latest"><strong>Download the latest release</strong></a> &nbsp; · &nbsp; <a href="#install">Install</a> &nbsp; · &nbsp; <a href="#the-dial">Controls</a> &nbsp; · &nbsp; <a href="#updates">Updates</a> &nbsp; · &nbsp; <a href="docs/build.md">Build from source</a></p>
</div>

Rationgeist is a small, translucent desktop widget for your **remaining weekly Codex allowance**. Put it on a spare monitor, hover to see how your week is going, and let the clock count down to reset.

The dial starts at **168 × 188 logical pixels**. It remembers its size, monitor, position, theme and pin state. You can close your editor or T3 Code and leave the widget running.

## Install

You'll need a Linux desktop with X11 or XWayland and a [Codex CLI](https://developers.openai.com/codex/cli/) signed in with ChatGPT. A browser login alone is insufficient. To check, run `codex login status`. If needed, use `codex login` and choose ChatGPT.

1. Open [Releases](https://github.com/vernalroot/rationgeist/releases/latest) and download the AppImage for your machine, its matching `.sha256` file, and [install.sh](https://github.com/vernalroot/rationgeist/releases/latest/download/install.sh) into the same directory.
2. In that directory, run `bash install.sh`. The script checks the download, installs it for your user and enables **Start at login**. No sudo needed.
3. Open **Rationgeist** from your applications menu. It reads the current week immediately.

| Your desktop | Download |
| --- | --- |
| Most x86_64 Linux desktops | [Standard AppImage](https://github.com/vernalroot/rationgeist/releases/latest/download/Rationgeist-x86_64.AppImage) · [SHA-256](https://github.com/vernalroot/rationgeist/releases/latest/download/Rationgeist-x86_64.AppImage.sha256) |
| AppImageLauncher 2.x, including Pop!_OS 22.04 with the launcher installed | [Compatibility AppImage](https://github.com/vernalroot/rationgeist/releases/latest/download/Rationgeist-x86_64-compat.AppImage) · [SHA-256](https://github.com/vernalroot/rationgeist/releases/latest/download/Rationgeist-x86_64-compat.AppImage.sha256) |

**Just trying it out?** Make the downloaded AppImage executable, then double-click it. This leaves startup off until you choose it in Settings. The compatibility build uses FUSE 2. If you move a standalone download, re-enable startup from its new location.

## The dial

<img src="docs/images/themes.png" alt="The same reading in four themes. Nightshade is violet and pink, Moonstone is silver, Absinthe is luminous green, and Glacier is cyan and mint.">

**Nightshade** is the default. The ring drains as you use Codex. The white dot marks your remaining allowance. The four-point star on the same track shows how much would be left at an even pace. The smaller number tells you how long until the weekly reset.

**Dial notches** start at 12 o'clock. The default **7** divides the week into one-day segments. In **Settings → Dial notches**, choose **8** for 12.5% segments or **10** for 10% segments. The dial updates immediately and remembers your choice.

| Gesture | What happens |
| --- | --- |
| Drag the dial | Move between monitors. If the saved display is missing, the widget opens on the primary display. |
| Drag any corner diagonally | Scale the entire widget while keeping the ring round. The opposite corner stays put. |
| Hover anywhere on or inside the ring | See pace, the local reset time and when Codex was last checked. |
| Click the circular arrow | Ask Codex for a fresh reading. An amber dot marks a failed check. |
| Click the pushpin | Toggle always on top. |
| Click the gear | Adjust the theme, dial notches, glass opacity, refresh rates, alerts, startup and updates. |
| Right-click | Restore the original dimensions with **Reset size**. You can also refresh, pin, open Settings or quit. |

**Pace** tells you how quickly you're using your weekly allowance. With 80% of the allowance and 84% of the week left, you've used 20% in 16% of the week. That's **4% ahead of pace**, with the star on the dim part of the track. When the star sits on the illuminated part, you're using less than an even pace. When the two markers line up, you're on pace.

## When the week gets tight

<img align="right" width="215" src="docs/images/settings.png" alt="Rationgeist settings showing independent refresh intervals, threshold fields and startup options.">

Quiet desktop notifications fire at **50%, 25%, 10%, 5% and zero** remaining. Change the first four thresholds or disable notifications altogether. Crossing several thresholds at once sends just the most urgent alert. The widget remembers alerts across restarts.

The visual cues are independent of the notification settings.

- **25%** brings a slow amber glow.
- **10%** shifts to a faster red-orange pulse.
- **5%** adds a crimson double beat.
- **0%** fades to muted glass and gives the countdown center stage.

Turn off **Animate warnings** to keep the colors without motion.

<br clear="right">

<img src="docs/images/thresholds.png" alt="The four warning states from a quarter of the allowance left to a quiet reset countdown.">

<details>
<summary>Watch the warning animation</summary>
<p align="center"><img width="300" src="docs/images/warnings.gif" alt="An accelerated demonstration of the three warning intensities fading into a still countdown."></p>
</details>

## Updates

A **mint dot on the gear** means a newer stable version is available. Open Settings to see the version, read the release notes, then choose **Update and restart** when you're ready. Your size, position, preferences and login setting carry over.

Rationgeist checks GitHub once every 24 hours while you're active. You can turn off **Check GitHub daily for updates** or use **Check now** in Settings. The circular arrow on the dial refreshes your Codex allowance.

The updater uses the system `curl` and keeps the same AppImage variant. It checks the download size and SHA-256 digest against GitHub's release metadata, then asks the downloaded AppImage for its version before replacing the running file. A [backup](docs/build.md#updating-and-removing) stays beside it. Source builds and locations the widget can't update offer a link to the release.

**Coming from v0.2.0 or earlier?** Quit the widget and follow the [install steps](#install) once to get the updater.

## Timing and privacy

Rationgeist checks on launch and every **5 minutes** while active. At zero it checks every **15 minutes** for an early reset. Both intervals are adjustable. The clock uses the exact reset timestamp returned by Codex. During the last hour it changes at each remaining-minute boundary without polling. At the reset it asks Codex to confirm the new window.

On supported GNOME desktops, locking pauses checks. After ten minutes idle or in power saver, checks slow to at most once every 30 minutes. Rationgeist checks again when you return. These optimizations depend on desktop D-Bus services. Window placement and pinning depend on the window manager.

The widget starts your local `codex app-server --stdio`, reads [account/rateLimits/read](https://developers.openai.com/codex/app-server/), then closes the connection. Codex handles authentication and contacts its service. Rationgeist sends no model prompts, runs no web server and collects no telemetry. It does not copy login credentials. Local settings include window preferences, alert thresholds, a hashed account identifier when available, the reset timestamp and alert history.

Update checks contact the public GitHub Releases API without a GitHub login. GitHub receives a normal web request including your IP address and the Rationgeist user agent. The widget sends no Codex account details, usage readings or settings to GitHub. It stores the last check time and latest release tag locally. The AppImage downloads only when you request an update.

## Troubleshooting

- **See settings or an amber dot** — Hover for the reason. Run `~/.local/opt/rationgeist/Rationgeist.AppImage --check` to make a single diagnostic request without opening another window.
- **Codex works only in the terminal** — Use **Choose Codex…** in Settings to select the executable. **Auto** restores discovery through PATH, common user directories and NVM.
- **No weekly window** — Check that the CLI is using a ChatGPT subscription that reports a weekly reset. API-key-only accounts do not report this allowance. The app looks for a 10,080-minute window in either slot.
- **No notifications** — Check the notification switch in Settings and your desktop's notification and Do Not Disturb controls.

See [building, testing and uninstalling](docs/build.md) for more. The [original design study](design/) includes the early interactive mockup. All illustrations use sample readings.

---

An independent project by [vernalroot](https://github.com/vernalroot). Unaffiliated with OpenAI. Rationgeist source is available under the [MIT license](LICENSE).
