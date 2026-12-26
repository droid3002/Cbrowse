# Cbrowse — Windows web browser

[![GitHub release](https://img.shields.io/github/v/tag/droid3002/Cbrowse)](https://github.com/droid3002/Cbrowse/releases)
[![License: MPL 2.0](https://img.shields.io/badge/License-MPL%202.0-blue.svg)](https://opensource.org/licenses/MPL-2.0)

## One-line Windows install

```
curl -L -o Cbrowse-Setup.exe https://github.com/droid3002/Cbrowse/releases/latest/download/Cbrowse-Setup.exe && Cbrowse-Setup.exe
```

## Overview

Cbrowse is a focused dark-themed web browser for Windows. The project bundles:

- A **C launcher/installer** (written in MinGW-w64 C, using the Windows API) that sets up the application directory, creates shortcuts, writes the uninstall registry entry, and starts the browser.
- A **XUL/JS front end** on the **Goanna** rendering engine (a Gecko-derived fork from the UXP project, based on Pale Moon/Uxp 6.6.0.1). The browser UI is built with XUL and styled with CSS, running inside the XULRunner runtime.

The installer does **not** require administrator privileges; it installs to `%LOCALAPPDATA%\Programs\Cbrowse` and creates per-user Start Menu and Desktop shortcuts.

## Features

- Dark theme for toolbar, tabs, address bar, and content area
- Back/forward/reload/stop/home buttons, address bar with URL/search handling and Secure/Mixed indicator
- Tab strip built from XUL `hbox` tabs + `deck` panels
- Per-tab progress listener (loading bar, status, security label)
- Dark start page (data URI with search form and quick links)
- Dark error page (`about:neterror` override)
- Link interception (`target=_blank`, Ctrl+click, middle‑click)
- Keyboard shortcuts: Ctrl+T/W/L/R, F5, Alt+Left/Right/Home, Ctrl+Tab/Ctrl+Shift+Tab
- Command‑line URL parsing (e.g. `Cbrowse.exe https://example.com`)
- IPv6‑first DNS disabled (`network.dns.disableIPv6=true`)
- No telemetry, no updates, no default‑browser check

## Build and packaging (for developers)

The `scripts/package-windows.sh` script builds the release artifacts:

1. Downloads the UXP XULRunner 6.6.0.1 Windows runtime (or uses a cached copy).
2. Builds `Cbrowse.exe` — the native C launcher (`src/launcher.c` + `src/launcher.rc`).
3. Extracts the runtime and copies the XUL/JS app (`app/`).
4. Creates a deterministic ZIP payload (`scripts/make_zip.py`).
5. Compiles `Cbrowse-Setup.exe` (`src/setup.c` + vendored `miniz` ZIP library + resources).
6. Bundles a portable ZIP (`Cbrowse-0.1.0-win64-portable.zip`).

Dependencies (on a developer workstation):
- `x86_64-w64-mingw32-gcc` and `x86_64-w64-mingw32-windres`
- `python3` (for ZIP creation)
- `curl` (for runtime download)
- `unzip` (for runtime extraction)

## License

- Cbrowse application code and installer: **MPL 2.0** — see `LICENSE`.
- UXP XULRunner runtime: **MPL 2.0** and other compatible open‑source licences (full text in `THIRD_PARTY_XULRUNNER_LICENSE.txt` and the runtime's `omni.ja`).
- miniz (ZIP library used by the installer): **MIT** — see `src/third_party/miniz/LICENSE`.

## Third‑party notices

See `THIRD_PARTY_NOTICES.md` for a complete list of components and licences.