# How Bloodia looks

One picture lies behind the whole window, and websites are laid over it. It was made with OpenAI's image tool, in the style
of an engraving, and is called the engraving here. A cloaked walker climbs the foot of the sidebar; a new tab uncovers the
abbey the steps lead to. Everything else is quiet: near-black stone, bone text, thin lines, small corners and very little
red.

Sizes here are logical pixels, measured in a mockup of a 1440 by 960 window with a 280 sidebar.

## Rules that hold everywhere

- **Red is scarce.** It marks the selected tab's edge, the focused pane, the chosen theme, the text cursor and new tab
  line, and the moon. Nothing else is red. Errors are amber.
- **Lines separate areas, not fills.** The near-black fills are almost the same, so keep the edge lines.
- **Corners:** 3 on rows, buttons and switches, 2 on site icons, 10 on the macOS window, 3 on the Linux window. Framed
  panels (command bar, theme cards, option lists) are square.
- **No blur.** The design does not use frosted glass, so macOS and Linux look the same.

## Sidebar

Width 280, with 12 of padding left and right. The page starts at the sidebar's edge, with a 1 px edge line and no gap.

From the top:

| Part | Height | Details |
|---|---|---|
| Header | 52 (Linux 44) | macOS window buttons 12 wide, 11 apart, first one 21 from the left. Then sidebar, back, forward, reload: 30 px buttons, 2 apart, at the right. On Linux the sidebar button sits at the left |
| Profile | 46 | Name at 25 px in bright text with a small arrow; downloads and settings buttons at the right |
| Address | 36 | A line above and below, no box. Lock 13 px, host, site controls 14 px |
| Pinned tabs | 36 a row | See below |
| Tab list | the rest | Starts 9 below the pins |

**Tab rows** are 34 high with 3 between them. Padding is 9 at each side; the site icon is 16, then 9 to the title at
14.5 px. A title too long for its row fades out over its last 16 px. Close and sound icons are 14 px at the right.

**Selected row:** a crimson fade across the row, a 2 px crimson left edge, bright text, and a close button.

**Groups:** a bold header row with a folding arrow. The group's tabs are indented 16, with a 5 px wide bracket line 10
to their left. There are 5 extra pixels below a group.

**A tab that fails to load** shows a warning triangle and "Didn't load" at 13.5 px, both amber.

**A split pair** shares one row: two halves with a thin line between them.

## Pinned tabs

Pins are a ruled strip hanging from the address line, so the two share that line. Each cell is 36 high including its
bottom line, with the 16 px site icon in the middle. A 1 px line divides the cells, and a 7 px outlined diamond sits
where each divider meets the line below.

- Columns: `min(max(3, floor((sidebar - 24) / 40)), 6, max(4, pins))`. So one to four pins use four columns, five use
  five, six or more use six, and a narrow sidebar gets fewer.
- Cells keep their column width. An unfinished row leaves the rest empty with the bottom line running on.
- No pins: no strip, and the tab list moves up.
- The selected pin has the same crimson fade and left edge as a selected row.

## The engraving

`W` and `H` are the window's size and `S` is the sidebar's width. The picture is 1586 by 992.

1. Scale it by `s = max(min((W - S) / 1132, H / 930), S / 454)`.
2. Place it so picture point (454, 964) sits where the sidebar's right edge meets the bottom of the window.
3. If the picture ends before the window's right edge, fade its last 420 picture pixels into the window color.

It fills the window behind everything, title bar included. Websites and settings cover it; the new tab page does not.
This holds at the three window sizes drawn, and at sidebar widths of 200, 280 and 400.

**When tabs reach the walker** the window color is drawn over the picture inside the sidebar, below the tabs:

- It is solid down to 16 below the last row, or to `H - 270 * s` if that is lower, then clears over the next `140 * s`.
  With few tabs the walker shows in full; as tabs approach, the walker sinks into shadow. No title crosses the picture.
- When the list would come within 20 of the window's foot, the whole sidebar is solid and the list scrolls. New tab
  then stays fixed at the foot under a line, in a strip 48 high, and the list fades out over 26 above it. The scroll
  bar is 5 wide, 3 from the sidebar's edge.

## New tab page

The moon is its own image, and it appears only here. Positions are in picture pixels, multiplied by `s`, and measured
from the sidebar's right edge and the window's foot.

| Part | From sidebar | Top above foot | Width |
|---|---|---|---|
| Moon | 62 | 777 | 37 |
| Address line | 64 | 644 | 459 |

The address line is 52 high with 25 px text, a 1 px crimson line under it, and a 9 px outlined diamond at its middle.
Recent pages start 26 below in rows of 36 at 15.5 px. At 1000 by 700 the line is 44 high with 20 px text, the gap is
14, rows are 32 at 14.5 px, and the hosts are hidden.

## Command bar

920 wide, 330 from the left and 150 from the top. The rest of the window dims under `#050506` at 50%.

- A 1 px frame line, 5 of space, then a second fainter line. A 9 px outlined diamond sits on each outer corner.
- The input row is 70 high with 24 px text. The diamond trim runs under it, 20 in from each side.
- Result rows are 42 high, 4 apart, at 15.5 px, inside padding of 10 above and below and 8 at the sides. The host
  follows the title in secondary text; "Switch to tab" sits at the right.
- `assets/abbey-window.jpg` fills the right 226, aligned to its top, and fades into the panel color over 30% at its
  left, 26% at its right and 26% at its foot.

**Diamond trim:** a 22 by 6 tile, repeated a whole number of times. Path: `M0 5.5H22 M11 .5L14 3L11 5.5L8 3Z`, stroke
0.8 in the trim color, no fill, at 50% strength in dark and 80% in light.

## Split view, settings and Linux

- **Split:** each pane has a 40 high header with its host, a split button and a close button. The panes are 7 apart,
  with a 9 px diamond as the drag handle. The focused pane has a 2 px crimson line on top and a lighter header.
- **Settings:** a 220 wide list with 34 high rows, then a column 770 wide. Page title 34 px, section titles 18, option
  names 16, notes 14. Themes are Blood dark, Blood light and Match system. The chosen one has a crimson border and a
  check. Switches are 36 by 20 and never red.
- **Linux title bar:** 36 high, with the page title in the middle and minimize, maximize and close at the right, 32 by
  30 each. A line runs below it.

## Colors

The number is contrast against the window color. Text needs 4.5.

| Use | Dark | Contrast | Light | Contrast |
|---|---|---|---|---|
| Window and sidebar | `#050506` | | `#e3dcd4` | |
| Page behind sites | `#070709` | 1.01 | `#e3dcd4` | 1.00 |
| Settings surface | `#0c0a0c` | 1.03 | `#eee8e1` | 1.12 |
| Command bar | `#0f0c0e` | 1.05 | `#f1ece6` | 1.16 |
| Raised cards | `#141013` | 1.08 | `#f1ece6` | 1.16 |
| Chosen settings item | `#20181c` | 1.17 | `#d5cbc2` | 1.18 |
| Faint line | `#241c20` | 1.22 | `#cbbfb6` | 1.32 |
| Edge line | `#43353b` | 1.76 | `#a8998f` | 2.03 |
| Command bar frame | `#6e5a5e` | 3.19 | `#8d7a75` | 2.99 |
| Diamonds and trim | `#8c5a5c` | 3.62 | `#8c5a5c` | 4.14 |
| Text | `#d8cfc8` | 13.27 | `#2a2123` | 11.53 |
| Bright text | `#efe7e1` | 16.67 | `#140e10` | 14.05 |
| Secondary text | `#9c8d88` | 6.38 | `#5f5251` | 5.50 |
| Placeholder | `#8f827d` | 5.49 | `#665957` | 4.94 |
| Field icons | `#8f8081` | 5.41 | `#665957` | 4.94 |
| Disabled icons | `#574c4c` | 2.47 | `#a4978f` | 2.09 |
| Crimson | `#b8292f` | 3.29 | `#a8232a` | 5.26 |
| Text cursor | `#d94848` | 4.82 | `#a8232a` | 5.26 |
| Error icon | `#e89c3d` | 8.98 | `#8f5300` | 4.54 |
| Error text | `#f6be70` | 12.14 | `#7d4700` | 5.57 |

**On a selected row**, contrast is against the strongest end of the fade, at the left:

| Use | Dark | Contrast | Light | Contrast |
|---|---|---|---|---|
| Fade, left to right | `#9e1b22` at 32% to 6% | | `#9e1b22` at 20% to 4% | |
| Title | `#efe7e1` | 14.13 | `#140e10` | 10.10 |
| Secondary text | `#b3a49e` | 7.17 | `#4a3e3d` | 5.40 |

Crimson is for lines, never for text in dark: it measures 3.29 there. In light, site icons get a 1 px outline of
`#1c1517` at 32%, so pale ones do not vanish.

## Type and icons

Libertinus Sans, regular and bold, on both systems. Bold is only for group names. Letter spacing in the sidebar is
0.01 em. Icons are [Lucide](https://lucide.dev) with a 1.75 stroke, 16 px unless a size is given.

## Motion

| What | Time |
|---|---|
| Switching or selecting tabs, hover, typing, opening the command bar or a new tab | Instant |
| Command bar closing | 80 ms fade |
| Tab opening or closing: the rows below slide | 120 ms |
| Tab group folding | 140 ms |
| Sidebar hiding or showing | 180 ms, no bounce |
| Dragging a tab or pin: neighbors make room | Spring, about 160 ms |
| Walker fading as tabs approach | 200 ms |
| Changing theme | 200 ms cross-fade |

The engraving, walker, moon, trim and frames never move, and nothing loops except the text cursor's blink. For people
who ask for less motion, every change is instant and the cursor does not blink. No one has yet seen these times running.

## Not drawn yet

- Split view, the settings page, private windows, downloads, site controls and find in page. The gear opens a menu with
  the three themes, and the downloads and site controls icons are drawn as off.
- A page's loading progress beyond the row's diamond.

## Files

| File | What it is | Source |
|---|---|---|
| `assets/engraving-dark.jpg` | The engraving for dark, moon removed | Made with OpenAI's image tool. [`NOTICE`](../NOTICE) credits its references |
| `assets/engraving-light.webp` | The same in dark lines on a bone ground | Made from the same picture |
| `assets/moon.png` | The moon, clear around it, for both modes | Cut from the same picture |
| `assets/abbey-window.jpg` | The abbey's great window, for the dark command bar | Cut from the same picture |
| `fonts/` | Libertinus Sans regular and bold, with `OFL.txt` | [Google Fonts](https://github.com/google/fonts/tree/e2332cf862ac3145c0ee5f24f04f4c1819b2410b/ofl/libertinussans), SIL Open Font License 1.1 |
