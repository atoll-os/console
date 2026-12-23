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
| docs: List Atoll's patches | Atoll | stays here |

`meson test` covers them: `settings` (pinch), `window` (when the bar moves), `select-dialog` and `terminal` (the text to
select from, the word under the finger).

## Needs a patched VTE

VTE 0.84.3 claims every touch the moment it lands. That cancels scrolling with a finger, VTE's own long press, and the
pinch above. Atoll's archive carries VTE with a fix (`patches/vte2.91` in
[atoll-os/atoll](https://github.com/atoll-os/atoll)). With Debian's VTE the bar still moves; the rest does nothing.

## Not here

- **A row with Esc, Tab, Ctrl and arrows.** The on-screen keyboard of GNOME Shell shows it in every terminal, so it is
  fixed there ([atoll-os/gnome-shell-mobile](https://github.com/atoll-os/gnome-shell-mobile)).
- **[Priel](https://github.com/atoll-os/priel).** None of its widgets fits a terminal, so there is no build option for it.
