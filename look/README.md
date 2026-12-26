# How Bloodia looks

One picture lies behind the whole window, and websites are laid over it. It was made with OpenAI's image tool, in the style
of an engraving, and is called the engraving here. A cloaked walker climbs the foot of the sidebar; a new tab uncovers the
abbey the steps lead to. Everything else is quiet: near-black stone, bone text, thin lines, small corners and very little
red.

Sizes here are logical pixels, measured in a mockup of a 1440 by 960 window with a 280 sidebar.

## Rules that hold everywhere

- **Red is scarce.** It marks the selected tab's edge and fade, the focused pane, the chosen theme, sliders, the text cursor
  and new tab line, and the moon. The one thing that adds to it is blood: in tab rows and pins, in the sidebar's left
  margin, under a loading tab's diamond, under the new tab line, and on the engraving's steps.
  Nothing else is red. Errors are amber, and a page that fails takes its blood away.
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

**The sign beside the host** is a closed lock only when the engine says the page came safely, and says it of the site in the
address. It is an open amber lock for an open address, a page with open parts and a certificate the engine does not trust, also
when the person let the page pass. It is a globe for anything else.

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

A drop hangs under the line's diamond, and blood comes down the long stair while the page that was asked for loads.

## Blood

Blood follows what happens and never holds it up. A film goes under a row's words and icon, and no blood ever lies over
a website or a control. These are the sizes at the usual amount.

| When | What it does |
|---|---|
| A tab is opened and picked | A drop, 4 in radius, gathers for 0.12 s at the edge of the row that was picked before. It falls down the margin, 6.6 from the window's left, and spreads over the new row in about a second |
| Another tab is picked | Nothing for 160 ms. A tab that is kept that long takes a film over 62% of its row or pin |
| A tab is closed | Its row's blood draws in to the edge as a bead, lets go after 0.27 s and runs down the margin. It is used up after about 180, some 1.2 s after the close |
| A page loads | A drop swells under the row's diamond, up to 3.4 in radius. For the picked tab, blood also comes down the steps past the walker, and rests at each edge before it falls |
| The page is ready | The drop lets go after 0.07 s. In the picked tab it spreads over the row from below; the steps clear from the top within 1.7 s, and a pool at their foot fills in 1.3 s and is dry after 3.4 s. The dry pool stays |
| The page fails, or none comes | The drop dries up in 0.4 s and the steps in 1.4 s |

- There is one falling drop or film and one bead at a time. A new one takes the old one's place.
- How far a load has come is what the engine says, and a little more over time. When the engine says nothing, the blood
  slows down short of full. Either way it rests after 6 s.
- On the new tab page the long stair takes the first 60% of a load. The drop under the line rests at 3 in radius and
  swells to 7.
- The steps are places in the engraving, so the blood on them moves and scales with it, and the walker's shadow lies
  over it.

**When it does not show:**

- For the first 0.25 s of a load. One that is over within 0.4 s leaves only the dry pool.
- There is no fall when the row before is a pin, folded away, out of sight or below the new one. The film starts at the
  new row's own edge.
- Once the list scrolls, the steps past the walker are covered. The diamond's drop still shows the load.
- A pin has no diamond, so only the steps show its load.
- At 0 on the slider nothing is drawn.

**How it looks:** a dark, wet body lit from the upper left, with one small warm glint and a red glow at the far edge.
On the steps it takes on the stone's light and shade. In light a film is thinner and paler, and its front is still the
darkest place. A title over a film keeps a contrast of at least 4.5 in both themes, in a window without the keyboard
too. The one exception is the glint in dark, for the moment it passes.

**The slider** is on the settings page, under the themes: a channel 5 high that fills with crimson up to a 9 px diamond. It goes from 0 to 100. 50 is the usual amount: a small mark stands there, and the pointer catches on it
within 2. Left and Right move it by 5, Home and End go to the ends. Every window follows at once, blood already on
screen included. The amount is kept with the other settings, in `state/settings` in Bloodia's own folder.

- **Below 50** everything shrinks, and in the last few steps it also fades.
- **At 100** drops are 1.45 times as large, or 1.3 under a diamond, and two small ones follow a falling one. The
  trickle is 2.3 times as thick and drips from the edge of every step, the pool is 2.1 times as large, and a film
  floods its whole row and lasts 1.7 times as long.

**With less motion** nothing falls, spreads or runs. A drop under the diamond and blood standing halfway down the steps
mean loading. No drop and the dry pool mean done.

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

## Framed panels

Panels in which Bloodia shows or asks something share one frame: a 1 px frame line, a second fainter line 3 in from the
outer edge, square corners, and a 7 px outlined diamond standing out on each corner. The panel ends at its outer line, with
no border of window color around it, and it neither dims nor blurs what is behind.

- One that hangs from the sidebar starts 12 from the window's left and crosses the sidebar's edge, over which no page can
  paint. It stays 15 off the window's right edge and foot; what does not fit scrolls inside.
- A pin strip or tab row that the panel's foot would cut through is covered whole.
- Controls on a panel fill with the chosen item's color under the pointer.

## Find in page

One framed line, 404 by 48, 16 below the page's top and 31 from its right. On a page narrower than 450 it takes the
page's width less 32. The marks in the page are the engine's own. In split view the page is the half the person is in: the
line lies below that half's header, and goes to the other half's own search when the person does.

- A 16 px search icon, the text at 16 px, then the count at 14.5 px in secondary text, a 1 by 20 edge line, and three
  30 px buttons 2 apart: previous, next, close.
- "3 of 17" says which match the page stands on. "No match" is amber, and previous and next are off. With nothing typed
  there is no count.
- The text keeps its room in a narrow half: a line under 300 has no count, and its search icon turns amber when there is no
  match. Under 232 the icon goes too.
- Enter goes on, Shift and Enter goes back, Escape closes. A press in the page gives it the keyboard and leaves the panel
  open; the text then has no cursor. Each page keeps its own search.

## Split view, settings and Linux

- **Split:** each pane has a 40 high header with its host, a split button and a close button. The panes are 7 apart,
  with a 9 px diamond as the drag handle. The focused pane has a 2 px crimson line on top and a lighter header.
- **Settings:** a 220 wide list with 34 high rows, then a column 770 wide. Page title 34 px, section titles 18, option
  names 16, notes 14. Themes are Blood dark, Blood light and Match system. The chosen one has a crimson border and a
  check. Switches are 36 by 20 and never red. The column has at least 32 beside it. Below 560 the list goes above the
  column, and the cards stand one below the other. In a window too low for the whole list it goes above too. The gear
  opens this page, the only home of settings. While it shows, its selected tab says so, and the gear stays as it is.
- **Sections in settings:** General, Appearance, Search, Passwords, Privacy and sites, Tabs, Profiles, Web pages, Extensions,
  Shortcuts, Import and sync, Advanced, in this order. One is in the list once something in it works.
- **Controls in settings:** rows 66 high in one box like the choices, name and note at the left, the control at the right.
  An amount has the slider above, with a mark only where the pointer catches. A button has an edge line and 14.5 px text.
- **Choices in settings:** one box with an edge line, a faint line between rows, 16 at the sides, and a 16 px check in secondary
  text at the right of the chosen one. Its name is bright, the others are in text. Search engines have rows of 42: the name
  at 16, then the host at 14. Ways to start have rows of 66, the note at 14 below the name. Under a pointer a row gets the
  chosen item's color.
- **Linux title bar:** 36 high, with the page title in the middle and minimize, maximize and close at the right, 32 by
  30 each. A line runs below it.

## Colors

The number is contrast against the window color. Text needs 4.5.

| Use | Dark | Contrast | Light | Contrast |
|---|---|---|---|---|
| Window and sidebar | `#050506` | | `#e3dcd4` | |
| Page behind sites | `#070709` | 1.01 | `#e3dcd4` | 1.00 |
| Settings, and a pane's header | `#0c0a0c` | 1.03 | `#eee8e1` | 1.12 |
| Command bar | `#0f0c0e` | 1.05 | `#f1ece6` | 1.16 |
| Raised cards, and the header of the pane in use | `#141013` | 1.08 | `#f1ece6` | 1.16 |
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
In dark, an icon of which less than a sixteenth stands out 3 to 1 gets bone, `#e3dcd4`, behind its clear part.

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
| Blood: a drop falling to a new row | 0.27 s from the row above, longer from further up |
| Blood: a film spreading and sinking in | 1.15 s |
| Blood: a closed row's bead running off | 1.2 s |
| Blood: the steps clearing and the pool drying | 3.4 s |
| Blood: moving on by itself while a page loads | 6 s at most |

The engraving, walker, moon, trim and frames never move. Only blood moves over them. Nothing loops except the text
cursor's blink, and a window at rest draws nothing else. For people who ask for less motion, every change is instant,
the blood stands still and the cursor does not blink.

## Not drawn yet

- Private windows, downloads and site controls. The downloads and site controls icons are drawn as off. Settings lists a
  section once it works.

## Files

| File | What it is | Source |
|---|---|---|
| `assets/engraving-dark.jpg` | The engraving for dark, moon removed | Made with OpenAI's image tool. [`NOTICE`](../NOTICE) credits its references |
| `assets/engraving-light.webp` | The same in dark lines on a bone ground | Made from the same picture |
| `assets/moon.png` | The moon, clear around it, for both modes | Cut from the same picture |
| `assets/abbey-window.jpg` | The abbey's great window, for the dark command bar | Cut from the same picture |
| `fonts/` | Libertinus Sans regular and bold, with `OFL.txt` | [Google Fonts](https://github.com/google/fonts/tree/e2332cf862ac3145c0ee5f24f04f4c1819b2410b/ofl/libertinussans), SIL Open Font License 1.1 |
