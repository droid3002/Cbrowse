# Cbrowse — Third-party notices

Cbrowse is built from several open-source components. This file summarizes them
and where their license texts can be found.

## Cbrowse application code and browser front end

- `src/launcher.c`, `src/setup.c`, `app/**`, `scripts/**`
- License: **Mozilla Public License 2.0** — see `LICENSE`.
- Copyright (c) 2026 Cbrowse contributors.

## UXP XULRunner runtime (Goanna engine)

- Component: UXP XULRunner 6.6.0.1 runtime (Windows x64), including the Goanna
  rendering engine, SpiderMonkey JavaScript engine, NSS, NSPR, ICU and related
  libraries.
- Upstream: Unified XUL Platform (UXP), <https://repo.palemoon.org/MoonchildProductions/UXP>
  / <https://github.com/MoonchildProductions/UXP>
- License: **Mozilla Public License 2.0** and other compatible open-source
  licenses. The upstream copyright notice is included as
  `THIRD_PARTY_XULRUNNER_LICENSE.txt`; the full set of license texts is bundled
  inside the runtime (`omni.ja` → `toolkit/content/license.html`).
- Copyright belongs to Moonchild Productions and the UXP contributors.
- Cbrowse is an independent application. It is not affiliated with, endorsed
  by, or sponsored by Moonchild Productions. No rights are granted to the
  Pale Moon or Basilisk names or logos.

## miniz

- Component: miniz 3.1.2 (ZIP/DEFLATE library used by the installer).
- Upstream: <https://github.com/richgel999/miniz>
- License: **MIT** — see `src/third_party/miniz/LICENSE` (also installed as
  `LICENSE-miniz.txt`).
- Copyright 2013-2014 RAD Game Tools and Valve Software;
  Copyright 2010-2014 Rich Geldreich and Tenacious Software LLC.

## Trademarks

All other product names, logos, and brands are property of their respective
owners and are used for identification purposes only.
