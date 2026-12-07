<p align="center">
  <img src="assets/icons/com.linuxgamerlife.lgl-luciole.svg" alt="Luciole Logo" width="192" />
</p>

<p align="center">
  <a href="https://github.com/linuxgamerlife/lgl-luciole/commits">
    <img src="https://img.shields.io/github/last-commit/linuxgamerlife/lgl-luciole?style=for-the-badge&labelColor=FFF59B&color=FFF59B&logo=git&logoColor=070722&label=commit" alt="Last commit" />
  </a>
  <a href="https://github.com/linuxgamerlife/lgl-luciole/tags">
    <img src="https://img.shields.io/github/v/tag/linuxgamerlife/lgl-luciole?style=for-the-badge&labelColor=FFF59B&color=FFF59B&logo=github&logoColor=070722&label=release" alt="Latest tag" />
  </a>
  <a href="https://github.com/linuxgamerlife/lgl-luciole/stargazers">
    <img src="https://img.shields.io/github/stars/linuxgamerlife/lgl-luciole?style=for-the-badge&labelColor=FFF59B&color=FFF59B&logo=github&logoColor=070722" alt="GitHub stars" />
  </a>
  <a href="https://docs.noctalia.dev/luciole/">
    <img src="https://img.shields.io/badge/docs-FFF59B?style=for-the-badge&logo=gitbook&logoColor=070722&labelColor=FFF59B" alt="Documentation" />
  </a>
  <a href="https://discord.noctalia.dev">
    <img src="https://img.shields.io/badge/discord-FFF59B?style=for-the-badge&labelColor=FFF59B&logo=discord&logoColor=070722" alt="Discord" />
  </a>
</p>

# lgl-luciole

> **lgl-luciole** is a Fedora-focused fork of
> [noctalia-dev/luciole](https://github.com/noctalia-dev/luciole).
>
> It is packaged for Fedora in the
> [linuxgamerlife/lgl-essentials](https://copr.fedorainfracloud.org/coprs/linuxgamerlife/lgl-essentials/)
> COPR and provides a Nix flake for `x86_64-linux` and `aarch64-linux`.
>
> It adds an embedded terminal panel (F4) with PTY, scrollback, themed
> ANSI colours, two-way directory sync, mouse reporting and
> Kitty/modifyOtherKeys keyboard support.
>
> Fork branch: `lgl`. Upstream mirror: `main`.
> Upstream docs still describe the base application.

A personal fork of Luciole, the native Wayland file manager built to stay smooth: quick to start, fluid when scrolling through large folders, and previews that never block the window.

It offers grid, list and Miller column views, tabs, split view and rich file previews, and runs on any Wayland compositor. It also serves as the Open and Save file picker for other applications through xdg-desktop-portal. It pairs naturally with [Noctalia](https://github.com/noctalia-dev/noctalia) and [Umbriel](https://github.com/noctalia-dev/umbriel). Under the hood: C++23, direct Wayland and OpenGL ES, with no Qt or GTK.

<table>
  <tr>
    <td><a href="assets/screenshots/quick-look.png"><img src="assets/screenshots/quick-look.png" alt="Quick Look dialog previewing a wallpaper over the grid view" width="440" /></a></td>
    <td><a href="assets/screenshots/list-grouped.png"><img src="assets/screenshots/list-grouped.png" alt="Downloads in list view, grouped by type, with the preview pane" width="440" /></a></td>
  </tr>
  <tr>
    <td><a href="assets/screenshots/columns-text-preview.png"><img src="assets/screenshots/columns-text-preview.png" alt="Column view with a Markdown file previewed as text" width="440" /></a></td>
    <td><a href="assets/screenshots/split-view.png"><img src="assets/screenshots/split-view.png" alt="Split view with a wallpaper grid and the Downloads list" width="440" /></a></td>
  </tr>
</table>

## Why Luciole?

We wanted a file manager that responds as fast as we can move. Folders with thousands of files should open and scroll without a stutter, thumbnails should fill in as you go instead of freezing the view, and a second window should not cost a second application.

That shaped how Luciole is built:

- **GPU rendering:** the interface draws directly through OpenGL ES, so scrolling, zooming and resizing stay fluid even with many thumbnails on screen.
- **Nothing blocks the window:** folder listing, file operations and thumbnail decoding run in the background, and image decoding happens in sandboxed helper processes.
- **One process, many windows:** every window shares a single process, so extra windows and tabs stay light on memory.
- **Shared caches:** thumbnails are reused from the standard freedesktop cache, so folders you have already browsed in other file managers appear instantly.

It also aims to be complete enough for everyday work with archives, network shares and large photo folders, while staying consistent with the rest of the Noctalia family.

To understand the values and philosophy guiding the project, read our [ethos](https://noctalia.dev/ethos).

## Features

- **Browsing:** grid, list and optional Miller columns, with tabs, separate windows, split view, adjustable zoom, sortable detail columns and Type/Date Modified grouping in Grid and List
- **Navigation and search:** clickable breadcrumbs, path completion, recursive filename search and instant filtering of the current folder
- **Thumbnails and previews:** images, video, text and PDF pages, plus file and media metadata
- **File operations:** copy, move, links, batch rename, folder merging, conflict choices, Trash and restoration, with [Undo and Redo](docs/user/undo-redo.md) for most actions
- **Archives:** browse, create and extract, with password prompts for [encrypted formats](docs/user/archives.md#supported-inputs)
- **Places:** an adaptive sidebar with shared bookmarks, mounted drives, LUKS unlock prompts and optional folder trees
- **File picker:** a [portal backend](docs/user/file-picker.md) that provides Luciole's Open and Save dialogs to other applications
- **Desktop integration:** SFTP, SMB and WebDAV locations, Open With, terminal actions and [custom scripts](docs/user/scripts.md)
- **Terminal:** embedded panel (F4) with scrollback, mouse, copy/paste, bracketed paste and extended keyboard protocols
- **Configuration:** built-in settings, live-reloaded TOML, icon themes and configurable colors

## Install and run

### Fedora

lgl-luciole is packaged for Fedora in the
[linuxgamerlife/lgl-essentials COPR](https://copr.fedorainfracloud.org/coprs/linuxgamerlife/lgl-essentials/).

```sh
sudo dnf copr enable linuxgamerlife/lgl-essentials
sudo dnf install lgl-luciole
```

Launch it from your application menu, or from a terminal:

```sh
lgl-luciole
lgl-luciole ~/Downloads
```

### Nix

This repository is a flake for `x86_64-linux` and `aarch64-linux`. Enable the `nix-command` and `flakes` experimental features before using the commands below.

Run it without installing:

```sh
nix run github:linuxgamerlife/lgl-luciole
```

#### Add to your profile

Install the package into your user profile:

```sh
nix profile add github:linuxgamerlife/lgl-luciole
```

Upgrade or remove it later with:

```sh
nix profile upgrade lgl-luciole
nix profile remove lgl-luciole
```

#### Use as a flake input

Add the flake to your own `flake.nix`:

```nix
{
  inputs.lgl-luciole.url = "github:linuxgamerlife/lgl-luciole";
}
```

Then install the package from the input, for example in a NixOS or Home Manager configuration:

```nix
{ inputs, pkgs, ... }:
{
  environment.systemPackages = [
    inputs.lgl-luciole.packages.${pkgs.stdenv.hostPlatform.system}.default
  ];
}
```

The flake also exposes `nixosModules.default`, `homeModules.default` and `hjemModules.default`. The NixOS module installs the package with `programs.luciole.enable = true;`:

```nix
{ inputs, ... }:
{
  imports = [ inputs.lgl-luciole.nixosModules.default ];

  programs.luciole.enable = true;
}
```

On NixOS, enable `services.gvfs.enable = true;` for Trash and remote folders. See the [installation guide](docs/user/installation.md#nixos) for the Home Manager and hjem modules, GVfs setup and binary cache details. The guide's Nix examples use the upstream `github:noctalia-dev/luciole` URL; substitute `github:linuxgamerlife/lgl-luciole` when following them.

### Source

Build from source with the [building guide](docs/user/building.md). The Fedora package is defined in [`packaging/lgl-luciole.spec`](packaging/lgl-luciole.spec) and the [Makefile](Makefile).

The upstream [installation guide](docs/user/installation.md) describes the base application and upstream package names.

## Configuration

Open Settings with Ctrl+, or from the main menu; changes apply immediately. For manual configuration, use `~/.config/lgl-luciole/config.toml`. The [configuration guide](docs/user/configuration.md) covers every preference.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for development builds, code style and checks, and the [design notes](docs/design/README.md) for architecture. Bug reports are always welcome on the [issue tracker](https://github.com/linuxgamerlife/lgl-luciole/issues); help and discussion happen on [Discord](https://discord.noctalia.dev).

Translations are welcome on [Noctalia Translate](https://i18n.noctalia.dev).

## Donations

Donations are appreciated but completely optional.

<p>
  <a href="https://www.buymeacoffee.com/noctalia">
    <img src="https://img.shields.io/badge/Buy_Me_a_Coffee-FFF59B?style=for-the-badge&logo=buymeacoffee&logoColor=070722&labelColor=FFF59B" alt="Buy Me a Coffee">
  </a>
  <a href="https://ko-fi.com/noctaliadev">
    <img src="https://img.shields.io/badge/Ko--fi-FFF59B?style=for-the-badge&logo=kofi&logoColor=070722&labelColor=FFF59B" alt="Ko-fi">
  </a>
</p>

## License

MIT License. See [LICENSE](LICENSE) for details.

## Star History

<p align="center">
  <a href="https://noctalia.dev/luciole">
    <img src="https://api.noctalia.dev/stars-animated/luciole" alt="Star History" />
  </a>
</p>
