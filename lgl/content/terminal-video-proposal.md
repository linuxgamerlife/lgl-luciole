# The terminal pane Luciole said was out of scope

Script proposal for a single 8 to 12 minute video about adding a terminal panel to Luciole in the `lgl-luciole` fork.

Working title: **I built the terminal pane Luciole said was out of scope**

Target runtime: 10:30 to 11:00. Format: screen recording with voice over, no face cam required.

---

## 1. Title options

1. **I built the terminal pane Luciole said was out of scope** (recommended)
2. Luciole is my daily driver now, and the terminal is why
3. I added a terminal to my favourite Wayland file manager
4. The file manager terminal I could not find, so I built it
5. What it takes to put a real terminal inside a file manager

**Recommended: option 1.** It names both search subjects, states the scope fact accurately, and opens a curiosity gap without making upstream the villain. The video pays off the "out of scope" line in the opening act and the build in the rest.

---

## 2. Thumbnail concept

**Text:** `TERMINAL INSIDE`

**Visual:** A Luciole window in the theme used in the video fills most of the frame, grid view on top and the F4 terminal panel open across the bottom. The prompt is visible in a real folder, with one `cd` command on screen to hint at folder sync. A large cream and yellow `F4` keycap sits in the lower right, with a short arrow pointing at the panel. No red circles, no shocked face, no fake terminal text.

The thumbnail creates the question ("a file manager has a terminal now?"), the title frames the promise (he built the one upstream scoped out), and the description sells the watch by naming the PTY, libvterm, sync and packaging work.

**Alternate text:** `SO I BUILT IT` or `F4 DOES THIS`. Keep the same visual.

---

## 3. Hook, first 15 seconds

> Luciole is the file manager I wanted to use every day. Native Wayland, quick, and it fits my desktop. One problem. No terminal pane. The project lists it as out of scope, so I built one in my own fork. Here's what it took.

On screen: Luciole grid view, then F4 opens the panel with the prompt already in the current folder. Cut to the SCOPE.md line at "out of scope", then back to the panel.

---

## 4. Narrative outline

| Time | Beat | What it does |
|---|---|---|
| 0:00-0:20 | Hook | Names Luciole, the missing panel, the fork, and the promise. Shows F4 in the first ten seconds. |
| 0:20-1:25 | Why Luciole | Native Wayland, C++23, OpenGL ES, no Qt or GTK, previews that do not block, portal picker. Establishes the daily-driver desire. |
| 1:25-2:20 | Why a terminal | The folder-and-command workflow. Fair credit to the existing external terminal action and scripts. The Dolphin F4 habit. |
| 2:20-3:25 | Upstream scope | Reads the real SCOPE.md line, explains the maintenance reasoning, states that a fork is the honest place for the work. No callout. |
| 3:25-4:50 | PTY and libvterm | How a shell runs inside the window, how output becomes a screen, how scrollback works. |
| 4:50-5:55 | Keyboard, focus, theme | Tab reaching the shell, F4 routing, focus return, ANSI colours following the palette. |
| 5:55-7:10 | Sync, shell, persistence | Two-way folder sync, shell choice and fallback, saved panel state and height. |
| 7:10-8:35 | Failures and iterations | The broken Tab, the layout rounds, the configure failure, and the missing automated tests. |
| 8:35-9:30 | Packaging and identity | `lgl-luciole` naming, RPM build, the conflict with upstream's package, the upstream merge cost. |
| 9:30-10:15 | Result and caveats | Daily use, what it is not, and who should use which release. |
| 10:15-10:45 | CTA | Support the Noctalia team, link the fork, repeat the personal-fork caveat. |

---

## 5. Spoken script draft

### Hook (0:00)

Luciole is the file manager I wanted to use every day. Native Wayland, quick, and it fits my desktop. One problem. No terminal pane. The project lists it as out of scope, so I built one in my own fork. Here's what it took.

[ON SCREEN: Luciole grid view, F4 opens the panel]

### Why Luciole (0:20)

Luciole comes from the Noctalia team. I like the way they build things, and I've been using their desktop for a while. The file manager is a native Wayland application, written in C++23 with OpenGL ES, and it doesn't use Qt or GTK.

[ON SCREEN: source card, Luciole README]

What I notice is that it starts quickly, and scrolling stays smooth in folders with a lot of files. The previews are the part that won me over. Thumbnails, video, text and PDF pages all render in the window, and none of it blocks the file list. I can keep moving while a big folder fills in.

It also handles the basics I need every day. Tabs, split view, Miller columns, archives, network locations, and Trash with restore. The portal backend lets other applications use it as their Open and Save dialog.

[ON SCREEN: file picker opened from another application]

I wanted this to be the file manager I used, rather than another one I tested for a week.

### The terminal I missed (1:25)

[ON SCREEN: folder open, panel closed]

Why does a file manager need a terminal at all?

My problem was small and constant. I browse to a folder, then I need a shell in that folder. A checksum, an ffmpeg command, git status, unzipping something, or just looking at what a script will do before I run it.

Luciole can already open an external terminal in the current folder, and custom scripts cover a lot of the same ground. That's genuinely useful, and I'm not pretending it doesn't exist. It's also a different workflow. The terminal arrives as another window, and I spend the next while moving between them.

[ON SCREEN: Shift+F4 opens the external terminal, then close it]

The file manager I came from had a terminal panel built into the window, the same idea as the F4 panel in Dolphin. I used it constantly, because the folder and the command belong together.

### Upstream scope (2:20)

[ON SCREEN: Luciole SCOPE.md, terminal pane line]

Before I built anything, I read the project's scope file. It lists a terminal pane as out of scope, with one line of explanation. "A terminal pane. The open terminal action and custom scripts already cover this."

[ON SCREEN: source card, Luciole SCOPE.md]

I don't think that's a brush-off. The same file explains the reasoning. The project "is young and under heavy development, and the fastest way to make it worse is to grow it in every direction at once." Every option, setting and code path is carried forward. The file also says out of scope is not a verdict on the idea, which means the work doesn't belong in that project, at that stage, with that maintenance budget.

That's a fair answer. I'm not going to open an issue and argue with it. I wanted the panel, so I forked the project and built it in my own branch.

[ON SCREEN: fork repository, lgl branch]

Upstream hasn't endorsed this, and I'm not speaking for them.

### Building it (3:25)

[ON SCREEN: terminal_pty.h]

I'm not a developer. I build tools for problems I actually have, and I lean on LLMs to get there. A terminal panel is a good example, because the pieces are understandable once you stop treating the terminal as magic.

So what does it take to put a shell inside a window?

The first piece is a pseudo terminal. The panel starts a shell on a PTY, gives it its own session and a controlling terminal, and keeps the master side non-blocking. Output comes back on the main loop, and keystrokes go the other way. When the panel resizes, the PTY gets the new column and row count, so programs like htop and less lay themselves out correctly.

[ON SCREEN: terminal_session.h]

libvterm handles the screen. It takes the byte stream from the shell, handles the escape sequences, the cursor, colours and attributes, and hands back cells the UI can draw. That's the part I didn't want to write myself.

[ON SCREEN: source card, libvterm project page]

Scrollback is mine. The panel keeps the last 2,000 lines, drops the oldest, and lets the view scroll through them. The wheel and Shift+PageUp move back, Shift+Home jumps to the top, Shift+End returns to the bottom, and typing takes you back to the live screen.

### Keyboard, focus, theme (4:50)

[ON SCREEN: Tab completion in the panel]

The part that broke first was the keyboard. A terminal that draws correctly but can't receive Tab is not a terminal. Tab was being eaten by focus traversal before the shell ever saw it.

The fix was to route keys through the page while the panel has focus. F4 opens and closes the panel, and when the panel is focused, the key goes to the shell. Shift+F4 still opens the external terminal, so the old behaviour is still there if you want it.

Focus returns to the file list when the panel closes, which sounds minor until you use it for an hour and notice every time it doesn't happen.

[ON SCREEN: theme change, existing output recolours]

Theming was the next surprise. The terminal derives its 16 ANSI colours from the active palette and rebuilds them when the theme changes. Existing output recolours too, so I'm not left with a black rectangle that matches the theme I was using yesterday.

### Directory sync, shell, persistence (5:55)

[ON SCREEN: cd in the shell, browser follows]

The feature I use most is the folder sync. With Keep Folder in Sync on, changing the folder in the browser writes a cd command into the shell. The path is single quoted, so spaces and odd characters survive without expansion. Change the folder in the shell and the browser follows, but only when the shell is the foreground process. If a command is running, the view stays where it is.

That last detail matters. A one-way sync is a shortcut. A two-way sync that fights a running build is a bug.

[ON SCREEN: Settings, Terminal card]

Shell choice is deliberately small. Automatic follows `$SHELL`. Bash, zsh and fish only appear if they are installed, and if an explicit choice disappears, it falls back to `$SHELL` and then to `/bin/sh` instead of failing to start.

Open state and panel height are saved, so it comes back the way I left it. Dragging the rule resizes it. With the resize handle selected, Up and Down adjust it, and Home resets it to 240 pixels. If I shrink the window, the visible panel gets smaller without writing a smaller preference to disk.

### Failures and iterations (7:10)

[ON SCREEN: current panel layout, then an earlier screenshot if available]

This didn't arrive looking right. The first layout had a visible gap between the sidebar and the file pane, and the panel looked pasted onto the bottom of the window.

The layout I settled on shares one surface between the sidebar and the terminal, keeps the file list a shade darker, and uses a single pixel divider. It took several rounds of changing fills and gaps before it stopped looking like two applications sharing a window.

[ON SCREEN: panel resize, then a shrunk window]

Height's easy to get wrong. If a window shrink writes the new height to the settings, the panel comes back tiny. Here, a shrink only lowers the visible height, and the saved value changes when I actually resize the panel.

[ON SCREEN: configure error, then a successful build]

The build caught me too. When the vterm dependency was missing from the build file, meson failed at configure time. Annoying, but better than a link error ten minutes later.

The honest part is testing. The panel has no automated tests. I test it by hand, going through F4, Tab, Ctrl+C, scrollback, a theme change, both directions of the folder sync, and a shell restart. The rest of the project has a test suite, but this panel doesn't, so I don't get to claim more than that.

### Packaging and identity (8:35)

[ON SCREEN: rpm query, desktop entries, portal file]

The fork is called `lgl-luciole`. It ships its own binary, data directory, desktop entries, D-Bus names and portal backend, so it doesn't answer to upstream's service names. The RPM declares a conflict with `luciole`, so on Fedora it replaces the upstream package rather than sitting beside it. That's worth knowing before you install it.

I build the RPM in a distrobox with rpmbuild, using a build in place spec against the checkout. Then I install it on the host and use it, which is the only test that really counts.

Keeping up with upstream is a merge, not a rebase. The mirror branch follows upstream, the lgl branch takes the merge, and the terminal hooks get reapplied where upstream has moved things around. That's the maintenance cost of a fork, and it's real.

### Result and caveats (9:30)

[ON SCREEN: daily use, F4, checksum, panel close]

So, is it my daily driver? Yes. I open a folder, press F4, and the shell is already in the right place. I check a file, run a command, close the panel, and keep browsing. The window never leaves the folder I'm working in.

The caveats matter. This is a personal fork. Upstream hasn't endorsed it, and I'm not asking them to. It moves by merges, so it'll usually be a little behind their releases. Think of it as a panel rather than a full terminal emulator. There are no splits, profiles or image protocols. If you want the file manager, use their release. The fork is there for the panel.

### CTA (10:15)

[ON SCREEN: Noctalia donation page, then fork repository]

If you like Luciole and Noctalia, support the people who build them. The links are in the description, including their donation page and their Discord. They made the file manager worth forking in the first place.

The fork is at github.com/linuxgamerlife/lgl-luciole. It's my branch and a personal project, and it comes with no promises beyond the fact that I use it. If you try it and something breaks, tell me. That's how the next round of fixes will happen.

---

## 6. Demo beats

Record these in order. Each one has a visible result, so the edit never has to explain what the viewer cannot see.

| # | Where | Exact action | On-screen proof |
|---|---|---|---|
| 1 | 0:00 | Open Luciole in a folder with visible media files, press **F4**. | Panel opens at 240 px, prompt appears, `pwd` matches the browser folder. No typing before the panel is visible. |
| 2 | 1:25 | Press **Shift+F4**, wait for the external terminal, close it. Press **F4** again. | The external window and the panel are visibly different things. Requires `xdg-terminal-exec` and a configured terminal, so check that first. |
| 3 | 2:20 | Open the local checkout copy of `SCOPE.md` in the browser preview, scroll to the out-of-scope list. | The terminal pane line is readable on screen before the quote is spoken. |
| 4 | 3:25 | Run `pwd`, then open `less /etc/services`, then drag the divider. | The shell starts in the folder. Drag the rule to resize, click the rule, press **Up** twice and **Home**. `less` reflows instead of clipping. |
| 5 | 4:50 | Type `cd Down`, press **Tab**, then **Enter**. Run `ls --color=always /usr/bin`. | Completion lands on `Downloads/`. Colours match the active palette, and there is enough output for the theme test. |
| 6 | 4:50 | Switch the Noctalia theme, or change the Luciole colour scheme in Settings, while output from step 5 is still on screen. | Existing lines recolour without restarting the shell. Confirm the exact palette control on the recording build first. |
| 7 | 5:55 | Type `cd ..` in the shell. Then click a folder in the browser and run `pwd`. | Both directions are visible: the browser follows the shell, then the shell follows the browser. The `cd` line shows the single-quoted path. |
| 8 | 5:55 | Open Settings with **Ctrl+,**, go to the Terminal card, switch to Bash (or Fish if installed). | The session restarts in the current folder. `pwd` proves it did not go home. Only installed shells appear, so check the machine first. |
| 9 | 7:10 | Run `seq 1 400`, press **Shift+PageUp** twice, **Shift+Home**, **Shift+End**, then type `echo live`. | Scrollback moves, the view returns to the bottom, and typing snaps back to the live screen. |
| 10 | 7:10 | Type `exit` or press **Ctrl+D**. Press **F4** to close, then **F4** to reopen. | "Shell exited." appears, focus returns to the file list, and the new shell starts in the current folder. |
| 11 | 8:35 | On the Fedora host, run `rpm -q lgl-luciole`, then show the desktop entry and the portal file. | The package name, binary and service names all read `lgl-luciole`. No upstream `luciole` names. |
| 12 | 9:30 | Run `sha256sum` on a real file, close the panel with **F4**, and keep browsing. | The edit ends on the workflow, not on a settings screen. |

---

## 7. CTA block

**Spoken close:** the CTA section above. Keep it under 30 seconds.

**Description links, in this order:**

- Upstream Luciole: https://github.com/noctalia-dev/luciole
- Upstream docs: https://docs.noctalia.dev/luciole/
- Noctalia Discord: https://discord.noctalia.dev
- Noctalia donations: https://www.buymeacoffee.com/noctalia and https://ko-fi.com/noctaliadev
- Fork: https://github.com/linuxgamerlife/lgl-luciole (branch `lgl`, Fedora spec `lgl-luciole.spec`)

**End screen:** upstream repository on the left, fork on the right, donation link in the middle. Keep the "personal fork, not endorsed" line on screen as text, not just in speech.

**Honest caveats to repeat in the pinned comment and the end card:**

- This is a personal fork. Upstream has not endorsed it.
- On Fedora the RPM conflicts with `luciole`, so it replaces the upstream package.
- The terminal panel has no automated tests. Manual test list only.
- The fork moves by merges, so it trails upstream releases.
- If you only want the file manager, use the upstream release.

---

## 8. Sources shown on screen

| Publisher | Title | Date | Link | Supports |
|---|---|---|---|---|
| noctalia-dev | Luciole `SCOPE.md` | Undated, accessed 5 Dec 2026 | https://github.com/noctalia-dev/luciole/blob/main/SCOPE.md | Terminal pane out of scope. Quotes "A terminal pane. The open terminal action and custom scripts already cover this." and "Out of scope is not a verdict on the idea." |
| noctalia-dev | Luciole `README.md` | Undated, accessed 5 Dec 2026 | https://github.com/noctalia-dev/luciole | Native Wayland, C++23, OpenGL ES, no Qt or GTK, portal file picker, terminal actions and custom scripts, donation links. |
| linuxgamerlife | `lgl-luciole.spec` changelog | 5 Dec 2026 | https://github.com/linuxgamerlife/lgl-luciole/blob/lgl/lgl-luciole.spec | Layout iterations, 1px divider, gap removal, panel persistence, package conflict with `luciole`. |
| linuxgamerlife | `lgl/upstream-sync.md` | 5 Dec 2026 | https://github.com/linuxgamerlife/lgl-luciole/blob/lgl/lgl/upstream-sync.md | Tab routing trap, configure-time vterm failure, manual test list, merge model. |
| LeoNerd | libvterm project page | Last modified 15 Jan 2023, accessed 5 Dec 2026 | https://www.leonerd.org.uk/code/libvterm/ | libvterm is an abstract VT220/xterm terminal emulator library. |

No viewer comments are used in this script, so there are no comment credits.

---

## 9. Accuracy and edit notes

- No benchmark numbers. Speed is described as personal experience, not a measurement.
- No claim of upstream endorsement. The fork is described as personal work.
- The RPM conflict is stated because the spec declares `Conflicts: luciole` and `Obsoletes: luciole < 1.0.0`.
- The panel test claim is limited to what the runbook says: automated tests do not cover the panel.
- The motivation lines are draft copy written from the brief. They are not a verbatim quote of the creator. Replace them with his own words if he records.
- `SCOPE.md` is undated in the repository. The access date is shown on the source card.
- Verify the exact palette control and which shells are installed on the recording machine before recording demo beats 6 and 8.

---

## Appendix: package stubs for the locked cut

### Description

Luciole is a fast, native Wayland file manager from the Noctalia team, and I wanted to use it every day. The one thing missing was a terminal pane, which the project lists as out of scope. So I built one in my own fork, `lgl-luciole`. It adds an F4 panel with a real PTY, libvterm, 2,000 lines of scrollback, terminal colours that follow the theme, a choice of shell, and two-way folder sync, packaged as a Fedora RPM. This video covers why I forked it, how the terminal works, what broke, and what it is like to use. Upstream has not endorsed the fork. If you want the file manager, use their release. The fork is for the panel.

### Keywords

Luciole file manager, Luciole terminal panel, lgl-luciole, Wayland file manager, native Wayland file manager, Noctalia file manager, file manager with terminal, terminal panel Linux, libvterm, PTY terminal, Fedora file manager, Fedora RPM, Linux file manager, C++23 file manager, two-way directory sync, terminal theme colours, Linux desktop workflow, file manager fork, Dolphin terminal panel, open source file manager

### Hashtags

#Luciole #Noctalia #Linux #Wayland #Fedora #FileManager #LinuxDesktop #OpenSource #Terminal #FedoraLinux

### Chapters

Not included. No final timestamps were supplied. The ranges in section 4 are editorial beats, not chapter marks. Add 7 to 9 chapters after the cut is locked, using the real timestamps.

### Pinned comment

Upstream Luciole: https://github.com/noctalia-dev/luciole
Docs: https://docs.noctalia.dev/luciole/
Discord: https://discord.noctalia.dev
Support the Noctalia team: https://www.buymeacoffee.com/noctalia and https://ko-fi.com/noctaliadev
My fork: https://github.com/linuxgamerlife/lgl-luciole (branch `lgl`, Fedora RPM in `lgl-luciole.spec`)

This is a personal fork. Upstream has not endorsed it and I am not speaking for them. On Fedora the package conflicts with `luciole`, so it replaces the upstream package. If you only want the file manager, use their release. The panel has no automated tests yet, so treat it as a project I use rather than a polished product. F4 opens the panel. Shift+F4 opens the external terminal.
