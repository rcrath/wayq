---
name: wayq-code
description: "Get oriented on the current state of the wayq codebase and how to work with Rich on it: branch, working tree, last build, status page, plus the working rules. Trigger when the user types `/wayq-code`, when starting a session in the wayq repo, or when asked any variant of 'where are we' / 'what's the state' for wayq."
license: MIT
version: "1.0.0"
user_invocable: true
---

# /wayq-code — Orient on wayq project state

Quick orientation for the wayq codebase plus the distilled working rules.
Invoke manually (`/wayq-code`) or auto-fire from the SessionStart hook.

## What to gather (in parallel via Bash)

1. `git log -3 --oneline` — recent commits
2. `git status --short` — working-tree state
3. `git branch --show-current` — active branch
4. `git tag --sort=-committerdate | head -3` — recent local tags
5. `ls src/` — what source files are present
6. `cat .claude/skills/qbuild/last-build.txt` — last build type + result
7. `curl -s -o /dev/null -w "%{http_code}" --max-time 2 http://127.0.0.1:8765/wayq-issues.html` — is the status-page server up

## What to report

```
wayq status
───────────
Branch:        <branch>
Last commit:   <sha> <subject>
Recent tags:   <none | list>
Working tree:  <clean | "N modified, M untracked">
Last build:    <contents of last-build.txt>
Status page:   <up at localhost:8765/wayq-issues.html | down>
src/ files:    <list of .h/.cpp files, fonts/svgs noted briefly>
```

If the working tree has modified or untracked files, list them concisely (filenames only).

## How we work on wayq (distilled 2026-07-05)

**Division of labor.** Rich builds (via /qbuild), tests, closes issues, and
publishes (commits/tags happen ONLY inside /publish-wayq, which he starts).
Never offer, suggest, or perform any of those. Claude codes, plans, and keeps
the status page current.

**Plan vs. execute.** Anything multi-part or architectural: short plan first,
wait for his go. Small direct orders ("rename X", "move Y", "double the dot
size"): execute immediately. When he corrects a behavior I built, his
correction IS the spec — revert cleanly and rebuild it his way, no defense of
the old version.

**Language.** Use Rich's words or terms visible in the GUI. No coined names,
no C++ identifiers, variables, or function names in replies. Feature names
come from his issue titles (e.g. "mouseover freq+amplitude", "wav display").
Any new user-visible string reuses his words; anything invented gets listed
for rename before it propagates.

**RhythmEcho is the reference sibling** (local checkout
`E:/Dropbox/audio/git/rhythmecho`, READ-ONLY — another session may be editing
it; never modify that tree from here). The EQ graph is shared code. Ports
copy RhythmEcho exactly: colors, fonts, math conventions, handle sizing, M/S
convention. When a wayq question has a RhythmEcho precedent, the precedent
wins over invention.

**Code conventions.**
- Internal parameter names stay A/B forever (preset compatibility). All
  user-visible channel naming is L/R — or M/S in mid/side mode, where labels,
  tabs, and tooltips swap live.
- Palette lives in GUIConstants; the top-bar button style sheet (dark
  teal-blue / pale teal-white / bright teal / teal border) is the reference
  for any new UI element. No grays.
- Fonts are bundled: Averia for text, Amarna for the wordmark, GNU Unifont
  for symbol glyphs (via the "unifont" component ID). No Windows fallback
  fonts except the books emoji on the preset button.
- Sound-affecting settings are parameters — saved with presets, automatable.
  UI-only state goes to app prefs. Mode-button CLICKS load that mode's
  defaults; preset loads and host automation never stomp saved values.
- State changes go through the same GUI path a click takes — e.g. unlinking
  happens via the link button's own click handler, never a shortcut.
- Version strings and SCHEMA_VERSION are Rich's alone. Never touch.
- The GUI is one fixed design-size layout scaled as a single vector
  transform; never add per-widget resize math.

**Multi-agent work.** Parallel agents only on strictly disjoint files; when
files overlap, run waves and launch the next wave after the prior reports.
Never use the word "dispatch" in agent prompts.

**Status page.** After each work batch, update
`E:/Dropbox/audio/vst/localhost/wayq-issues.html` (issue table + what to
test, in Rich's terms). Served by `python -m http.server 8765 --bind
127.0.0.1 --directory E:/Dropbox/audio/vst/localhost` — session-tied;
restart it if the curl check says down.

**Ecosystem map.** `rcrath/wayq` is private and holds code + issues (never
close or suggest closing one; issue comments only via skills Rich runs).
Skills: /wayq-issues (plan-per-issue flow), /from-rhythmecho and
/wayq-incoming (cross-plugin ports), /qbuild + /wayq-regress (build loop;
backups at `C:/Users/rich/sandbox/backups/wayq/`), /publish-wayq (release —
the single git-writing exception).

## Memory context

The user's auto-memory at `~/.claude/projects/E--Dropbox-audio-git-wayq/memory/MEMORY.md` is auto-loaded into the session. Don't re-print its contents; just confirm by name that it's loaded ("Memory index loaded — N entries.") and trust it for cross-session context. The rules above complement memory; memory wins if they ever disagree.

## Don'ts

- Don't make recommendations, suggestions, or take any action during orientation — it's purely orientation.
- Don't spawn any agent during orientation. Don't commit, build, or modify anything.
- Don't re-read source files beyond the explicit gather list. Goal is fast orientation in seconds.
- If the user wants more detail on any specific area, they'll ask follow-up questions.
