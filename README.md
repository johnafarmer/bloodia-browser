<picture>
  <source media="(prefers-color-scheme: light)" srcset="docs/pictures/new-tab-light.png">
  <img src="docs/pictures/new-tab-dark.png" alt="Bloodia with a new tab showing, and the sites of Blood, Anomaly and Ardia open in the sidebar">
</picture>

<h1 align="center">Bloodia</h1>

<p align="center"><strong>The front end of the Ardia browser, rewritten in Blood.</strong></p>

Ardia writes its desktop UI in Rust. Bloodia replaces that layer with [Blood](https://github.com/anomalyco/blood) on Ardia's own Chromium engine, unmodified. Web pages behave the same; everything around them is new.

## Still cooking

Bloodia is in active development, and this repository gets the latest several times a day. The goal is everything Ardia's desktop app does. The reason for the rewrite is performance; numbers go here once they have been measured properly.

## What works

Sidebar tabs with groups and pins, split view, command bar, profiles, session restore, downloads, find in page, site permissions, searchable settings, extensions from the Chrome Web Store, and ads and trackers blocked by uBlock Origin, on from the start. Runs on Linux (X11 and Wayland) and Apple Silicon Macs.

On a Mac it also saves passwords. On Linux it does not.

**On the way:** import from other browsers, bookmarks, a history page, private windows, and shortcuts you can change.

## Try it

Use it if you like. There are no packaged releases yet, so it builds from source, preferably on a spare machine or a virtual machine:

```sh
git clone https://github.com/johnafarmer/bloodia-browser
cd bloodia-browser
sudo apt-get update && sudo apt-get install $(cat linux/packages.txt)  # Ubuntu 24.04 only
tools/install
```

Then open Bloodia from the menu, or from Applications on a Mac. After a `git pull`, `tools/install` updates it. `tools/install --remove` takes it out and leaves your profile.

A Mac needs macOS 15 and Apple's Command Line Tools (`xcode-select --install`). Your system may ask for your password once: [docs/building.md](docs/building.md#install) says what for.

## Credits

[Ardia](https://github.com/ardia-browser/ardia) designed the app and builds the engine, and [Anomaly](https://anoma.ly) makes Blood. Bloodia is independent and not made or endorsed by either. This repository is a read-only copy and takes no issues or pull requests. Licensed under GPL-3.0 ([LICENSE](LICENSE)), with everything it builds on in [NOTICE](NOTICE).
