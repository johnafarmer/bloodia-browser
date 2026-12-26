# How Bloodia looks

One thing lies behind the whole window, and websites are laid over it. The person chooses it: blood, which is there from the
start, the Cathedral, or a picture of their own. It shows in full on the new tab page and at the foot of the sidebar on
every other. Everything else is quiet: near-black stone, bone text, thin lines, small corners and very little red.

The Cathedral's picture was made with OpenAI's image tool, in the style of an engraving, and is called the engraving here.
A cloaked walker climbs the foot of the sidebar; a new tab uncovers the abbey the steps lead to.

Sizes here are logical pixels, measured in a mockup of a 1440 by 960 window with a 280 sidebar.

## Rules that hold everywhere

- **Red is scarce.** It marks the selected tab's edge and fade, the focused pane, the chosen theme, sliders, the text cursor
  and new tab line, and the moon. The one thing that adds to it is blood: in tab rows and pins, in the sidebar's left
  margin, under a loading tab's diamond, under the new tab line, on the engraving's steps, and in the pool and the body
  over it. Nothing else is red. Errors are amber, and a page that fails takes its blood away.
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

## What lies behind

| | Moving blood | Cathedral | Your picture |
|---|---|---|---|
| New tab page | A body of blood over the address line, a pool in the window's foot, words in the middle | The engraving and the moon, words at the left | The picture, words in the middle |
| Foot of the sidebar | The pool | The walker | The picture |
| Right of the command bar | Nothing, the rows have the width | The abbey's window | Nothing, the rows have the width |
| While a page loads | The drop under the tab's diamond | That, blood on the steps and the drop under the new tab line | The drop under the tab's diamond |

One choice holds for every window. A person makes it on the settings page, in Appearance under "New tab". Choosing a
picture while there is none asks for one, and the earlier choice stays until it is there.

**The pool** is 30 deep in a window 960 high at the least, 82 at the usual amount and 135 at the most, and as much deeper
or shallower as the window is higher or lower. At 0 there is no pool and no body, and the page is plain.

The body and its drops are measured from the middle of the space over the address line, and shrink with the column. No blood
touches the line. The window needs a moment after its first frame before it can draw blood. Until then the page is plain and
its words are there, and then the blood fades in. That happens once for each window.

**A picture** is made just big enough to fill the window, from its middle. Dim darkens it, from 0 to 80%, 30% at the start,
in the light window too: a pale wash turns a photo grey. While it is read, the page is plain and its words are there, and
then the picture fades in. On Linux the title bar stays solid over it.

Words on a picture have a contrast of at least 4.5, because the picture is looked at when it is read: how dark and how
light it is in each of 32 by 24 places. Detail smaller than about 6 does not count, which is half a letter.

- The words are bone. On a picture so bright that ink needs next to no help, they are ink, in both themes.
- Whatever contrast is still missing comes from a shade around the words. It has its full strength under them, reaches at
  least 420 past them and has no edge. Most photos at the usual dimming need little of it.
- Secondary text is nearer to the text's color there: `#ccc2bb` for bone and `#352b2c` for ink.
- Typing never turns bone into ink, because the choice counts every place a recent page can have.

**The small picture of each choice** is 229 by 148, as large as a theme card's, or smaller in a narrow window. It is a part of
the page brought near, not the whole page: the body over its pool at 0.36 of its size, the abbey's great window with the
arches beside it, or the person's picture with its dimming. While there is no picture that card is an empty frame with a
sign to put one in. With no blood on the page the blood's card shows the usual amount.

**The theme cards** show the whole window small, in their own theme: a few tabs at the left, the body over the address line
and the pool in the foot. The one that follows the system is dark, and light at the right of a slant. They show the blood
whatever lies behind the new tab.

**When tabs reach the pool or the picture** the window color is drawn over it inside the sidebar, solid down to 16 below the
last row. In a window 960 high it clears over the next 420 for a picture, so no band shows. For the pool that is 140, or
less when the pool begins sooner, but at least 40. A list that scrolls covers it all.

## The engraving

`W` and `H` are the window's size and `S` is the sidebar's width. The picture is 1586 by 992.

1. Scale it by `s = max(min((W - S) / 1132, H / 930), S / 454)`.
2. Place it so picture point (454, 964) sits where the sidebar's right edge meets the bottom of the window.
3. If the picture ends before the window's right edge, fade its last 420 picture pixels into the window color.

It fills the window behind everything, title bar included. Websites and settings cover it; the new tab page does not. This
holds at the three window sizes drawn, and at sidebar widths of 200, 280 and 400.

**When tabs reach the walker** the window color is drawn over the picture inside the sidebar, below the tabs:

- It is solid down to 16 below the last row, or to `H - 270 * s` if that is lower, then clears over the next `140 * s`.
  With few tabs the walker shows in full; as tabs approach, the walker sinks into shadow. No title crosses the picture.
- When the list would come within 20 of the window's foot, the whole sidebar is solid and the list scrolls. New tab
  then stays fixed at the foot under a line, in a strip 48 high, and the list fades out over 26 above it. The scroll
  bar is 5 wide, 3 from the sidebar's edge.

## New tab page

**Over blood or a picture** the words stand in the middle of the page, sidebar shown or hidden:

- The column is 520 wide in a page 1160 by 960. It grows and shrinks with the smaller of the two, down to 416, and keeps
  24 free at each side.
- The crimson line is 452 down in a window 960 high, and in the same part of any other.
- Recent pages start 24 below in rows of 36, and stop 24 above where the deepest pool would be. In a small page the sizes
  are the Cathedral's small ones, and the hosts stay while the column is at least 400 wide.

**With the Cathedral** the page is made for its picture. The moon is its own image, and it appears only here. Positions are
in picture pixels, multiplied by `s`, and measured from the sidebar's right edge and the window's foot.

| Part | From sidebar | Top above foot | Width |
|---|---|---|---|
| Moon | 62 | 777 | 37 |
| Address line | 64 | 644 | 459 |

The address line is 52 high with 25 px text, a 1 px crimson line under it, and a 9 px outlined diamond at its middle.
Recent pages start 26 below in rows of 36 at 15.5 px. At 1000 by 700 the line is 44 high with 20 px text, the gap is
14, rows are 32 at 14.5 px, and the hosts are hidden.

There a drop also hangs under the line's diamond, and blood comes down the long stair while the page that was asked for
loads.

## Blood

Blood follows what happens and never holds it up. A film goes under a row's words and icon, and no blood ever lies over
a website or a control. These are the sizes at the usual amount. The walker, the steps and the long stair are the
Cathedral's: over the pool or a picture, a load shows in the tab's row alone. How the blood behind the page moves is under
[Motion](#motion).

| When | What it does |
|---|---|
| A tab is opened and picked | A drop, 4 in radius, gathers for 0.12 s at the edge of the row that was picked before. It falls down the margin, 6.6 from the window's left, and spreads over the new row in about a second |
| Another tab is picked | Nothing for 160 ms. A tab that is kept that long takes a film over 62% of its row or pin |
| A tab is closed | Its row's blood draws in to the edge as a bead, lets go after 0.27 s and runs down the margin. It is used up after about 180, some 1.2 s after the close |
| A page loads | A drop swells under the row's diamond, up to 3.4 in radius. For the picked tab, blood also comes down the steps past the walker, and rests at each edge before it falls |
| The page is ready | The drop lets go after 0.07 s. In the picked tab it spreads over the row from below; the steps clear from the top within 1.7 s, and a puddle at their foot fills in 1.3 s and is dry after 3.4 s. The dry puddle stays |
| The page fails, or none comes | The drop dries up in 0.4 s and the steps in 1.4 s |

- There is one falling drop or film and one bead at a time. A new one takes the old one's place.
- How far a load has come is what the engine says, and a little more over time. When the engine says nothing, the blood
  slows down short of full. Either way it rests after 6 s.
- On the new tab page the long stair takes the first 60% of a load. The drop under the line rests at 3 in radius and
  swells to 7.
- The steps are places in the engraving, so the blood on them moves and scales with it, and the walker's shadow lies
  over it.

**When it does not show:**

- For the first 0.25 s of a load. One that is over within 0.4 s leaves only the dry puddle.
- There is no fall when the row before is a pin, folded away, out of sight or below the new one. The film starts at the
  new row's own edge.
- Once the list scrolls, the steps past the walker are covered. The diamond's drop still shows the load.
- A pin has no diamond, so only the steps show its load. Without them it shows none.
- At 0 on the slider nothing is drawn.

**How it looks:** a dark, wet body lit from the upper left, with one small warm glint and a red glow at the far edge.
On the steps it takes on the stone's light and shade. In light a film is thinner and paler, and its front is still the
darkest place. A title over a film keeps a contrast of at least 4.5 in both themes, in a window without the keyboard
too. The one exception is the glint in dark, for the moment it passes.

**The blood slider** is on the settings page, below the choices for the new tab: a channel 5 high that fills with crimson up
to a 9 px diamond. It goes from 0 to 100. 50 is the usual amount: a small mark stands there, and the pointer catches on it
within 2. Left and Right move it by 5, Home and End go to the ends. Every window follows at once, blood already on
screen included. The amount is kept with the other settings, in `state/settings` in Bloodia's own folder.

- **Below 50** everything shrinks, and in the last few steps it also fades.
- **At 100** drops are 1.45 times as large, or 1.3 under a diamond, and two small ones follow a falling one. The
  trickle is 2.3 times as thick and drips from the edge of every step, the puddle is 2.1 times as large, and a film
  floods its whole row and lasts 1.7 times as long.

**With less motion** nothing falls, spreads or runs. A drop under the diamond and blood standing halfway down the steps
mean loading. No drop and the dry puddle mean done.

## Command bar

920 wide, 330 from the left and 150 from the top. The rest of the window dims under `#050506` at 50%.

- A 1 px frame line, 5 of space, then a second fainter line. A 9 px outlined diamond sits on each outer corner.
- The input row is 70 high with 24 px text. The diamond trim runs under it, 20 in from each side.
- Result rows are 42 high, 4 apart, at 15.5 px, inside padding of 10 above and below and 8 at the sides. The host
  follows the title in secondary text; "Switch to tab" sits at the right.
- With the Cathedral, the abbey's great window fills the right 226, aligned to its top, and fades into the panel color over
  30% at its left, 26% at its right and 26% at its foot.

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

## Downloads

**The button** in the profile row is 30 px. While files come in its icon is 15 px, moved up 2.5, over a line 16 by 2 at 7
from the left and 23 from the top: edge color, filled in bright from the left by all that is here of all that is expected.
A 7 px diamond at the top right says that a file came and the list was not opened since (outlined, bright), or that one waits
for an answer (solid amber), which goes before the other.

**The list** is a framed panel, 400 wide, 40 below the top of the profile row.

- A head of 48 with "Downloads" at 18 px and "Clear list" in secondary text, then the diamond trim, 20 in from each side.
  Clearing takes away only what has ended, and no files.
- Rows are 56 high, or 67 with a progress line, newest first with a faint line between them. An 18 px icon for the kind of
  file, the name at 15 px in bright text, a note at 14 px in secondary text. "Show the downloads folder" is the foot.
- A name too long for its row fades out before its last letters, which always show: they say what the file really is.

| State | Note | At the right |
|---|---|---|
| No name yet | "Preparing" is the name | Cancel |
| Coming in | A 2 px line, "32.4 MB of 52.1 MB, 4 seconds left". Size unknown: "32.4 MB" and no line | Pause, cancel |
| Paused | The line is in placeholder color, "41.0 MB of 96.2 MB, paused" | Resume, cancel |
| Waits for an answer | "Not a secure download" or "This type of file can do harm", amber with a warning icon | Discard, Keep |
| Done | Its size | Open, show in its folder |
| Done, but gone | The name is struck through, "Deleted" | |
| Cancelled | "Cancelled" | |
| Failed | "Failed: the disk is full", amber with a warning icon | |

Ctrl+J opens and closes the list, on macOS Cmd+Shift+J. A download that begins or waits for an answer opens the list, unless another panel is open. The page keeps the keyboard
then. Keep and Open take no press until the list has stood still for half a second, because a page can move it.

## A page asks

A page that wants the camera, the location and the like gets a strip across its top, from the page's left edge to its right.
The page moves down below it and comes back up when it goes. The strip is 64 high, in the command bar's color, with a 1 px
line below it in the command bar frame's color.

- The sign for the thing asked is 18, at 20 from the left. The words start at 50: the site's host in bright text, then the
  wish, both 17. Below: "Your answer is remembered for this site." at 14 in secondary text.
- "Not now", "Don't allow" and "Allow" stand at the right, 20 from the edge and 10 apart. They are 32 high with 14.5 text.
  The last two have a 1 px frame, corners of 3 and 14 at the sides, and look the same on purpose. "Not now" has no frame.
- The first Tab puts the keyboard, and its ring, on "Don't allow". Before that no key but Escape does anything, because it may belong
  to what the person does in the page. Then Tab and the arrows go from button to button as they stand, Tab around, and Enter and
  Space press. Only a key pressed anew counts, never one that is held on. Escape is "Not now". A press in the page gives it the
  keyboard, and the strip stays.
- No press and no key counts until the question has been in sight for half a second. The wait starts again when the
  question changes, its tab comes back or the window does.
- The host comes from the engine. One that is too long loses its start, never its end. A page inside another asks under its
  own host, then "inside" and the other's.
- When host and wish do not fit one line, the wish takes the note's place at 15. "Allow" is there only when the whole wish
  can be read.
- Over a page narrower than 700 the strip is 108 high and the buttons have a row of their own. Below 330 it is 232 high, the
  wish has up to three lines and each button its own row.
- A hidden tab's question waits until the tab is shown.
- A page that fills the screen leaves it to ask, and cannot fill it while it asks.
- The strip and the downloads list are never out together. While the person has the list open, a question waits until it is
  closed. A list that a download opened by itself goes when a page asks, and none opens then: the button's diamond tells.
- In split view the strip lies over the half that asks, below that half's header, and only that page moves down. The person's
  own half goes first when both ask. Over the other half the strip leaves the keyboard where it is; going to that half by
  keyboard puts it on the strip.

This is macOS. On Linux the engine asks in a box of its own, which Bloodia cannot draw.

## Site controls

The icon at the address's end opens a framed panel that hangs from the address line and crosses the sidebar's edge: 340 wide,
as tall as what is in it. The icon gets a 26 px ground in the pressed color while the panel is open.

- The site's icon and host, 21. Below them how the page came: a lock and "Connection is secure" with "Certificate from" and who
  signed it, or an amber triangle and amber words for an open connection, a page with open parts and a bad certificate.
- Rows 32 high: Camera, Microphone, Location, Notifications, Pop-ups, Sound. The answer stands at the right, bright when
  the person gave it and secondary when every site gets it. A press opens the choices in a context menu 150 wide, 5 below the
  row. There is no Autoplay row: the engine takes an answer about it and does nothing with it.
- Zoom: minus, percent and plus. A press on the percent goes back to 100%.
- "All site permissions" is the last row. It opens the settings at the list of answered sites, with this one unfolded.
- "Clear cookies and site data" turns the foot into a question with "Keep" and "Clear". The keyboard starts on "Keep". A line at
  the page's foot says whether it worked.
- Escape, a press outside, another tab and another site close the panel. A window too low for it scrolls it.
- Enter and Space count only when they are pressed anew, on the panel and in every menu. A key that is held on moves, but presses nothing.

## Keeping a password

After a sign-in on macOS a framed panel hangs from the address line, 420 wide: "Save this password for" at 15.5 and the host at 21.
It is about the page the person is in and stays until it is answered or that page goes on.

- User name and password in two lines 34 apart. The password is always twelve dots: its length is not told. "No user name" when none
  was typed, "Signed in with" and a host when another site did it.
- "Never for this site" without a frame, "Not now", and "Save", which is filled.
- A password that changed: "Update the saved password for". With two or more user names saved there, they are listed in rows 32 high,
  and the picked one has the check.
- The keyboard stays in the page, because many sites want a code typed next.
- No press counts in the first half second it is in sight, nor one held since before that or since another offer.
- Site controls, a menu, an extension's popup, the command bar and the downloads list take its place. The half second starts afresh after them.

### Saved passwords

A section of the settings page on macOS. Under "Saving" is the switch. Leaving the section or its tab locks it, and so does
closing its window. So does "Find a setting", whose results take its place and never name a saved login or site. What was
asked of the system by then does nothing. Going to another app only hides a password in sight.

- **Locked:** one row with a lock, "Your passwords are locked", and "Unlock", which has the system ask for Touch ID or the login
  password. No site is named and no number told.
- **Unlocked:** "4 saved passwords" with a search field 250 wide at the right, then rows 60 high: globe 16, host 16, user name 14.
  The password stands 288 from the right as twelve dots; the eye, copy and bin are 30 wide and 32 apart.
- A column under 560 has no dots, and a password that is shown follows the user name.
- The eye shows one password at a time. It goes after half a minute, and when the window loses the keyboard. One
  that was asked for comes only to a window with the keyboard, also after the system's login box.
- A copied password leaves the clipboard after a minute or when Bloodia quits. It does not go to other devices.
- The bin turns its row into a question. The keyboard is on "Keep". Enter and Space count only when pressed anew.
- **Never saved:** sites the person said never for, in rows 42 high. The bin has Bloodia offer there again. They show without
  unlocking only while nothing is saved.

## Extensions

**The buttons** the person has pinned stand in the address line, before site controls: 26 by 26 without a gap, each with a 16 px icon.
There is room for `max(1, floor((sidebar - 192) / 26))`: one at 200, three at 280, eight at 400. Bloodia's own pages have none.

- A button is filled with the pressed color while its popup, side panel or menu is open. One that has no use for the page has a gray icon
  at 50%, and a press opens its menu. Without a picture it has the puzzle sign.
- **A badge** is 11 high and at least 11 wide, 10 px bold in the window color on the text color, with 1 of the ground around it. It stands
  out 1 to the right of the button and 4 below. It never takes the color its extension asks for: many use red. It has four signs at
  most: 1,234 is "1k".
- Dragging a button changes the order of the pins. The others move aside at once.
- uBlock Origin has its button from the start, and stays out only when a person has taken it out.
- A right click opens a framed menu, 236 wide, 4 below the badge: Options, "Take out of the sidebar", "NAME in settings", Remove. The
  last leads to the extension's page in the settings, which asks first. What comes with Bloodia has no Remove.

**The puzzle button** stands in the profile row, 32 before downloads. A solid amber diamond says that an extension waits for the person
to decide. It opens **the list**, a framed panel 400 wide, 40 below the top of the profile row.

- A head of 48 with "Extensions" at 18 px, then the diamond trim, 20 in from each side.
- Rows are 44 high: a 20 px icon, the name at 15 px in bright text, the badge's words at 14 px in secondary text, then a pin and a gear, 30
  px each. What comes with Bloodia is first, then the pins in their order, then the others by name.
- The pin is filled and bright when the button is in the sidebar. The gear leads to the extension's page in the settings.
- One that is off has "Off" below its name, a gray icon at 50% and no pin. One whose new version wants more says so in amber and has
  "Decide" in the pin's place, which turns it on: the question comes before that.
- A press on a row is one on its button. The list stays until that opens a popup or a side panel, which then takes its place. With nothing to
  press, the row leads to the extension's page. A right click opens the button's menu.
- The foot has "Find more in the Chrome Web Store", in a new tab, and "All extension settings", 32 high each.
- Up and Down walk the rows. Enter counts only when pressed anew. A list too tall for the window scrolls between its head and foot.

## Extension popups

A press on an extension's button hangs a framed panel from the address line, like site controls. The page in it is the
extension's own and lies over the window, so the panel leaves it exactly its room and puts no color over it.

- The panel is the page's width and 16, at least 284. The head is 39 high: the button's icon, 16, or else a puzzle piece, the
  extension's name, 15, and a gear at the right that opens its page in the settings.
- The page is 25 by 25 to 800 by 600, as it asks, in the middle. Around it 7 to 15 stay free, as much below as beside. A
  see-through page shows white in light windows and the panel's color in dark ones.
- The panel comes with the page's first size, or after 200 ms without one, and follows each new size at once, without motion.
- A page that wants more height than there is below the address line has the panel move up as far as it needs, over the sidebar's
  head: to 15 from the window's top, and to 4 below the window's buttons on macOS and where it would reach them on Linux. A row that
  its top would cut through is covered whole.
- A page still larger than the room scrolls by itself. The engine on macOS can not have it do so, and there it is cut off. In a window too small for any of it the panel closes, and a line says so.
- Escape, a press outside, another tab, another panel, a second press on the button and the page itself close it. A hidden
  sidebar slides out for as long as it is open.
- A press on another extension's button closes it and opens that one's, in one press. From an extension's menu it is the same.
- On Linux the page gets the keys after a press in it, on macOS at once.

### The question about an extension

A framed panel, 420 wide, that hangs from the puzzle button. An extension belongs to the profile and reaches every page, so its question
does not look like a page's strip, and it crosses the sidebar's edge, where no page can paint. A hidden sidebar comes out for it.

- **Head:** the icon at 36, "Add NAME?" at 21 px, and "From the Chrome Web Store" when that is so. A long name is cut, our words never.
- **Every website** comes first, in a box with a frame line on the pressed color and an amber triangle: "Read and change everything on every
  website", "That includes what you type, passwords too."
- **The rest** follows "It may" in rows with a 16 px sign, at 15.5 px, 9 apart, in plain words. A sentence of the engine's without plain
  words stands as the engine wrote it. None is left out or cut. With more than six the panel scrolls, and the next one is cut in half to
  say so. Nothing asked for: "It asks for nothing special."
- **Cancel and Add** look the same. The keyboard starts on Cancel. Escape, a press outside, another tab and another panel are Cancel.
- Nothing counts in the first half second, nor a press that began in it. The wait starts again when the window comes back.
- **A new version that wants more:** "NAME wants more", then "Version 3.0 is off until you decide. This is everything it may do." The
  engine does not say what is new, so the panel does not either. "Keep it off" and "Allow and turn on"; "Remove" at the left, bare, leads to
  the extension's page in the settings.
- **An extension that asks for more in use:** "NAME wants more", "It would like to", "Don't allow" and "Allow".
- After Add, "Adding NAME" stands in place of the buttons until the extension is there. After 30 seconds: "NAME was not added", "It took too
  long. Try again on its store page.", "Close".
- A window too small for the question is a no, and a line at the foot says so.

## Side panel

A press on the button of an extension with a side panel opens it at the window's right, by the rules of split view: the page gets
a header of 40, then a gap of 7 with the handle, then the panel, up to the window's edge.

- 360 wide at first, 320 to 600, dragged at the gap. A double click there makes it 360 again. The width is kept.
- Its header has the extension's icon, 16, its name, 14.5, a gear that opens its page in the settings, and an X. There is no split button. With
  the person in the panel its header has the crimson line and the lighter color, and no page's has.
- The page keeps at least 220, and two pages 447. The panel gives way first. In a window too narrow for that it does not
  open, and a line says so. One that is open waits out of sight until there is room.
- A pair has one panel, right of both halves, never between them.
- It belongs to its tab. With another tab it is out of sight, and comes back as it was.
- Its button, the X and the end of its tab close it. Escape and a press outside do not.
- Until its page is there, its place has the page's color.
- Menus, the command bar and other panels of Bloodia's go over it, as over a page.
- **On Linux** the engine draws a panel of its own, white and inside the page, when an extension opens one by its own code. Two are
  never open: Bloodia's goes then, and does not open while the engine's is there. A line says so.
- In a dark window nothing bright shows while it opens: its place keeps the page's color until the extension's page is drawn.

## Split view, settings and Linux

- **Split:** each pane has a 40 high header with its host, a split button and a close button. The panes are 7 apart,
  with a 9 px diamond as the drag handle. The focused pane has a 2 px crimson line on top and a lighter header.
- **Settings:** a 220 wide list, then a column 770 wide. Page title 34 px, section titles 18, option
  names 16, notes 14. Themes are Blood dark, Blood light and Match system; a new tab has Moving blood, Cathedral or Your
  picture. The chosen card has a crimson border and a check. With Your picture chosen, a box below has a button for
  another picture and the slider for Dim. Switches are 36 by 20 and never red. The column has at least 32 beside it. Below 560 the list goes above the
  column, and the cards stand one below the other. The gear opens this page, the only home of settings. While it shows,
  its selected tab says so, and the gear stays as it is.
- **The list of sections:** the title "Settings", the field below it, and from 114 down rows 34 high, 37 apart. In a low window the
  rows scroll, and the title and field stay. General, Appearance, Search, Passwords, Privacy and sites, Tabs, Profiles,
  Web pages, Extensions, Shortcuts, Import and sync, Advanced, in this order. One is in the list once something in it
  works.
- **Finding a setting:** a line of its own, 169 wide and 34 high, with no box: "Find a setting" at 14.5 in the quietest text, its shortcut
  at the right, and a 1 px frame line at its foot. With the keyboard in it the line is bright and 2 px, and that is all its
  focus mark. With text it has an X. It never says "Search" and has no magnifier: on this page those mean the search
  engine.
- **What was found** stands in the column in place of the section, from the first letter on: "Found 2 settings" as the title,
  then for each section its icon and name at 18 with a small arrow, which leads there, and below it the settings themselves,
  as in their section and working right there. The name of a choice stands over its options at 16. A section found by its
  name alone has one row, "Open Advanced". The typed part of each word has a 1 px secondary line 3 below the letters:
  no fill, no bold, no red. In the list no row is chosen then, and sections without a result step back to the quietest text.
  With no match the title says so, and one line says what to do. Nothing of this moves. Below 560 the list
  gives way to what was found.
- **Sites you have answered** stand in Privacy and sites, in one box with rows of 46: an arrow, the site's icon, its host at 16, and at the right
  what its answers come to, "Location allowed" or "2 allowed, 1 blocked", at 14. Unfolded a site has "Take back all" at
  the right and a line of 40 for each answer beside a bracket like a tab group's: icon, name at 15.5, and a button 96 by 28 with an
  arrow. That opens Allowed, Blocked and Ask again, 150 wide, 5 below it. The note above says what is not there: permission to use cookies
  inside another site, which the engine neither lists nor takes back here. An answer for something Bloodia does not
  name in site controls can only be taken back. A site without a safe connection says "(not
  secure)" behind its host. A word the engine never used before reads "Not known". In a box narrower than 380 "Take back
  all" has a line of its own, so that the host always has room. Without any: "No sites yet", and "Most answers you give a site are listed here.". On Linux and macOS alike.
- **Extensions in settings:** which profile it is for, when there are several, with a choice
  130 wide whose menu is 232 wide and hangs 5 below it; then "Built in", which is uBlock Origin; then "Added by you", by name, with
  the way to the Chrome Web Store at the title's right. Rows of 66: the extension's icon at 24 with corners of 2, its name at 16, a
  note at 14, its switch, and an arrow of 15: the switch switches, and the rest of the row opens the extension's page. The note says which pages it may read, never less than is true. One that is off has its name in
  secondary text and its icon in gray at half strength. "Off. The new version wants more" is amber, with the button "Decide"
  in place of the switch, and shows only when it is certain. What a rule on the computer holds has no switch. An extension
  without an icon has the puzzle sign on the pressed color, and uBlock Origin the shield. In a box narrower than 380 the notes take
  the lines they need, and the buttons have lines of their own. Without any: "Nothing added yet", with the way to the store in the box.
- **One extension's page:** "Extensions" at 16 in secondary text with an arrow leads back, 28 below it the extension's icon at 32 and its
  name at 34. Then a box for on or off with its own short description on two lines at most, and under titles: what it may do, in rows
  of 46 with an icon, a longer sentence on as many lines as it needs, under "What it was allowed" for one that is off, because its new
  version can want more; the sites it may read and change, as three rows of 46 with a check;
  where it shows; and more. A part with nothing to say is not there. "Chosen sites" opens beside a bracket like a tab group's: a
  line of 36 for each site with an X, and a field with a frame line at its foot. Why a site was not added stands under the field in
  amber. A site is named as exactly what is allowed: `a.test`, `https://a.test`, or "a.test and every site under it". Removing asks in its
  row, with Keep and Remove looking the same and the keyboard on Keep. uBlock Origin has no choice of sites and no Remove, and a
  line says why. Tab passes the list of what it may do, which can be higher than the window.
- **Controls in settings:** rows 66 high in one box like the choices, name and note at the left, the control at the right.
  An amount has a slider like the blood's, with a mark only where the pointer catches. A button has an edge line and
  14.5 px text. A folder has the button "Change…", and its path is the note.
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
| The blood or a picture coming in behind the page | 0.7 s fade |
| Blood: a drop falling to a new row | 0.27 s from the row above, longer from further up |
| Blood: a film spreading and sinking in | 1.15 s |
| Blood: a closed row's bead running off | 1.2 s |
| Blood: the steps clearing and the puddle drying | 3.4 s |
| Blood: moving on by itself while a page loads | 6 s at most |

The engraving, walker, moon, trim and frames never move; blood does. It goes on for a while after the person did something
and then rests. A window at rest draws nothing but the text cursor's blink.

**The blood behind the page** moves in these places, and only where it can be seen:

| Where | What moves | Until |
|---|---|---|
| New tab page, front window | The body turns, drops fall, the pool answers | 10 s after the last pointer or key |
| New tab page, window behind another | All of it, once the window moves | 4 s after |
| Beside a web page or settings | Only the pool, once the window moves | 4 s after |
| Low power mode or a battery saver | Nothing by itself. It answers the window, a press and a new tab, 30 times a second | 3 s after |
| Less motion | Nothing. It is one still picture | |

- Blood is thick: small ripples go first. A falling drop makes a ring at most 3 high, a hard shake throws the pool about 30
  high and is over within 3 seconds, and no wave stands higher than 40.
- A press splashes the pool or breaks the body up, and held down it pulls. It never takes the keyboard or a control's press.
- macOS and X11 say where the window is, so the blood follows it. Wayland does not: there it moves when the window is taken
  by its title bar, let go or resized.

For people who ask for less motion, every change is instant, all blood stands still and the cursor does not blink.

## Not drawn yet

- Private windows. Settings lists a section once it works.

## Files

| File | What it is | Source |
|---|---|---|
| `assets/engraving-dark.jpg` | The engraving for dark, moon removed | Made with OpenAI's image tool. [`NOTICE`](../NOTICE) credits its references |
| `assets/engraving-light.webp` | The same in dark lines on a bone ground | Made from the same picture |
| `assets/moon.png` | The moon, clear around it, for both modes | Cut from the same picture |
| `assets/abbey-window.jpg` | The abbey's great window, for the dark command bar | Cut from the same picture |
| `assets/small-blood-dark.png`, `small-blood-light.png` | The blood on the theme cards | Drawn by Bloodia itself: `build/gallery look/assets small-blood` |
| `fonts/` | Libertinus Sans regular and bold, with `OFL.txt` | [Google Fonts](https://github.com/google/fonts/tree/e2332cf862ac3145c0ee5f24f04f4c1819b2410b/ofl/libertinussans), SIL Open Font License 1.1 |
