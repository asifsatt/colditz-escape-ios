# Colditz Escape for iOS

For iPhones and iPads with iOS 15 or later.

## Build and install with a Mac

1. Open `ios/ColditzEscape.xcodeproj` in Xcode 15 or later.
2. Select the **ColditzEscape** target, then **Signing & Capabilities**. Pick your team, and change the
   bundle identifier (`com.example.colditzescape`) to something of your own.
3. Connect your device, select it at the top of the window, and press Run.

With a free Apple ID, the app has to be installed again every 7 days.

## Build without a Mac

Push this folder to a GitHub repository of yours. The **iOS** workflow builds
`ColditzEscape-unsigned.ipa`, which you can download from the run's page. It has to be signed with your
Apple ID by a sideloading tool, such as AltStore or Sideloadly, before it can be installed.

## How it fits together

| Folder | Contents |
| --- | --- |
| `/` | The game engine, shared with the desktop versions. iOS changes are inside `#if defined(COLDITZ_EMBEDDED)` |
| `port/` | What the engine needs instead of GLUT, OpenGL and a sound driver. Plain C, and runs anywhere |
| `port/colditz_embed.h` | The interface between the two sides |
| `ios/App/` | The app: Metal display, sound, touch controls, game controllers, keyboard, title and help screens |

The engine draws to a 480x272 picture in memory, which Metal scales to the screen. It runs on its own
clock, 60 steps per second, so the speed of the game doesn't depend on the display.

After adding source files, run `python3 ios/generate_project.py` to update the Xcode project.

## Tests

`port/tests/run_tests.sh` builds the engine for your computer, and plays it with memory checks on.
It needs a C compiler with AddressSanitizer (on Linux, `CC=gcc`).

## Licence

GPL v3 or later, like the original. The game's data files belong to their respective owners.
