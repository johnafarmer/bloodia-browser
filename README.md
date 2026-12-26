# Bloodia

A browser written in [Blood](https://github.com/anomalyco/blood). Its window is drawn by Blood's `ui`; its pages come
from the Chromium engine that [Ardia](https://github.com/ardia-browser/ardia) builds, used unmodified.

Bloodia is early, and nothing is released yet. [`docs/verdict.md`](docs/verdict.md) says what works and what is missing.

It is an independent project, not made or endorsed by Ardia or by Anomaly, which makes Blood. The public repository is a
read-only copy: it takes no pull requests or issues.

## Layout

| Folder | Holds |
|---|---|
| `app/` | What Bloodia is on every system: the window's state and view, and the few things it asks of the engine |
| `store/` | Saves the session and history to disk, and loads them back |
| `engine/` | The binding to the engine's C table on Linux, and a stand-in engine for tests |
| `linux/` | The library the engine loads on Linux |
| `mac/` | The Blood executable and its Objective-C bridge to Chromium on macOS |
| `skin/` | How the window looks: plain view data in, what the person did out. `skin/pictures/` loads its font and pictures from `look/`, and `skin/gallery/` draws every state to a PNG |
| `patches/blood-ui/` | Our changes to Blood's `ui` at v0.0.22, as numbered patches. [`docs/changing-ui.md`](docs/changing-ui.md) says how to make one |
| `tools/` | `run` builds and starts Bloodia; `mac-app` makes the finished Mac app; `get-blood` and `get-engine` fetch what it needs, pinned and checked |

## Run on Linux x86-64, Wayland or X11

On Ubuntu 24.04, with a Vulkan driver:

```sh
sudo apt-get install $(cat linux/packages.txt)
tools/run https://example.com/
```

`tools/run` uses native Wayland when `WAYLAND_DISPLAY` is set outside an X11 session. Otherwise it uses X11.
On Wayland the engine reads the shared display and handles page input. Blood draws the window, and the pages lie below its
surface. On X11 each page is a window of the engine inside Bloodia's, so the command bar cannot dim the page there.

Bloodia draws its own title bar, and leaves it out where the desktop insists on one. "Match system" asks the desktop's
settings portal and follows it; without a portal Bloodia is dark. The font, pictures and icon lie beside the library, where
`tools/run` puts them. Wayland desktops find an app's icon through an installed desktop file, which Bloodia does not have yet.

When a page wants the camera, the location and the like, the engine asks in a white box of its own over the page. Bloodia
cannot draw it: the engine does not tell an app on Linux of the question. `linux/refuse.blood` holds what is refused.

The first run downloads the compiler and the engine (about 300 MB). Each run uses a fresh profile unless
`BLOODIA_PROFILE` names a folder. With that folder, windows and tabs come back at the next start. Chromium's sandbox needs user namespaces. Ubuntu 24.04 restricts
them by default, and the engine then stops with a message about its sandbox helper. In a throwaway machine,
`sudo sysctl kernel.apparmor_restrict_unprivileged_userns=0` allows them. Never pass `--no-sandbox`.

### Check on Linux

```sh
export PATH="$(tools/get-blood):$PATH" BLOOD_CC="$PWD/tools/clang"
blood check
blood lint app store engine engine.fake linux skin skin.gallery skin.pictures
blood test app/ store/ engine/ linux/ skin/
```

Three tests open real X11 windows, and two of them need `xdotool`. Run them on a display without a window manager, such as
`xvfb-run`: one would hand the keyboard to each new window. Without X11, add `--skip-tag x11`.

### See the look on Linux

On a computer with the packages above and `mesa-vulkan-drivers`, no screen needed:

```sh
blood build skin.gallery.main -o build/gallery && mkdir -p build/look && build/gallery build/look
```

It writes one PNG for each state, at twice the size, to hold beside the sizes and colors in
[`look/README.md`](look/README.md).
`build/gallery build/look moves` draws how the new tab page's blood moves, nine moments of each event to a picture.
`moves-film` instead of `moves` writes every frame, to make films from.
The `scripts` scene needs fonts for its scripts: `fonts-noto-core fonts-noto-cjk fonts-noto-color-emoji`.

## Run on Apple Silicon

Use a throwaway macOS 15+ computer with Xcode Command Line Tools 16.3 or newer.

```sh
tools/run https://example.com/
```

The URL is optional. The command checks the Ardia 0.2.53 ZIP against its pinned SHA-256, extracts only
`Chromium Framework.framework` and builds `build/Bloodia.app`. The framework and its helper apps keep their
original signatures. Each run uses a temporary profile, removed on exit.

`tools/mac-app` makes the same `build/Bloodia.app` without starting it. `--sign IDENTITY` signs it with an identity from the
keychain, and `--release` has Blood optimize it. The number of commits is its version.

Chromium runs the application loop. Blood opens and draws the visible windows. For each one the engine owns a window
that is never seen: it holds the pages, and the engine's own dialogs come up over it. The shown page's native view sits
in Blood's window, below Blood's drawing. `tools/run` keeps everything in a temporary folder. The app started by itself
uses `~/Library/Application Support/Bloodia`.

A new installation keeps its cookie key in the login keychain as “Bloodia Safe Storage”, account “Bloodia”.
Unlock the login keychain before the first launch. Bloodia checks the key before it starts the engine.
For updates, keep the same Developer ID team and bundle identifier and meet the installed app's signing requirement.
Ad hoc and self-signed builds can get a password prompt after an update. An existing profile keeps its key.
See [the Mac upgrade notes](docs/verdict.md#the-mac-cookie-key).

### Check on macOS

```sh
export PATH="$(tools/get-blood):$PATH"
blood check
blood lint app store mac skin skin.pictures
blood test app/ store/ mac/ skin/
mkdir -p build
clang -fobjc-arc -std=c17 -framework AppKit -framework Security mac/storage_tests.m -o build/storage-tests
build/storage-tests
clang -fobjc-arc -std=c23 -framework AppKit -framework QuartzCore mac/pages_tests.m mac/pages.m mac/windows.m -o build/pages-tests
build/pages-tests
```

## License

GPL-3.0, see [`LICENSE`](LICENSE). [`NOTICE`](NOTICE) lists the parts that come from others, and their licenses.
