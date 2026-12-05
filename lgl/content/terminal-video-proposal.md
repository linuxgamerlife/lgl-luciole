# Dolphin had F4. Luciole didn't. So I built it.

Script proposal for a 7 to 10 minute video about moving from Dolphin to Luciole, missing the F4 terminal panel, and adding it in the `lgl-luciole` fork.

Target runtime: 8:00 to 8:45. Format: screen recording with voice over.

---

## 1. Title options

1. **Dolphin had F4. Luciole didn't. So I built it.** (recommended)
2. The only thing missing from Luciole was F4, so I added it
3. I thought Dolphin was the best file manager, then Noctalia released Luciole
4. Why I forked Luciole: one shortcut and one evening
5. One feature decides your file manager, and mine was F4

**Recommended: option 1.** It names Dolphin, Luciole and F4 in one breath, sets up the gap, and promises the build. The hook uses the creator's own line, and the video pays it off with the fork.

---

## 2. Thumbnail concept

**Text:** `I ADDED F4`

**Visual:** A Luciole window in the theme used in the video, with the F4 terminal panel open across the bottom. The prompt sits in the folder being browsed, and one `cd` line is visible to hint at the folder sync. A large cream and yellow `F4` keycap sits in the lower right with a short arrow pointing at the panel. No red circles, no shocked face, no fake terminal text.

The thumbnail creates the question, the title names the two file managers and the missing shortcut, and the description sells the watch with the one-evening build and the honest dual-run.

**Alternate text:** `F4 WAS MISSING` or `ONE EVENING`.

---

## 3. Hook, first 15 seconds

> I thought Dolphin was the best file manager out there, and then Noctalia released Luciole. The only thing missing was the terminal, so I spent a few tokens and added it myself. Here is how that went.

On screen: a short shot of Dolphin with its terminal panel, cut to Luciole without one, then F4 opens the panel in the fork. The core line is spoken word for word.

---

## 4. Narrative outline

| Time | Beat | What it does |
|---|---|---|
| 0:00-0:16 | Hook | Uses the creator's core line and promises the build. Shows Dolphin, Luciole, then the fork's F4 panel. |
| 0:16-1:10 | Dolphin was the benchmark | Feature depth: split view, tabs, previews, service menus, KDE integration. The terminal was part of that set, with other features carrying the rest. |
| 1:10-2:05 | Why Luciole | Supporting the Noctalia team, using what they built, style alignment, no Qt. The dual-run begins. |
| 2:05-3:00 | The F4 accident | Hitting F4 by mistake, the terminal opening, the folder already synced. The shortcut and the sync are the story, not the task. |
| 3:00-3:50 | The scope answer | The out-of-scope line is fair, explained by maintenance budget. The fork is personal, not competition. |
| 3:50-5:20 | Building it | One evening for the basic workflow, the next day for extra functionality and security checks. Terminal emulation was the hard part, kept high level. One honest sentence on iteration. |
| 5:20-6:05 | The bigger point | File managers are plentiful like distros, browsers and terminals. One workflow feature decides which one you use. |
| 6:05-6:45 | What the fork is | Personal fork, Fedora RPM, the package replaces upstream locally. Still follows upstream by merges. |
| 6:45-7:55 | The result | Pretty sure Dolphin is no longer needed, too early to call it, still dual-running. |
| 7:55-8:35 | CTA | Speaks to Dolphin and KDE users who rely on F4. Support the Noctalia team. Personal-fork caveat. |

---

## 5. Spoken script draft

### Hook (0:00)

I thought Dolphin was the best file manager out there, and then Noctalia released Luciole. The only thing missing was the terminal, so I spent a few tokens and added it myself. Here is how that went.

[ON SCREEN: Dolphin with its terminal panel, cut to Luciole without one, then F4 opens the panel in the fork]

### Dolphin was the benchmark (0:16)

Dolphin set my benchmark for a file manager because of the depth: split view, tabs, previews, service menus, and the way it fits into KDE. The terminal was part of that feature set. It wasn't the whole reason I used Dolphin, but it was always there.

[ON SCREEN: Dolphin split view, tabs, previews, service menu]

For a long time, if someone asked me what a file manager should feel like, I would have pointed at Dolphin. That isn't a knock on anything else. It just had more of the pieces I used every day, and leaving that behind costs something.

The depth is what made it hard to replace, and a missing panel is easy to ignore until you need it all day.

### Why Luciole (1:10)

Luciole wasn't a replacement hunt. I tried it because I like the Noctalia team, I support their work, and I wanted to use what they built. That is a real reason to try software.

[ON SCREEN: Luciole grid and Miller views]

Luciole is a native Wayland file manager, written in C++23 with OpenGL ES, and it doesn't use Qt or GTK. It has tabs, split view and previews, and it fits the rest of the Noctalia desktop. The style mattered more than I expected, because my desktop is Noctalia and Luciole belongs there. The part I didn't expect was how quickly it felt normal.

[ON SCREEN: source card, Luciole README]

For a while, both file managers ran side by side. Every time I went back to Dolphin, it was for the terminal. The rest of the file manager wasn't pulling me back.

### The F4 accident (2:05)

The specific task is gone, and I've tried to remember it. What I remember is hitting F4 by accident, the terminal opening, and the folder I was looking at already being the folder the shell was in. I typed a command, and the file manager and the terminal were in the same place. There was no second window and no cd to type.

[ON SCREEN: F4 opens the panel, `pwd` matches the browser folder]

The shortcut and the sync hooked me, not a feature list.

F4 is a small thing until you use it every day, and then it's the difference between working in one window and working in two.

### The scope answer (3:00)

Luciole doesn't have that panel, and the project is open about why. Its scope file lists a terminal pane as out of scope, with a simple explanation. The open terminal action and custom scripts already cover it, and that is not a brush-off. Both are real features that do useful work.

[ON SCREEN: Luciole SCOPE.md, terminal pane line]

The same file explains the maintenance reasoning. The project is young and under heavy development. Every option, setting and code path is carried forward, so it would rather sharpen what exists than open a new front. It also says out of scope is not a verdict on the idea.

That's fair, and I'm not going to argue with it. The panel was the thing I wanted, so I built it in my own fork. A fork is the honest place for a personal preference, because it doesn't ask upstream to carry my workflow.

[ON SCREEN: fork repository, lgl branch]

Upstream is still the main project. Noctalia hasn't endorsed the fork, and I'm not speaking for them.

### Building it (3:50)

The few tokens were literal: one evening got the basic workflow working, with F4 opening a shell and Tab completing. The next day went on the extra functionality and the security checks.

I'm not a developer, so the build leaned on LLMs. The panel was the easy part, and terminal emulation was the hard part, which is where most of the time went. Getting a shell to draw correctly inside a window, with colours and scrollback, is a different job from drawing a file list.

libvterm handles the screen and a PTY runs the shell, with the rest kept small.

[ON SCREEN: source card, libvterm project page]

It took a few passes to get focus and Tab right, and I broke the layout more than once.

What I care about now is simple: F4 opens the panel in the folder I'm browsing, and Tab completes in the shell. Scrollback holds the last 2,000 lines. The shell and the browser follow each other, the colours follow the theme, and the panel remembers whether it was open and how tall it was.

None of that is unusual for a terminal. The unusual part is that it's inside this file manager.

### The bigger point (5:20)

File managers are like Linux distros, browsers and terminals, and there are more good ones than any of us can use. That is not a cop-out, because it is how most software choices actually work. The one you pick is rarely the objectively best one. It's the one whose workflow fits the thing you do all day.

[ON SCREEN: quick montage of file manager windows, no ranking]

For me, that thing was F4, and for you it might be tabs, a preview, a service menu, or the way a file picker behaves. What would you miss if you switched? That is the honest answer to which file manager is best.

### What the fork is (6:05)

On Fedora, I package the fork as an RPM, and it declares Conflicts and Obsoletes with `luciole`, so it replaces the upstream package on my machine. It does not run beside it. That's worth knowing before you install it.

[ON SCREEN: rpm query, the Conflicts and Obsoletes lines]

The fork follows upstream with merges, so it will usually be a little behind. It's my version, and upstream is the main project. That is the cost of a personal fork, and it is small compared with maintaining a whole file manager.

### The result (6:45)

So where does that leave Dolphin? I'm pretty sure I don't need it anymore. I'm not ready to call it, so I'm still dual-running for a bit, and I'd rather be honest about that than declare a switch after one good evening. A good evening is not a verdict.

[ON SCREEN: switching between Dolphin and Luciole, then closing Dolphin]

Every time I open Dolphin now, it's a check. So far, the terminal is the only thing that ever pulled me back, and the fork has that. If something else shows up, I'll say so.

### CTA (7:55)

If you're a Dolphin or KDE user who relies on F4, try Luciole. Try the fork if you want the panel. Dual-run for a while and see whether the terminal closes the gap.

If the reason you haven't moved is style, or you want the same kind of features without Qt, that's worth a look too.

Support the Noctalia team, because they made the file manager worth forking. The links are in the description.

[ON SCREEN: Noctalia donation page, then fork repository]

The fork is at github.com/linuxgamerlife/lgl-luciole. It's a personal fork, and Noctalia hasn't endorsed it, while upstream remains the main project. I recommend their work. The fork does not compete with Luciole. It is the version I need.

If you try it and something breaks, tell me. That's how the next pass happens.

---

## 6. Demo beats

Keep these to the six things the video actually needs. Check the marked dependencies on the recording build first.

| # | Where | Exact action | On-screen proof |
|---|---|---|---|
| 1 | 2:05 | Open Luciole in a real folder, press **F4**. | Panel opens at the default height, the prompt appears, and `pwd` matches the browser folder. |
| 2 | 4:00 | Type `cd Down`, press **Tab**, then **Enter**. | Completion lands on `Downloads/`. Depends on that folder existing on the recording machine. |
| 3 | 4:15 | Run `seq 1 400`, then **Shift+PageUp** twice, **Shift+Home**, **Shift+End**, then type `echo live`. | Scrollback moves, the view returns to the bottom, and typing snaps back to the live screen. |
| 4 | 4:35 | Type `cd ..` in the shell, then click a folder in the browser and run `pwd`. | The browser follows the shell, then the shell follows the browser. Depends on Keep Folder in Sync being on. |
| 5 | 4:55 | Switch the Noctalia theme while terminal output is on screen. | Existing lines recolour without restarting the shell. Depends on the recording build's palette control and running under Noctalia, so verify before recording. |
| 6 | 7:10 | Type `exit` or press **Ctrl+D**, then press **F4** to close and **F4** to reopen. | "Shell exited." appears, focus returns to the file list, and the new shell starts in the current folder. Confirm the exact message on the build. |

---

## 7. CTA

**Spoken close:** the CTA section above, kept under 30 seconds.

**Who it speaks to:** Dolphin and KDE users who rely on F4, people who want their file manager to match Noctalia, and people who want the same kind of features without Qt.

**Description links, in this order:**

- Upstream Luciole: https://github.com/noctalia-dev/luciole
- Upstream docs: https://docs.noctalia.dev/luciole/
- Noctalia Discord: https://discord.noctalia.dev
- Support the Noctalia team: https://www.buymeacoffee.com/noctalia and https://ko-fi.com/noctaliadev
- Fork: https://github.com/linuxgamerlife/lgl-luciole (branch `lgl`, Fedora spec `packaging/lgl-luciole.spec`)

**End card:** upstream Luciole on the left, the fork on the right, the donation link in the middle. Put "personal fork, not endorsed, still dual-running" on screen as text.

---

## 8. Description, keywords, hashtags and pinned comment

### Description

I thought Dolphin was the best file manager out there, and then Noctalia released Luciole. The only thing missing was the terminal, so I built an F4 panel in my own fork. This is what the switch looked like, why the shortcut and the folder sync mattered more than any feature list, and why I am still dual-running before I call it. The fork is `lgl-luciole`. It runs on Wayland with no Qt or GTK, and the Fedora RPM replaces the upstream package locally. Upstream Luciole remains the main project. Noctalia has not endorsed the fork.

### Keywords

Dolphin file manager, Dolphin F4 terminal, Luciole file manager, Luciole terminal panel, lgl-luciole, Noctalia file manager, KDE file manager, Wayland file manager, native Wayland, F4 terminal, terminal panel, file manager with terminal, libvterm, PTY, Fedora RPM, Fedora file manager, Linux file manager, file manager fork, Qt free file manager, terminal folder sync

### Hashtags

#Dolphin #Luciole #Noctalia #KDE #Linux #Wayland #Fedora #FileManager #LinuxDesktop #OpenSource

### Pinned comment

Upstream Luciole: https://github.com/noctalia-dev/luciole
Docs: https://docs.noctalia.dev/luciole/
Discord: https://discord.noctalia.dev
Support the Noctalia team: https://www.buymeacoffee.com/noctalia and https://ko-fi.com/noctaliadev
My fork: https://github.com/linuxgamerlife/lgl-luciole (branch `lgl`, Fedora RPM in `packaging/lgl-luciole.spec`)

This is a personal fork. Noctalia has not endorsed it and I am not speaking for them. Upstream Luciole remains the main project, and I recommend it. On Fedora the RPM declares Conflicts and Obsoletes with `luciole`, so it replaces the upstream package locally. It does not run beside it. I am still dual-running with Dolphin before I call the switch. F4 opens the panel. Shift+F4 opens the external terminal.

---

## 9. Sources shown on screen

| Publisher | Title | Date | Link | Supports |
|---|---|---|---|---|
| noctalia-dev | Luciole `SCOPE.md` | Undated, accessed 5 Dec 2026 | https://github.com/noctalia-dev/luciole/blob/main/SCOPE.md | Terminal pane out of scope. Quotes "A terminal pane. The open terminal action and custom scripts already cover this." and "Out of scope is not a verdict on the idea." |
| noctalia-dev | Luciole `README.md` | Undated, accessed 5 Dec 2026 | https://github.com/noctalia-dev/luciole | Native Wayland, C++23, OpenGL ES, no Qt or GTK, tabs, split view, previews, portal picker, terminal actions and custom scripts. |
| linuxgamerlife | `packaging/lgl-luciole.spec` | 5 Dec 2026 | https://github.com/linuxgamerlife/lgl-luciole/blob/lgl/packaging/lgl-luciole.spec | Package name, `Conflicts: luciole`, `Obsoletes: luciole < 1.0.0`, Fedora build. |
| linuxgamerlife | `lgl/upstream-sync.md` | 5 Dec 2026 | https://github.com/linuxgamerlife/lgl-luciole/blob/lgl/lgl/upstream-sync.md | Fork follows upstream by merge; manual test list for the panel. |
| LeoNerd | libvterm project page | Last modified 15 Jan 2023, accessed 5 Dec 2026 | https://www.leonerd.org.uk/code/libvterm/ | libvterm is an abstract VT220/xterm terminal emulator library. |

No viewer comments are used, so there are no comment credits.

---

## 10. Accuracy and edit notes

- The core line is the creator's own wording and is used word for word in the hook.
- No benchmarks or speed numbers. The video makes no performance claims beyond personal use.
- No claim of upstream endorsement. The fork is personal, and upstream remains the main project.
- The out-of-scope decision is presented as fair and explained by the project's maintenance reasoning.
- The iteration is compressed to one sentence on purpose. No debugging retrospective.
- The Fedora RPM conflict is stated because the spec declares `Conflicts: luciole` and `Obsoletes: luciole < 1.0.0`.
- The dual-run caveat stays in the script, the end card and the pinned comment.
- The outline timings are editorial, not locked. Add chapters only after the cut, using real timestamps.
- Demo beats 2, 4, 5 and 6 depend on the recording build; each is marked.
- `SCOPE.md` is undated upstream; the source card uses the access date.
