# Building Rationgeist

## Local build

Use CMake 3.20+, a C++17 compiler, Qt 6.2+ with Widgets and D-Bus, and the XCB platform plugin. The reference environment is [Ubuntu 22.04](../packaging/Dockerfile).

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
build/rationgeist --check
build/rationgeist
```

The last two commands use your current Codex CLI login. `--screen NAME` puts the widget on a specific connected monitor for this launch. `--integrate` adds a menu entry pointing to the current executable and enables per-user startup. Run it from a stable path.

## AppImage and UI tests

Run `packaging/check.sh` from a clean checkout with Docker available. The script builds in a Jammy container, runs the timing, usage, geometry and updater tests, packages the release files under `dist/`, checks both embedded runtimes with QEMU, and exercises the bundled application on a disposable Xvfb display with Openbox and a private session bus.

The UI tests use [a fake CLI](../tests/codex). They cover sign-in errors, missing windows, refresh, a near-term reset, pinning, dragging, resizing from all four corners, using the scaled controls, resetting size, opening settings and recovering after a monitor is disconnected. A second, offline container substitutes a [release fixture](../tests/release-fixture) for curl. It checks that incomplete or corrupt downloads, network errors and incorrect versions leave the installed file intact and that a restart honors the daily check interval. Your login and desktop are not used. Keep the tests directory off your normal PATH.

Both AppImages carry the same executable. A marker inside the compatibility package tells the updater which release asset to choose even if the file is renamed. The standard build uses the [type 2 runtime](https://github.com/AppImage/type2-runtime). The compatibility build uses the dynamically linked [AppImageKit 13 runtime](https://github.com/AppImage/AppImageKit/releases/tag/13) for older AppImageLauncher installations. Runtime downloads are checked against the hashes in [build.sh](../packaging/build.sh). If the upstream rolling release changes, review the new runtime and update the pin before building.

The AppImages bundle shared Qt libraries and selected supporting libraries. Their notices and license texts are included under `usr/share/licenses` in the AppDir. The host supplies graphics drivers, system services, fonts, and the Codex CLI.

## Artwork

The four original palette concepts in [design](../design/) were made with OpenAI ImageGen. Open `design/preview.html` locally alongside the PNGs to experiment with the mockup. It uses simulated data.

The README illustrations are rendered by Qt with the production drawing and settings code. Generate them in a clean environment with no startup entry.

```sh
cmake --build build --target render_docs
QT_QPA_PLATFORM=offscreen build/render_docs --motion
ffmpeg -y -framerate 15 -i build/motion/%03d.png -filter_complex \
  'scale=360:360:flags=lanczos,split[s0][s1];[s0]palettegen=stats_mode=full[p];[s1][p]paletteuse=dither=bayer:bayer_scale=3:diff_mode=rectangle' \
  -loop 0 docs/images/warnings.gif
```

## Updating and removing

Starting with v0.3.0, open Settings and choose **Check now**. If a new version is available, **Update and restart** replaces a user-owned AppImage in a writable directory. The system needs `/usr/bin/curl`, CA certificates and a filesystem that supports atomic file exchange. Automatic checks wait while the desktop reports a lock, idle time or power saving. A failed check leaves the dial and Codex refresh schedule alone.

The updater uses the latest stable GitHub release, its size and its SHA-256 digest. This trusts the GitHub repository and its publishers. It checks the new executable with `--version` before switching and restores the old file if the system refuses to execute the replacement. The previous version stays in a hidden file beside the AppImage. For a manual rollback, quit the widget and run the following commands for a default installation.

```sh
cd ~/.local/opt/rationgeist
mv -- .Rationgeist.AppImage.previous Rationgeist.AppImage
```

For older versions, or to update manually, quit the widget and run the installer from the new release. Installation preserves preferences and enables **Start at login**, which you can turn off again in Settings.

To remove the integrated installation, quit the widget and delete its files. The example uses default XDG locations.

```sh
rm -f ~/.local/opt/rationgeist/Rationgeist.AppImage \
      ~/.local/opt/rationgeist/.Rationgeist.AppImage.previous \
      ~/.local/share/applications/rationgeist.desktop \
      ~/.local/share/icons/hicolor/256x256/apps/rationgeist.png \
      ~/.config/autostart/rationgeist.desktop
```

Preferences and alert history remain in `~/.config/rationgeist/rationgeist.conf`. Delete that file separately for a full reset. Removing Rationgeist leaves Codex and its sign-in untouched.

## Releasing a version

On a clean checkout of the main branch, bump the version in CMake, commit and push. Run `packaging/release.sh` with Docker installed and GitHub CLI signed in. The script verifies the commit, builds both packages, runs the tests and publishes the tag and binaries to the existing repository. It leaves visibility unchanged.

[The optional Actions workflow](../packaging/release.yml.example) is a template. To use it, a maintainer with workflow access can put it at `.github/workflows/release.yml`. With that workflow enabled, push a version tag instead of running the release script. Pull requests and manual runs only build and test.
