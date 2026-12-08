# Local package built from this checkout, for installing onto the host from a
# distrobox. Not an upstream distro package.
#
#   make srpm     # result/lgl-luciole-<version>-<release>.fc44.src.rpm
#   make rpm      # SRPM plus result/x86_64/ binaries and debug packages
#   sudo dnf install result/x86_64/lgl-luciole-*.rpm
#
# The Makefile generates the source tarball from the working tree; it is not
# committed. Bump Version with VERSION and Release on every rebuild so dnf
# treats it as an upgrade.

Name:           lgl-luciole
Version:        1.1.0
Release:        1%{?dist}
Summary:        Native Wayland file manager using Noctalia rendering and controls
License:        MIT
URL:            https://github.com/noctalia-dev/luciole
Source0:        %{name}-%{version}.tar.gz
Obsoletes:      luciole < 1.0.0
Conflicts:      luciole

BuildRequires:  gcc-c++
BuildRequires:  meson >= 1.1
BuildRequires:  pkgconf-pkg-config
BuildRequires:  ccache
BuildRequires:  wayland-devel
BuildRequires:  wayland-protocols-devel >= 1.49
BuildRequires:  libglvnd-devel
BuildRequires:  glib2-devel >= 2.76
BuildRequires:  freetype-devel
BuildRequires:  fontconfig-devel
BuildRequires:  cairo-devel
BuildRequires:  pango-devel
BuildRequires:  harfbuzz-devel
BuildRequires:  libxkbcommon-devel
BuildRequires:  libvterm-devel
BuildRequires:  gdk-pixbuf2-devel >= 2.44
BuildRequires:  libcurl-devel
BuildRequires:  libxml2-devel
BuildRequires:  librsvg2-devel
BuildRequires:  libpng-devel
BuildRequires:  libarchive-devel
BuildRequires:  xz-devel
BuildRequires:  libacl-devel
BuildRequires:  tomlplusplus-devel >= 3.4
BuildRequires:  json-devel
BuildRequires:  stb_image_resize2-devel

Recommends:     gvfs
Recommends:     gvfs-smb
Recommends:     glib-networking
Recommends:     ffmpegthumbnailer
Recommends:     poppler-utils
Recommends:     7zip
Recommends:     xdg-terminal-exec
Recommends:     xdg-desktop-portal

%description
Luciole, a native Wayland file manager using Noctalia rendering and controls.

It ships a file-manager and file-chooser D-Bus service plus an
xdg-desktop-portal backend. Trash, network locations, media thumbnails,
PDF previews, encrypted 7z archives and terminal actions need the optional
helpers listed as Recommends.

%prep
%autosetup

%build
%meson -Dtests=disabled -Dnative_optimizations=false -Db_ndebug=true
%meson_build

%install
%meson_install

%files
%{_bindir}/lgl-luciole
%{_datadir}/lgl-luciole
%{_datadir}/applications/com.linuxgamerlife.lgl-luciole.desktop
%{_datadir}/applications/com.linuxgamerlife.lgl-luciole-chooser.desktop
%{_datadir}/icons/hicolor/scalable/apps/com.linuxgamerlife.lgl-luciole.svg
%{_datadir}/dbus-1/services/com.linuxgamerlife.lgl-luciole.FileManager1.service
%{_datadir}/dbus-1/services/org.freedesktop.impl.portal.desktop.lgl-luciole.service
%{_datadir}/xdg-desktop-portal/portals/lgl-luciole.portal
%{_datadir}/licenses/lgl-luciole/LICENSE
%{_datadir}/bash-completion/completions/lgl-luciole
%{_datadir}/zsh/site-functions/_lgl-luciole
%{_datadir}/fish/vendor_completions.d/lgl-luciole.fish
%doc README.md

%changelog
* Tue Dec 08 2026 lgl <lgl@localhost> - 1.1.0-1
- Sync upstream Luciole 1.1.0
- Preserve the lgl-luciole terminal panel and Fedora/Nix packaging
* Mon Dec 07 2026 lgl <lgl@localhost> - 1.0.0-11
- Terminal: support modified navigation, editing and function keys
* Mon Dec 07 2026 lgl <lgl@localhost> - 1.0.0-10
- Follow Noctalia's shared Luciole palette
- Terminal: support modified Enter with Kitty and modifyOtherKeys keyboard protocols
* Mon Dec 07 2026 lgl <lgl@localhost> - 1.0.0-9
- Terminal: answer terminal queries and add mouse, focus and bracketed-paste support
* Sat Dec 05 2026 lgl <lgl@localhost> - 1.0.0-8
- Terminal split sidebar, deferred start, selection and context menu
* Sat Dec 05 2026 lgl <lgl@localhost> - 1.0.0-7
- Fix terminal focus, exit and input handling
* Sat Dec 05 2026 lgl <lgl@localhost> - 1.0.0-6
- Use a 1px sidebar divider and drop the terminal command label
* Sat Dec 05 2026 lgl <lgl@localhost> - 1.0.0-5
- Remove the gap between the sidebar and file pane
* Sat Dec 05 2026 lgl <lgl@localhost> - 1.0.0-4
- Match reference terminal panel look
* Sat Dec 05 2026 lgl <lgl@localhost> - 1.0.0-3
- Rebuild for the file-list background fix
* Sat Dec 05 2026 lgl <lgl@localhost> - 1.0.0-2
- Rebuild for terminal panel persistence and sidebar background
* Sat Dec 05 2026 lgl <lgl@localhost> - 1.0.0-1
- Rename package and installed identity to lgl-luciole
* Thu Dec 03 2026 lgl <lgl@localhost> - 1.0.0-1
- Update to 1.0.0
* Mon Nov 16 2026 lgl <lgl@localhost> - 0.1.0-1
- Local build from source checkout
