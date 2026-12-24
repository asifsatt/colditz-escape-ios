# Colditz Escape

A port of Aperture Software's Colditz Escape (C, GPLv3) to phones. One engine, two front ends:

- **Web** (the version people play): https://asifsatt.github.io/colditz-escape-ios/
- **iOS** native app: compiles in GitHub Actions, but has never been run on a device.

## Layout

- `/*.c`, `/*.h`: the original engine. Changes for the ports are inside `#if defined(COLDITZ_EMBEDDED)`, so desktop builds keep working.
- `port/`: replaces GLUT, OpenGL and audio with a software renderer, a fixed 60 steps/s clock and a mixer. `port/colditz_embed.h` is the
  only interface that front ends use.
- `web/page.html`, `web/files.c`: the web front end (WebGL2, touch, keyboard, gamepad, saves in localStorage).
- `ios/App/`: the native front end (Objective-C, Metal). See `ios/README.md`.
- `Colditz Escape/`: the 1991 game data. Read only.

## Commands

- Test the engine: `CC=gcc port/tests/run_tests.sh` (AddressSanitizer, 17 tests including random play). Run it after any C change.
- Build the web version: `pip install ziglang`, then `python3 web/build.py`.
- After adding iOS source files: `python3 ios/generate_project.py`.

## Rules

- Never edit the built files: `/index.html`, `/sw.js`, `/manifest.webmanifest`, `/*.png` and `web/dist/`. Edit `web/page.html`,
  `web/files.c` and `web/static/`, then build.
- GitHub Pages serves the top folder of `main`, so pushing a build to `main` makes it live.
- When the web version changes, raise the number in `CACHE` in `web/static/sw.js`, or offline copies stay old.
- Don't change the savegame layout or the order of `pending_function` in `game.c`, or the localStorage key prefix `colditz-escape/`:
  players' saves depend on them. Saves are not interchangeable between web and native builds.
- Menu text can only use characters from space to Z, in capitals.
- Design for landscape on an iPhone first.

## Not done yet

- The iOS app still has the smaller, unzoomed castle view. The web version has four zoom levels (`ZOOMS` in `web/page.html`).
- Neither version has been confirmed on a real iPhone by the developer: sound and touch in Safari need checking.
- The `gh-pages` branch is an unused early copy of the web build.
