# Atoll's patches to GNOME Console

`atoll-51` is upstream's [console](https://gitlab.gnome.org/GNOME/console) tag `51.0` (the version in Debian sid) plus
the commits below, rebased onto every upstream tag. Every commit is written so that it could go upstream; offering one
there is done by hand, not by an agent.

| Commit | From | State |
| --- | --- | --- |
| terminal: Change the text size with a pinch | Atoll | carried |
| window: Have the bar at the thumb on a phone | Atoll | carried |
| style: Leave shortcuts out of a phone's menus | Atoll | carried |
| terminal: Select text by touch | Atoll | carried |
| po: Update German translation | Atoll | carried |
| window: Main menu as a sheet on a phone | Atoll, with [Priel](https://github.com/atoll-os/priel) | carried |
| tests: Destroy the window before its last ref | Atoll | carried |
| po: German words as in Atoll's other apps | Atoll | carried; "Close" goes once libadwaita asks its own translations |
| window: Fit above the keyboard of a phone sideways | Atoll | carried |
| window: Header bar buttons with Priel's touch style | Atoll, with Priel 0.0.9 | carried; the rule for `tabbutton` goes once Priel has it |
| window: Fit above the keyboard with large text | Atoll | carried; needed until libadwaita keeps the focus when a breakpoint applies ([atoll#362](https://github.com/atoll-os/atoll/issues/362)) |
| style: Search bar for a finger | Atoll, with Priel 0.0.9 | carried; goes once Priel's class covers a search bar |
| terminal: Whole context menu on a low screen | Atoll | carried |
| terminal: Tell the input method of an early focus | Atoll | carried; goes once VTE does it when it is realized |
| po: Shorter German words for links | Atoll | carried |
| tests: Early focus without the active window | Atoll | carried, with the one it tests |
| docs: List Atoll's patches | Atoll | stays here |

`meson test` covers them: `settings` (pinch), `window` (when the bar moves, the menu sheet, the height
above a keyboard, the buttons and the search bar for a finger), `select-dialog` and `terminal` (the text to select from,
the word under the finger, where the context menu opens, the keyboard in a new tab), `words` (German: the close button, the labels and the context menu at 150 %).

## Needs a patched VTE

VTE 0.84.3 claims every touch the moment it lands. That cancels scrolling with a finger, VTE's own long press, and the
pinch above. Atoll's archive carries VTE with a fix (`patches/vte2.91` in
[atoll-os/atoll](https://github.com/atoll-os/atoll)). With Debian's VTE the bar still moves; the rest does nothing.

## Not here

- **A row with Esc, Tab, Ctrl and arrows.** The on-screen keyboard of GNOME Shell shows it in every terminal, so it is
  fixed there ([atoll-os/gnome-shell-mobile](https://github.com/atoll-os/gnome-shell-mobile)).
- **A row or a page of [Priel](https://github.com/atoll-os/priel).** Only its menu sheet and its style for a finger fit a terminal. The feature
  `priel` of meson is `auto`: without the library the menu stays a popover. A package passes `-Dpriel=enabled`, so that a
  missing library stops the build.
