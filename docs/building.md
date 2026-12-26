# Building Bloodia

What each folder holds, and how to run and check Bloodia on each system.

## Layout

| Folder | Holds |
|---|---|
| `app/` | What Bloodia is on every system: the window's state and view, and the few things it asks of the engine |
| `store/` | Saves the session, history and bookmarks to disk, and loads them back |
| `importer/` | Reads other browsers’ files without changing them |
| `engine/` | The binding to the engine's C table on Linux, and a stand-in engine for tests |
| `linux/` | The library the engine loads on Linux |
| `mac/` | The Blood executable and its Objective-C bridge to Chromium on macOS |
| `skin/` | How the window looks: plain view data in, what the person did out. `skin/pictures/` loads its font and pictures from `look/`, and `skin/gallery/` draws every state to a PNG |
| `patches/blood-ui/` | Our changes to Blood's `ui` at v0.0.22, as numbered patches. [`changing-ui.md`](changing-ui.md) says how to make one |
| `tools/` | `install` installs Bloodia for you; `run` builds and starts it; `linux-app` and `mac-app` make the finished program; `get-blood`, `get-engine` and `get-ublock` fetch what it needs, pinned and checked |

## Install

`tools/install` builds the finished program and installs it for you alone. Run it again to update, with Bloodia closed.
`tools/install --remove` takes everything out again but your profile.

**On Linux** the program goes to `~/.local/lib/bloodia`, with a `bloodia` command in `~/.local/bin` and a menu entry with its
icon. Ubuntu 24.04 asks for your password once. Chromium's sandbox, which keeps web pages away from your files, needs user
namespaces, and Ubuntu gives those only to programs that a file in `/etc/apparmor.d` names. The install adds
`/etc/apparmor.d/bloodia-` with your user number. It allows `~/.local/lib/bloodia/ardia` user namespaces and nothing else. That
program lies in your own folder, so anything that already runs as you could put another in its place and get the same
permission. Updates don't ask again, and `--remove` takes the file out.

Bloodia keeps the key to your cookies in the desktop's keyring. If you log in without a password there may be none yet, and
the desktop then asks you to choose a password for a new one at the first start. Pages wait until you have answered.

**On a Mac** the app goes to `/Applications`, or to `Applications` in your home folder if you can't write there. It is signed for this computer
only, so don't pass it on. Every build is a new program to macOS, which may therefore ask once after an update for your login
password: Bloodia wants to read the key to your profile's cookies. Choose Always Allow. `--sign IDENTITY` signs with an
identity from your keychain instead, and with a Developer ID the question doesn't come.

## What `tools/run` opens

`tools/run [URL]` builds Bloodia and opens your own profile: tabs, sign-ins and settings are there again at the next start. It
is in `~/.local/share/bloodia` on Linux and `~/Library/Application Support/Bloodia` on a Mac. Only one Bloodia at a time can
have it open. A second one says so and ends.

`tools/run --fresh [URL]` starts with an empty profile and removes it at the end. Use it for tests. On Linux
`BLOODIA_PROFILE` can name a folder of its own to keep.

## Run on Linux x86-64, Wayland or X11

On Ubuntu 24.04:

```sh
sudo apt-get update && sudo apt-get install $(cat linux/packages.txt)
tools/run https://example.com/
```

`tools/run` uses native Wayland when `WAYLAND_DISPLAY` is set outside an X11 session. Otherwise it uses X11.
On Wayland the engine reads the shared display and handles page input. Blood draws the window, and the pages lie below its
surface. On X11 each page is a window of the engine inside Bloodia's, so the command bar cannot dim the page there.

Bloodia draws its own title bar, and leaves it out where the desktop insists on one. "Match system" asks the desktop's
settings portal and follows it; without a portal Bloodia is dark. The font, pictures and icon lie beside the library, where
`tools/linux-app` puts them. Wayland desktops find an app's icon through its menu entry, which `tools/install` adds.

[uBlock Origin](https://github.com/gorhill/uBlock) is built in, unchanged but for one line that gives it its id. It is on in
every profile until it is turned off in the settings, under Extensions. A profile's first page waits until it is ready, but
not without end. It keeps its filter lists up to date by itself, from their makers' servers.

When a page wants the camera, the location and the like, the engine asks in a white box of its own over the page. Bloodia
cannot draw it: the engine does not tell an app on Linux of the question. Before an extension is added, or may do more, Bloodia
asks by itself on every system, and `app/extension_question.blood` has the rules.

The first run downloads the compiler and the engine (about 300 MB). On Ubuntu 24.04 the engine stops with a message about its
sandbox, because the permission that `tools/install` adds is for the installed program only. In a throwaway machine,
`sudo sysctl kernel.apparmor_restrict_unprivileged_userns=0` allows every program user namespaces. Never pass `--no-sandbox`.

### Check on Linux

```sh
export PATH="$(tools/get-blood):$PATH" BLOOD_CC="$PWD/tools/clang"
blood check
blood lint app store importer engine engine.fake linux skin skin.gallery skin.pictures
blood test app/ store/ importer/ engine/ linux/ skin/
mkdir -p build
clang-19 importer/profile_tests.c -o build/profile-tests && build/profile-tests
clang-19 importer/sqlite_tests.c importer/profile.c importer/image.c importer/table.c -lsqlite3 -o build/sqlite-tests && build/sqlite-tests
clang-19 importer/leftover_tests.c importer/profile.c importer/image.c importer/table.c -lsqlite3 -o build/leftover-tests && build/leftover-tests
clang-19 importer/table_tests.c importer/profile.c importer/image.c importer/table.c -lsqlite3 -o build/table-tests && build/table-tests
clang-19 importer/image_tests.c -lsqlite3 -o build/image-tests && build/image-tests
clang-19 importer/plist_tests.c -o build/plist-tests && build/plist-tests
```

Three tests open real X11 windows, and two of them need `xdotool`. Run them on a display without a window manager, such as
`xvfb-run`: one would hand the keyboard to each new window. Without X11, add `--skip-tag x11`.

### See the look on Linux

On a computer with the packages above and `mesa-vulkan-drivers`, no screen needed:

```sh
blood build skin.gallery.main -o build/gallery && mkdir -p build/look && build/gallery build/look
```

It writes one PNG for each state, at twice the size, to hold beside the sizes and colors in
[`look/README.md`](../look/README.md).
`build/gallery build/look moves` draws how the new tab page's blood moves, nine moments of each event to a picture.
`moves-film` instead of `moves` writes every frame, to make films from.
The `scripts` scene needs fonts for its scripts: `fonts-noto-core fonts-noto-cjk fonts-noto-color-emoji`.

## Run on Apple Silicon

You need macOS 15 or newer with Xcode Command Line Tools 16.3 or newer.

```sh
tools/run https://example.com/
```

The URL is optional. The command checks the Ardia 0.2.53 ZIP against its pinned SHA-256, extracts only
`Chromium Framework.framework` and builds `build/Bloodia.app`. The framework and its helper apps keep their
original signatures.

`tools/mac-app` makes the same `build/Bloodia.app` without starting it. `--sign IDENTITY` signs it with an identity from the
keychain, and `--release` has Blood optimize it. The number of commits is its version.

Chromium runs the application loop. Blood opens and draws the visible windows. For each one the engine owns a window
that is never seen: it holds the pages, and the engine's own dialogs come up over it. The shown page's native view sits
in Blood's window, below Blood's drawing.

A new installation keeps its cookie key in the login keychain as “Bloodia Safe Storage”, account “Bloodia”.
Unlock the login keychain before the first launch. Bloodia checks the key before it starts the engine.
For updates, keep the same Developer ID team and bundle identifier and meet the installed app's signing requirement.
Ad hoc and self-signed builds, such as those of `tools/run`, can get a password prompt after an update. An existing profile
keeps its key.
See [the Mac upgrade notes](verdict.md#the-mac-cookie-key).

### Check on macOS

```sh
export PATH="$(tools/get-blood):$PATH"
blood check
blood lint app store importer mac skin skin.pictures
blood test app/ store/ importer/ mac/ skin/
mkdir -p build
clang importer/profile_tests.c -o build/profile-tests && build/profile-tests
clang importer/sqlite_tests.c importer/profile.c importer/image.c importer/table.c -lsqlite3 -o build/sqlite-tests && build/sqlite-tests
clang importer/leftover_tests.c importer/profile.c importer/image.c importer/table.c -lsqlite3 -o build/leftover-tests && build/leftover-tests
clang importer/table_tests.c importer/profile.c importer/image.c importer/table.c -lsqlite3 -o build/table-tests && build/table-tests
clang importer/image_tests.c -lsqlite3 -o build/image-tests && build/image-tests
clang importer/plist_tests.c -o build/plist-tests && build/plist-tests
clang -fobjc-arc -std=c17 -framework AppKit -framework Security mac/storage_tests.m -o build/storage-tests
build/storage-tests
clang -fobjc-arc -std=c23 -framework AppKit -framework QuartzCore mac/pages_tests.m mac/arrivals.m mac/ground.m mac/menu.m mac/pages.m mac/views.m mac/windows.m -o build/pages-tests
build/pages-tests
clang -fobjc-arc -std=c23 -framework AppKit mac/extensions_tests.m mac/extensions.m mac/downloads.m -o build/extensions-tests
build/extensions-tests
```
