# Can a Blood app drive Ardia's engine?

**Yes, on Linux and macOS.** Bloodia takes the place of Ardia's own app inside the unmodified engine of Ardia 0.2.53. It opens
its own window, drawn by Blood's `ui`, with real web pages in it. Checked on December 25 and 26, 2026, in throwaway computers.

| | Linux, X11 | Linux, Wayland | macOS, Apple Silicon |
|---|---|---|---|
| Where | Ubuntu 24.04, Xfwm4, software graphics | Sway and labwc, no screen, software graphics | macOS 26 virtual machine |
| Tabs, windows, profiles, kept session | Works | Works | Works |
| A page asks for files or a folder, or saves one, with the system's own panel | Works | Works | Works |
| A video's picture in picture | Works | Works, but it goes behind the window that is clicked | Works |
| A file dropped on a page | Does not arrive | Works | Works |
| Panels over the page: command bar, menus, peeking sidebar | Works. The page behind the command bar is not dimmed | Works | Works |
| Keyboard shared with the page | Works. Fast typing across a change of tab or a new tab arrives whole | Works | Works |
| Left, right and middle button, sideways wheel | Works | Works | Works |
| Processor use while nothing happens | 0% | 0% | Under 1% of a core for Bloodia itself |
| Full screen: a film or a game in a page, and the window itself | Works | Works | Works |
| Two pages side by side, and changing their share | Works. Without a graphics card a growing page can show torn bits at its edge for a moment | Works | Works |
| Find in a page | Works | Works | Works |
| Downloads: list, pause, Keep or Discard, the folder they go to | Works | Works | Works |
| A site asks for the camera, the location and the like | The engine's own bubble | The engine's own bubble | A strip across the page |
| What each site may do: seen, changed and taken back | Works | Works | Works |
| Saved passwords | None: the engine never offers to save one | None, for the same reason | Works. No form fills in before a person picks an account |
| Settings, and finding one by typing | Works | Works | Works |
| uBlock Origin: on in every profile, off and on without a restart | Works | Works | Works |
| Extensions from the Chrome Web Store: the question before one is added, its button, its popup, its side panel, its page in the settings | Works | Works | Works |
| The keyboard in an extension's popup | After a press in it | After a press in it | At once |
| An extension's own shortcuts | None: the engine does not pass them on | None, for the same reason | Work |
| Every shortcut in the table | 60 of 62 checks. Xfwm4 takes Ctrl+Alt+arrows for itself | 62 of 62 checks | Works |

`tools/run` builds and starts Bloodia on each.

## Known faults

- **X11:** if the whole browser stands still for more than 660 ms right after a key press, X repeats that key by itself. X does
  so to any program that holds the keyboard the way Bloodia does.
- **Every system:** a shortcut the page may take first, such as reload, reaches Bloodia only after the page has seen it. On X11
  a key typed right behind it can get to the page before. On macOS, Ctrl+Tab is such a shortcut.
- **Every system:** a page that is slow to answer can miss letters typed right after a change of tab. They wait at most 0.4
  seconds for it.
- **Linux:** a page's first load in a new tab can show white for 0.1 to 0.2 seconds in the dark theme. The engine gives no clear
  sign that the page has drawn.
- **Wayland:** closing the shown tab lets the desktop through for one frame.
- **Every system:** the first page after a start comes clearly later with uBlock Origin than without, because it waits until uBlock
  Origin filters. The window comes as soon as ever. Nearly all of the time is uBlock Origin's own start: its process, its 96 script
  files and its saved filters. At the very first start, and when Bloodia was open only briefly before, it has none
  saved and builds them first, which takes longest.
- **Every system:** if uBlock Origin takes too long to get ready, the pages that waited open without it. Load them
  again once it is.
- **Every system:** if uBlock Origin cannot be loaded, Bloodia works without it and says so in its log at most. The switch in the
  settings still shows it as on.
- **Every system:** the store says "Add to Ardia" and "Remove from Ardia", and its "Remove?" box is a white one of the engine's. On
  Linux the engine also says in a white box of its own that an extension was added. Those words and boxes are the engine's.
- **Every system:** after "Only when you click it" was chosen for an extension, the first click on its button brings a white box of the
  engine's: "Reload this page to apply your updated settings". On macOS it is partly off the screen when the window stands at the
  left edge. "Reload" and "Cancel" stay in sight.
- **Every system:** where Google shows its cookie page before the store, "Reject all" does nothing while uBlock Origin is on. Opening
  the store again gets through.
- **Linux:** a side panel that an extension opens from its own code is the engine's: it stands inside the page, with a white header
  and no word to Bloodia. A press on the extension's button opens Bloodia's.
- **Linux:** an extension cannot open its popup by itself, only a press on its button does.
- **macOS:** a right click in an extension's popup or side panel opens no menu. The engine does not ask for one there.
- **macOS:** a popup taller than the window has room for is cut off, and the rest cannot be scrolled to. The engine lays it out for a
  size of its own and does not hear of the room.
- **macOS:** a `mailto:` link opens the mail app without a question, on any page and in an extension's popup or side panel. So does
  a script, without a press. The engine opens it by itself and does not tell Bloodia.
- **macOS:** a link for any other app, in an extension's popup or side panel, brings a white question of the engine's, with "Cancel"
  picked. Nothing opens without a yes. Bloodia is not told and shows no notice.
- **macOS:** when macOS asks for the login before it shows saved passwords, its box says "Ardia". The words are the engine's.
- **macOS:** at the first start macOS asks about notifications for "Bloodia" and "Chromium".

## The Mac cookie key

New installations use “Bloodia Safe Storage” in the login keychain. The browser links a small library that redirects
the engine's calls for that one item. Before starting, it checks the framework version and the addresses the loader
actually bound. The signed engine and its helpers stay unchanged.

On an empty profile Bloodia reads the key or, if absent, saves 16 random bytes encoded in base64 and reads
them back. Only then does it mark the folder and start Chromium. If access fails, the profile stays empty.
An interrupted first launch can use the same key even if Chromium has already written `Local State`.

An existing profile needs the same key. If the old item is newer than the Bloodia data folder, trusts only this
signature, opens without a prompt and unlocks a saved cookie, Bloodia can copy it under the new name. It skips
the copy if it finds the Ardia app or its data. It verifies the copy and leaves the original in place. Both then
hold the same secret. The move needs a private macOS function to check the trusted app's signing requirement.

If a check fails, the profile keeps using the old name and logs the reason. A system access prompt can then name
“Ardia Safe Storage”. Bloodia never creates a replacement key for a profile with data.

## The change to Blood's `ui`

The patches against v0.0.22, in `patches/blood-ui/`, applied in this order. Each can go once Blood offers the same.

| Patch | Lines added / removed | Adds |
|---|---|---|
| 0001, X11 | 44 / 0 | The window's id, its event descriptor, and leaving the keyboard to the page |
| 0002, macOS | 16 / 2 | Drawing from a run loop someone else owns |
| 0003, Wayland | 127 / 25 | A window on the engine's own display connection, with the page placed in it |
| 0004, every system | 84 / 18 | Right click, middle click and, on Linux, sideways scroll |
| 0007, macOS | 64 / 27 | Mouse and keys while the engine runs the loop, and the view Blood draws in |
| 0007, X11 | 96 / 0 | The keyboard passed between Bloodia's controls and the page |
| 0008, Wayland | 106 / 14 | Bloodia's controls over the page, and the keyboard passed between them |
| 0009, Linux | 334 / 86 | Letters the font lacks, from the system's other fonts |
| 0010, Linux | 134 / 45 | Emoji in colour |
| 0011, X11 | 42 / 2 | Many pages in one window |
| 0012, Wayland | 35 / 15 | Many pages in one window |
| 0013, Linux | 353 / 13 | A window that draws its own title bar and borders |
| 0014, X11 | 94 / 40 | Keys that stay whole and in order while the keyboard changes hands |
| 0015, Wayland | 19 / 6 | Held keys that repeat, for shortcuts and for the page |
| 0016, Wayland | 53 / 7 | A key let go in time does not repeat |
| 0017, Wayland | 10 / 1 | The letter a key would type, so typing stays in order |
| 0018, X11 | 12 / 2 | A click handled before the keys typed after it |
| 0019, Linux | 533 / 48 | Wet drops and spreading films |
| 0020, macOS | 276 / 9 | Wet drops and spreading films |
| 0021, every system | 71 / 0 | How long ago a movement began, for one worked out from its age |
| 0022, Linux | 14 / 3 | The whole screen for a window, and whether it has it |
| 0022, every system | 205 / 5 | A pool of blood with a body over it, as one shape |
| 0023, Linux | 289 / 39 | Drawing that pool |
| 0024, macOS | 229 / 30 | Drawing that pool |
| 0025, Linux | 50 / 33 | Two pages side by side, and which of them was pressed |
| 0026, every system | 10 / 1 | A key or a pointer step that draws no frame of what moves by itself |
| 0027, Linux | 25 / 3 | The newest frame in place of one that still waits for the screen, and a rest after a slow one |
| 0028, macOS | 31 / 3 | Keys and clicks at once while something moves, by keeping the screen's timer off the main thread |
| 0029, every system | 28 / 0 | Whether the window can draw the pool yet |
| 0030, X11 | 32 / 0 | How far the desktop moved the window |
| 0031, every system | 22 / 12 | A press that leaves the keyboard where it is |
| 0032, X11 | 19 / 0 | A plain ground where a page grows, until it has drawn there |
| 0033, Wayland | 96 / 3 | The same, as a layer that always lies below the pages |

## What Blood's `ui` lacks, and what it costs

These affect Bloodia's own controls, not the web page. Sizes are estimates from reading the code.

| Gap | Today | Rough size to close |
|---|---|---|
| Input methods | macOS has them. Linux has none: Wayland's code is off for want of two generated files, X11 has no code | Wayland: about 50 lines. X11: 2 to 3 files, 400 to 600 lines |
| Screen readers | Linux: a stub, switched off. macOS: the window's controls are read, the page is not | Linux: 2 to 3 files, 1,000 to 1,800 lines. macOS: 3 to 5 files, 200 to 400 lines |
| High-density screens on X11 | Always drawn at 100% | 2 files, 50 to 100 lines |
| Smooth resize on Wayland | The page and the window can be a frame apart | 2 files, 100 to 180 lines |

## What Bloodia refuses for now

On macOS, links on a page that open another app, except `mailto:`.

## Not tested

Real graphics cards, macOS 15, a real Mac screen, GNOME and KDE, several monitors, long sessions, a real camera or microphone,
Touch ID, input methods and screen readers in use.

## What this means

- **Biggest worry:** both sides move fast and promise nothing. The Linux engine table has a version number to check; the macOS
  classes have none. Blood is before 1.0. So both stay pinned, and each update means checking all of this again.
- **Second worry:** the patches. Most of them replace something Blood's `ui` does not offer an app with a page inside it, and
  each new version of Blood means fitting them again.
- **Installing:** `tools/install` is new and builds from source. On Ubuntu 24.04 it adds the permission the engine's sandbox needs.
