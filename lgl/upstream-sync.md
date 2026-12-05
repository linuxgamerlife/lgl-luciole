# Upstream sync runbook

How to move `lgl-luciole` forward without losing the terminal work or the fork identity.

## Branch and remote model

| Branch | Purpose | Tracks |
| --- | --- | --- |
| `main` | Exact upstream mirror. Never commit here. | `upstream/main`, fast-forward only |
| `lgl` | The fork: terminal panel, `lgl-luciole` identity, packaging. | `github/lgl` |

| Remote | URL | Notes |
| --- | --- | --- |
| `github` | `git@github.com:linuxgamerlife/lgl-luciole.git` | Default branch is `lgl` |
| `upstream` | `https://github.com/noctalia-dev/luciole` | Push disabled |
| `origin` | local bare repo | Backup of the fork |

Rules:

- Merge `main` into `lgl`. Never rebase `lgl`, it is published.
- Never resolve a conflict by taking one side wholesale. Branding and terminal edits are interleaved with upstream logic.
- One upstream merge per sync, with a tag before it and a build after it.

## 1. Preflight

```sh
git switch lgl
git status --short                 # must be empty
git fetch github
git log --oneline -1
git tag backup/pre-upstream-$(date +%Y%m%d-%H%M)
```

The tag is the rollback point. It is local and is not pushed by the publish steps; remove it after verification, as shown under Publish.

## 2. Align main with upstream

```sh
git switch main
git fetch upstream --tags
git merge --ff-only upstream/main
git log --oneline -1
```

`main` is configured `branch.main.ff = only`, so a diverged mirror fails instead of creating a merge commit.

Optional, to mirror upstream on GitHub:

```sh
git push github main
```

## 3. Compare lgl against upstream before merging

```sh
git switch lgl
git fetch upstream --tags
git log --oneline lgl..main          # upstream commits you are missing
git log --oneline main..lgl          # fork commits
git diff --stat main...lgl           # the fork delta from the merge base
git diff --name-only main...lgl      # files the fork changes
```

`main...lgl` is the fork delta relative to the merge base. `main..lgl` is only the fork commits, not their full diff.

The files listed by the last command are the conflict surface. Anything under `src/platform/terminal_*`, `src/ui/terminal_view.*` or `src/app/page/terminal_controller.*` is fork-only and normally conflict-free. Expect work in:

- `src/app/page/browser_page.{h,cpp}`: panel layout, focus, keyboard routing
- `src/app/workspace_application.cpp`: key routing, page bounds and inset, app id
- `src/config/settings.{h,cpp}`: terminal keys, config paths
- `src/config/keybinds.{h,cpp}`: F4 and Shift+F4
- `src/config/view_preference_writer.{h,cpp}`: panel height and open state
- `src/ui/dialogs/settings_dialog.cpp`: shell and follow-directory rows
- `src/ui/browser/places_sidebar.cpp`, `src/ui/controls/miller_view.cpp`: fills and divider
- `meson.build`: sources, dependencies, install paths
- `assets/translations/en.json`: terminal strings
- `assets/{desktop,dbus,portal,icons,completions}/`: fork names
- `packaging/lgl-luciole.spec`, `Makefile`, `justfile`, `nix/`, docs

## 4. Merge

```sh
git switch lgl
git merge main
```

If the merge goes wrong before committing:

```sh
git merge --abort
```

If there are conflicts:

```sh
git status --short
git diff --name-only --diff-filter=U
```

Resolve by category:

- **Branding**: keep upstream's new logic, then reapply the fork identity. New upstream files that install a desktop entry, service, portal file, icon or completion must use the `lgl-luciole` names. New hard-coded config, state or runtime paths must use `lgl-luciole`.
- **Terminal hooks**: keep the fork's additions. If upstream refactored `BrowserPage::keyboard`, keep the direct `m_terminalPanel.key(event)` routing and the F4 close case. If upstream changed the page body layout, keep the terminal panel as the last body child and the content inset spacer. If upstream changed `Settings`, keep `terminal_*` keys and the writer.
- **Translations**: keep both upstream's new keys and the fork's terminal keys.
- **Meson**: keep upstream's new sources and dependencies, plus the `vterm` dependency, terminal sources, renamed install paths and the template install.
- **README**: keep the fork header and badge block, then take upstream's new content below it.
- **Spec and packaging**: fork-only. Only bump `Release` and update `%files` if the installed layout changed.

## 5. Audits

Stale identity:

```sh
git grep -nE 'dev\.noctalia\.luciole|share/luciole|config/luciole|state/luciole|bin/luciole|luciole\.portal|org\.freedesktop\.impl\.portal\.desktop\.luciole' -- . ':!docs' ':!README.md' ':!lgl'
```

Expected exceptions: upstream documentation links and the `lgl-luciole` names that contain `luciole` as a substring. Every hit in source, assets, meson or the spec is a regression that needs the fork name.

Terminal integration still present:

```sh
ls src/platform/terminal_*.{h,cpp} src/ui/terminal_view.* src/app/page/terminal_controller.*
git grep -n 'KeybindCommand::TerminalPanel' -- src/config/keybinds.cpp
git grep -n 'terminal_panel\|terminal_shell\|terminal_follow_directory' -- src/config/settings.cpp
git grep -n 'vterm' -- meson.build
git grep -n 'terminal_session' -- meson.build tests/meson.build
```

Millers and lists still clear their scroll fill:

```sh
git grep -n 'clearFill' -- src/app/page/browser_page.cpp src/ui/controls/miller_view.cpp
```

## 6. Build and test

```sh
distrobox enter fedora-dev1 -- bash -lc '
  cd /run/host/development/cool_apps/luciole &&
  meson setup --reconfigure build-spike &&
  meson compile -C build-spike lgl-luciole &&
  meson test -C build-spike
'
```

`permission-service` is the only accepted failure. Confirm the binary resolves the library:

```sh
distrobox enter fedora-dev1 -- bash -lc 'cd /run/host/development/cool_apps/luciole && ldd build-spike/lgl-luciole | grep vterm'
```

Manual tests, run by the maintainer. The automated suite does not cover the panel:

1. F4 opens, closes, restores focus, and the state survives a restart.
2. Typing, Tab completion, Shift+Tab, Ctrl+C and Ctrl+D reach the shell.
3. Wheel and Shift+PageUp scroll back; typing returns to the live screen.
4. `cd` in the shell follows the browser, and clicking a folder writes `cd` to the shell.
5. The shell selector restarts the session in the current directory.
6. Theme change recolours existing terminal output.
7. Sidebar and terminal share a surface; the file list is darker; the divider is 1px.

## 7. Package

1. Bump `Release` in `packaging/lgl-luciole.spec` and add a changelog entry.
2. Build the SRPM and binary RPM:

```sh
distrobox enter fedora-dev1 -- bash -lc '
  cd /run/host/development/cool_apps/luciole &&
  make rpm
'
```

The SRPM lands in `result/`; the binary and debug packages land in `result/x86_64/`.

3. Install and manually test the packaged build, including the FileManager1 service and the portal backend.

## 8. Publish

```sh
git push github lgl
git tag lgl-<version>-<release>
git push github lgl-<version>-<release>
```

`main` is optional on GitHub. If it is mirrored, push it after step 2. Never push `upstream`; its push URL is `no_push`.

### Cleanup the rollback tag

Once the merge is verified, tested, packaged and pushed:

```sh
git tag -d backup/pre-upstream-<timestamp>
```

The tag is local, so that command is enough. If you ever pushed it to a remote, delete those refs too:

```sh
git push github --delete backup/pre-upstream-<timestamp>
git push origin --delete backup/pre-upstream-<timestamp>
```

Keep the tag until the packaged build has been installed and tested. It is the only way back to the pre-merge tree without rewriting history.

## 9. Rollback

Before commit:

```sh
git merge --abort
```

After commit, local only:

```sh
git reset --hard backup/pre-upstream-<timestamp>
```

If the merge was already pushed, do not rewrite history. Open a new commit that reverts the merge, or reset locally and force-push only if no one else depends on the branch.

## Known traps

- The README changes on both sides. Keep the fork header and badges, take upstream's body.
- Upstream may add new desktop entries, services, icons, completions or install paths. Each one needs the fork name.
- Upstream may add new config or state paths. Each one needs the `lgl-luciole` directory.
- `BrowserPage::keyboard` is easy to lose. Without the direct terminal routing, Tab is swallowed by focus traversal and completion stops working.
- The terminal panel relies on `libvterm`; a missing `vterm` dependency in meson fails at configure time, not at compile time.
- Do not "fix" the file list fill by changing the sidebar or terminal roles. The two-shade layout is deliberate.
