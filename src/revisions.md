# WayQ revision history

## 1.1.0 (2026-12-04)

Since v1.0.0 (GUI only; no DSP or parameter changes):

- **RhythmEcho look and feel**: `GUIConstants.h` colour set replaced with the RhythmEcho palette (navy background, teal/gold brand colours, grey borders); button height, corner radius and icon stroke constants added. `WayQLookAndFeel.h` rewritten around Barlow: flat rounded buttons (border only when off), rounded combo box with chevron, rounded dark popup menu with dot tick, tooltip; rotary and linear slider painters kept.
- **Top bar**: new `TopBarIconButton.h` (from RhythmEcho, text-entry icon dropped) draws prev/next, preset management, undo, redo, tooltips, bypass and menu as vector icons; the old glyph-button class is gone; preset box matches button height.
- **Link button**: new `LinkIconButton` in `DoubleClickTextButton.h` draws the chain icon inside standard button chrome.
- **Graph and rail** (`OutFilterRow`): all colours remapped; control rail is a rounded filled panel with the small logo between the top channel buttons and the link button; large logo watermark top-right; wordmark stays Amarna, recoloured teal/gold; two dead paint blocks and unused locals removed.
- **Assets**: four Barlow weights and four SVGs (logo, logo with text, link on/off) added under `src/assets/`; Averia, Barlow Condensed, the bogus Open Sans file and the Way Music PNG removed; `CMakeLists.txt` binary-data list updated.
- **Naming**: Way Music → Way Audio in the menu, About box, EULA and notes.
- **Repo**: `.gitignore` now covers `claude/`, `src/graphify-out/` and `.claude/skills/`; the ten skill files are removed from the repo (kept locally).
- **Version**: 1.1.0 in CMakeLists; v1.1.0 in PluginProcessor.h.

## 1.0.0 (2026-07-08)

Since v0.1.1-alpha:

- **Mid/side mode** (#5): M/S encode/decode wraps the per-channel EQ inside the stereo layer — channel A EQs the mid, channel B the side; decode restores L/R after. New bool parameter (saves with presets, unlike bypass); polarity state is cleared and unavailable while in M/S. Channel tabs, tooltips, and copy-menu items relabel L/R ↔ M/S live.
- **Mix parameter** (#5): one dial, mode-dependent meaning — L/R: dry/EQ'd blend; M/S: mid/side balance (0 = mono mid, 100% = sides only). Level compensation keeps the travel flat. Mode-button clicks load that mode's default (L/R 100%, M/S 50%); preset loads and automation leave it alone.
- **Spectrum viewers** (#7): input/output taps around the DSP call feed FFT overlays behind the curve; top-bar toggles plus a right-click display menu (input/output/both/off, exclusive ticks) merged with the channel-copy menu.
- **Hover readout** (#4): freq/gain chip over non-control graph area, self-expiring, reusing the spectrum timer.
- **EQ curve edge artifacts** (#6, shared with RhythmEcho RE#126): unclamped frequency extrapolation for the curve only, dB capped at ±60 and clipped via the cell rect — curve reaches the display edges.
- **Delta/invert cycle** (#3): single click now cycles 0→1→2→0; double-click still resets.
- **Resizable GUI** (#8): fixed design-size layout scaled as one vector transform; corner-drag with locked aspect, size persisted in app prefs.
- **Layout rebuild** (#9): uniform 58px frame; graph cell ~2:1; right control rail (single centered column: L delta, L Pass/Bax, Link, dial, L/R–M/S, R delta, R Pass/Bax); channel tabs as real buttons in the left gutter (teal A / amber B active states); axis labels enlarged; link button full-width "Link".
- **Link-state fixes**: unlink returns to the tab active at link time; tab lit-state owned solely by the channel-switch path; rebuilt editors in M/S no longer restore a phantom "linked" state on return to L/R.
- **Branding**: WayQ wordmark (Amarna, bundled) and Way Audio logo watermarks behind the curves, top-bar toggle; hidden value-bridge sliders no longer paint (stray notch at top center).
- **Version**: 1.0.0 in CMakeLists; v1.0.0 in PluginProcessor.h.

## 0.1.1-alpha (2026-06-25)

First alpha to actually publish. No audio or plugin changes since the 0.1.0-alpha build — re-cut to get a clean release all the way through CI.

- The 0.1.0 tag's build failed only on a missing macOS signing certificate secret; that is now set on the release repo.
- CLAP support now fetches via a full clone so the pinned clap-juce-extensions commit is always reachable on CI runners.
- Local build and the backup slots moved out of Dropbox into the sandbox, so Dropbox can't grab files mid-build.
- Added a pre-build backup + regression-check pass; backups live outside the repo and Dropbox.

## 0.1.0-alpha (2026-06-25)

First release. Two-mode filter: Pass (HP / Bell / LP) and Baxandall tilt (bass/treble see-saw with a phantom mid, yin/yang pivots) plus a bandpass. VST3 + CLAP, AU on macOS. Single response graph with draggable HP/LP/bell handles and SVG yin-yang tilt handles, drag tooltips, and a top panel with a 128-slot preset/bank manager, undo/redo, and bypass. Filter stage order fixed to match RhythmEcho; treble-tilt direction corrected so the outer edge follows the handle. Removed the carried-over unused row widgets and the dead route switch. Added the GitHub Actions release pipeline (all platforms to way.net installers), the publish-wayq skill, install helpers, a GPLv3 install agreement, and the way.net/wayq landing page.
