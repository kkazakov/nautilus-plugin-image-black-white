# nautilus-plugin-image-black-white

A tiny native GNOME Files (Nautilus) extension that adds **Convert to B/W** to the right-click menu of image files. It desaturates each selected image and saves a grayscale copy next to the original as `<filename>-bw.<fileext>`.

- `holiday.jpg` → `holiday-bw.jpg`
- `scan.PNG` → `scan-bw.PNG`
- `diagram.multi.part.webp` → `diagram.multi.part-bw.webp`

The extension is written in C against the Nautilus extension API and GdkPixbuf, with no Python runtime, shell helper, or external image converter.

## Quick start

Release [v1.0.0](https://github.com/kkazakov/nautilus-plugin-image-black-white/releases/tag/v1.0.0) ships prebuilt packages for x86-64 systems:

- **Debian / Ubuntu (amd64):** download `nautilus-plugin-image-black-white_1.0.0-1_amd64.deb`, then run `sudo apt install ./nautilus-plugin-image-black-white_1.0.0-1_amd64.deb`.
- **Arch Linux (x86_64):** download `nautilus-plugin-image-black-white-1.0.0-1-x86_64.pkg.tar.zst`, then run `sudo pacman -U ./nautilus-plugin-image-black-white-1.0.0-1-x86_64.pkg.tar.zst`.
- **From source:** run `make && make test && sudo make install` in a clone of this repository.

Download the files from [Releases](https://github.com/kkazakov/nautilus-plugin-image-black-white/releases/tag/v1.0.0), or use the checksum-verified `curl` commands under [Installation](#installation). After installing, run `nautilus -q`, reopen Files, right-click an image, and choose **Convert to B/W**. The new `-bw` file appears in the same folder.

## Features

- Top-level **Convert to B/W** item in the Files context menu.
- Works on one image or a multi-file selection of supported images.
- Runs conversion on a worker thread so the Files window stays responsive.
- Reports results and failures through desktop notifications from the running Files application.
- Never modifies the original image.
- Replaces an existing `<filename>-bw.<fileext>` atomically, so a failed conversion cannot truncate or corrupt a previous copy.
- Preserves alpha where the source and output format support it.
- Bakes EXIF/TIFF orientation into pixels before saving, so rotated photos stay upright.
- Preserves file permissions: a new output copies the source mode; replacing an existing output keeps the existing output's mode.
- Handles Unicode filenames, hidden filenames such as `.photo.png`, uppercase extensions, and names with multiple dots.
- Available as Debian/Ubuntu `.deb` and Arch Linux `.pkg.tar.zst` release packages, or built directly from source.

## How it works

| Selection | Result |
| --- | --- |
| Supported local image | **Convert to B/W** is shown. |
| Several supported local images | One **Convert to B/W** action converts all of them. |
| Empty selection, directory, non-image, remote file, or unsupported image format | The action is hidden. |
| Mix of supported and unsupported files | The action is hidden so no file in the selection is silently skipped. |
| Supported extension, but corrupt/unreadable source or unwritable folder | Action is shown; clicking it produces an error notification and no partial output file. |

### Output naming

The output is always written beside the source file. The original filename up to its last dot is kept, `-bw` is inserted, and the original extension (including its case) is reused.

| Original | Output |
| --- | --- |
| `photo.jpg` | `photo-bw.jpg` |
| `photo.JPEG` | `photo-bw.JPEG` |
| `archive.2026.png` | `archive.2026-bw.png` |
| `.hidden.png` | `.hidden-bw.png` |
| `photo-bw.jpg` | `photo-bw-bw.jpg` |
| `no-extension` | No action; there is no `<fileext>` to reuse |

If `<filename>-bw.<fileext>` already exists, the conversion replaces it atomically. Conversion builds the grayscale image in memory and writes it to a hidden temporary file (`.image-black-white-XXXXXX`) in the target directory before renaming it into place. On any error, the temporary file is removed and an existing output is left untouched.

### What "B/W" means

**B/W** means grayscale (zero color saturation), not a 1-bit black-or-white threshold. Colors become shades of gray with the same dimensions and, where supported, the same alpha channel. Transparent pixels stay transparent.

`<fileext>` determines the encoded output format. The source image is decoded by content, not by its extension, so a PNG saved with a `.jpg` extension loads as PNG pixels and is written as JPEG into the `-bw.jpg` output.

## Supported formats

The extension asks GdkPixbuf at runtime which formats are enabled and writable, then matches the source filename extension against their extension lists. Any enabled, writable GdkPixbuf format with a matching loader is therefore eligible. In the tested environment this includes:

| Format | Extensions | Notes |
| --- | --- | --- |
| PNG | `.png` | Lossless; alpha preserved. Covered by tests. |
| JPEG | `.jpg`, `.jpeg`, `.jpe` | Lossy, saved at quality 92; no alpha channel. |
| WebP | `.webp` | Requires a WebP-capable GdkPixbuf loader. |
| AVIF | `.avif` | Requires an AVIF-capable GdkPixbuf loader (provided here by glycin). |
| TIFF | `.tif`, `.tiff` | Alpha support depends on the GdkPixbuf loader/saver. |
| BMP | `.bmp` | Alpha support depends on the GdkPixbuf loader/saver. |
| ICO | `.ico` | Written as an RGBA ICO so PNG-compressed entries load reliably. |

What GdkPixbuf exposes depends on installed packages and loaders. Common image types that do **not** have writable GdkPixbuf loaders in the tested environment are hidden from the menu: GIF, SVG, HEIC/HEIF, JPEG XL, QOI, and camera RAW formats. Adding a writable GdkPixbuf loader for one of them makes it eligible automatically.

Other limits:

- Local files only. Remote GVFS locations such as `smb://`, `sftp://`, or `dav://` do not expose a local path and are hidden.
- Metadata such as EXIF, XMP, IPTC, and ICC profiles is not copied to the output. EXIF/TIFF orientation is applied to pixels first; other metadata is dropped.
- The extension does not load animated image frames or write animations.
- Files on read-only directories can still be selected, but conversion fails with a notification.

## Requirements

### Runtime

- GNOME Files (Nautilus) 43 or newer with Nautilus extension API 4 (`libnautilus-extension-4`). Tested with Nautilus 51.2.
- GdkPixbuf 2 and GIO/GLib. Tested with GdkPixbuf 2.44.8 and GLib 2.90.2.
- Release packages pull in these libraries automatically through `apt` or `pacman`.

### Build from source

- A C compiler, GNU Make, and `pkg-config`.
- Nautilus extension API 4 headers and GdkPixbuf 2 headers, as listed below.

### Build dependencies by distribution

**Arch Linux, CachyOS, Manjaro:**

```sh
sudo pacman -S --needed base-devel pkgconf libnautilus-extension gdk-pixbuf2
```

**Debian, Ubuntu, Linux Mint, Pop!\_OS:**

```sh
sudo apt update
sudo apt install build-essential pkg-config libnautilus-extension-dev libgdk-pixbuf-2.0-dev
```

**Fedora:**

```sh
sudo dnf install gcc make pkgconf-pkg-config nautilus-devel gdk-pixbuf2-devel
```

On other distributions, install equivalents of those packages. The build needs the `libnautilus-extension-4` pkg-config module and the GdkPixbuf and GIO pkg-config modules, plus headers and linker libraries. Confirm before building:

```sh
pkg-config --modversion libnautilus-extension-4
pkg-config --variable=extensiondir libnautilus-extension-4
```

## Installation

Every installation method places the same module, `libnautilus-image-black-white.so`, in Nautilus's compiled-in extension directory: `/usr/lib/nautilus/extensions-4` on Arch and `/usr/lib/x86_64-linux-gnu/nautilus/extensions-4` on Debian/Ubuntu. Choose **one** method. After installing, restart Files with `nautilus -q` and reopen it.

### Option 1: Install the Debian / Ubuntu package

Release asset: [`nautilus-plugin-image-black-white_1.0.0-1_amd64.deb`](https://github.com/kkazakov/nautilus-plugin-image-black-white/releases/download/v1.0.0/nautilus-plugin-image-black-white_1.0.0-1_amd64.deb)

- **Architecture:** `amd64` / x86-64.
- **Built on:** clean Debian 12 (bookworm), so it runs on Debian 12+ and Ubuntu 24.04+ (both ship Nautilus 43 or newer). Ubuntu 22.04 ships Nautilus 42 and is not supported by this binary package; use a newer release or build from source on a system with Nautilus 43+.
- **Dependencies:** `nautilus (>= 43~)`, `libnautilus-extension4 (>= 43~)`, `libgdk-pixbuf-2.0-0`, `libglib2.0-0`, and `libc6`, resolved by `apt`.
- **Installed files:** the extension module, `/usr/share/doc/nautilus-plugin-image-black-white/README.md.gz`, `changelog.Debian.gz`, and `copyright`.

```sh
mkdir -p ~/Downloads/nautilus-plugin-image-black-white
cd ~/Downloads/nautilus-plugin-image-black-white
curl -fLO https://github.com/kkazakov/nautilus-plugin-image-black-white/releases/download/v1.0.0/nautilus-plugin-image-black-white_1.0.0-1_amd64.deb
curl -fLO https://github.com/kkazakov/nautilus-plugin-image-black-white/releases/download/v1.0.0/SHA256SUMS
sha256sum -c SHA256SUMS --ignore-missing
sudo apt install ./nautilus-plugin-image-black-white_1.0.0-1_amd64.deb
nautilus -q
```

If your `apt` version does not accept a local `.deb` path, use `sudo dpkg -i ./nautilus-plugin-image-black-white_1.0.0-1_amd64.deb` followed by `sudo apt-get install -f` to resolve dependencies.

Uninstall:

```sh
sudo apt remove nautilus-plugin-image-black-white
nautilus -q
```

### Option 2: Install the Arch Linux package

Release asset: [`nautilus-plugin-image-black-white-1.0.0-1-x86_64.pkg.tar.zst`](https://github.com/kkazakov/nautilus-plugin-image-black-white/releases/download/v1.0.0/nautilus-plugin-image-black-white-1.0.0-1-x86_64.pkg.tar.zst)

- **Architecture:** `x86_64`.
- **Built on:** clean official Arch Linux (`base-devel`) with generic x86-64 flags, not CachyOS/znver4-optimized binaries.
- **Dependencies:** `nautilus>=43` and `gdk-pixbuf2`, resolved by `pacman`.
- **Installed files:** `/usr/lib/nautilus/extensions-4/libnautilus-image-black-white.so` and `/usr/share/licenses/nautilus-plugin-image-black-white/LICENSE`.

```sh
mkdir -p ~/Downloads/nautilus-plugin-image-black-white
cd ~/Downloads/nautilus-plugin-image-black-white
curl -fLO https://github.com/kkazakov/nautilus-plugin-image-black-white/releases/download/v1.0.0/nautilus-plugin-image-black-white-1.0.0-1-x86_64.pkg.tar.zst
curl -fLO https://github.com/kkazakov/nautilus-plugin-image-black-white/releases/download/v1.0.0/SHA256SUMS
sha256sum -c SHA256SUMS --ignore-missing
sudo pacman -U ./nautilus-plugin-image-black-white-1.0.0-1-x86_64.pkg.tar.zst
nautilus -q
```

You can also build the package from the included [`PKGBUILD`](packaging/arch/PKGBUILD):

```sh
cd packaging/arch
makepkg -si
```

`makepkg` requires `base-devel` and network access to fetch the `v1.0.0` git tag; its `check()` step runs `make test` before packaging.

Uninstall:

```sh
sudo pacman -R nautilus-plugin-image-black-white
nautilus -q
```

### Option 3: Build and install from source

On systems with the [build dependencies](#build-dependencies-by-distribution), clone the repository and build:

```sh
git clone https://github.com/kkazakov/nautilus-plugin-image-black-white.git
cd nautilus-plugin-image-black-white
make
make test
```

`make` produces `build/libnautilus-image-black-white.so`; `make test` builds and runs the engine and extension tests. Install the module into Nautilus's extension directory:

```sh
sudo make install
```

The install target copies the module to the directory reported by `pkg-config --variable=extensiondir libnautilus-extension-4`. `sudo` is required because Nautilus loads native extension modules from its system extension directory; it does not scan a per-user extension directory. Packagers can stage the install with `make DESTDIR="$PWD/stage" install`.

Restart Files so the running process loads the new module:

```sh
nautilus -q
```

This closes all open Files windows. Reopen Files and right-click an image.

Uninstall:

```sh
sudo make uninstall
nautilus -q
```

### Verify the installation

Confirm the module is present using the command for your install method:

```sh
# Debian / Ubuntu package
dpkg -L nautilus-plugin-image-black-white | grep libnautilus-image-black-white.so

# Arch Linux package
pacman -Ql nautilus-plugin-image-black-white | grep libnautilus-image-black-white.so

# Source install
EXT_DIR="$(pkg-config --variable=extensiondir libnautilus-extension-4)"
ls -l "$EXT_DIR/libnautilus-image-black-white.so"
```

Then right-click a supported local image, for example a PNG or JPEG. The menu should contain **Convert to B/W** above **Properties**.

## Usage

1. Open a folder in Files.
2. Right-click a supported image, or select several supported images and right-click one of them.
3. Choose **Convert to B/W**.
4. Wait for the desktop notification. On success it shows the new filename, such as `holiday-bw.jpg`. The new file appears in the same folder through Files' normal directory monitoring.
5. If conversion fails, a high-priority notification names the file and error. No partial output is left behind.

You do not need to open the image first. The action works from icon/grid view and list view wherever Files shows the standard context menu.

## Architecture at a glance

The project has two runtime components plus their tests.

| Component | Location | Responsibility |
| --- | --- | --- |
| Nautilus menu provider | [`src/black-white-extension.c`](src/black-white-extension.c) | Implements `NautilusMenuProvider`; validates the selection; builds the **Convert to B/W** item; copies selected paths into an async `GTask`; sends result notifications. |
| Conversion engine | [`src/black-white.c`](src/black-white.c), [`src/black-white.h`](src/black-white.h) | Maps extensions to writable GdkPixbuf formats; loads and orients images; desaturates; writes atomically; preserves permissions. |
| Engine tests | [`tests/test-black-white.c`](tests/test-black-white.c) | Tests naming, format round-trips, alpha, Unicode, atomic overwrite, failure handling, permissions, and orientation. |
| Extension tests | [`tests/test-extension.c`](tests/test-extension.c) | Loads the real shared module with a test `GTypeModule`, mocks `NautilusFileInfo`, and tests menu filtering and async activation. |

```mermaid
flowchart LR
    A[Files selection] -->|get_file_items| B[Nautilus menu provider]
    B -->|Convert to B/W activated| C[GTask worker thread]
    C --> D[Conversion engine]
    D -->|GdkPixbuf load + desaturate| E[Temp file in target folder]
    E -->|atomic rename| F["&lt;name&gt;-bw.&lt;ext&gt;"]
    C -->|completion on main loop| G[GNotification via running Files app]
```

### Data flow

1. Files calls `get_file_items()` on the `ImageBlackWhiteProvider` object with the selected `NautilusFileInfo` objects.
2. The provider accepts the selection only if every file is not gone, is a regular file, has MIME type under `image/*`, has a local path, and has an extension belonging to an enabled writable GdkPixbuf format.
3. The menu item stores the local paths. Activating it copies them into a `ConversionJob` and runs conversion in a `GTask` worker thread, so the GTK main loop is not blocked.
4. For each file, the conversion engine selects the output format from the filename extension, loads pixels with GdkPixbuf, applies embedded EXIF/TIFF orientation, and runs `gdk_pixbuf_saturate_and_pixelate(..., 0.0, FALSE)` to produce grayscale.
5. The engine writes the encoded result to a hidden temporary file in the destination directory, sets its mode, and renames it over `<stem>-bw.<ext>`. On failure it unlinks the temporary file.
6. When all files finish, the `GTask` completion callback runs on the main loop and sends one `GNotification` through `g_application_get_default()`, which is the running Files application. Notification ID `image-black-white-result` replaces the previous result notification instead of stacking.

### Design decisions

- **Native C rather than a script:** the menu entry is a real top-level `NautilusMenuItem`, not an entry in the nested Scripts submenu, and it has no Python or external process dependency.
- **GdkPixbuf only:** no ImageMagick/GraphicsMagick process is spawned. Supported formats follow installed GdkPixbuf loaders, and the menu is hidden for formats that cannot be written back with the same extension.
- **One extension directory:** supporting every installed loader automatically means format support is probed with `gdk_pixbuf_get_formats()` and `gdk_pixbuf_format_is_writable()` at menu time.
- **All-or-nothing menu visibility:** showing the action only when every selected file is convertible avoids partially converting a mixed selection without telling the user.
- **Atomic replace:** predictable `-bw` names make repeat conversions idempotent, while temp-file-plus-rename ensures an encoding or permission failure never destroys an existing output.
- **Notifications through Files:** sending via the Files `GApplication` gives native notifications without shipping a separate notification daemon or desktop entry.
- **Single shared module across packages:** the `.deb`, Arch package, and source install all ship the same `libnautilus-image-black-white.so`; packaging only adds metadata, dependencies, and docs.

## Repository map

```text
.
├── LICENSE                          # MIT license
├── Makefile                         # build, test, install, uninstall, clean
├── README.md
├── debian/                          # Debian/Ubuntu packaging
│   ├── changelog                    # 1.0.0-1
│   ├── control                      # source and binary package metadata
│   ├── copyright                    # MIT copyright for Debian
│   ├── docs                         # installs README.md
│   ├── install                      # installs the extension module
│   ├── rules                        # debhelper build, test, and install rules
│   └── source/format                # 3.0 (quilt)
├── packaging/
│   └── arch/
│       └── PKGBUILD                 # Arch package building tag v1.0.0
├── src/
│   ├── black-white.h                # conversion engine API
│   ├── black-white.c                # GdkPixbuf conversion, naming, atomic output
│   └── black-white-extension.c      # NautilusMenuProvider, GTask, GNotification
└── tests/
    ├── test-black-white.c           # engine tests
    └── test-extension.c             # module-loading and provider tests
```

`build/`, `debian/.debhelper/`, `debian/tmp/`, `packaging/arch/src/`, `packaging/arch/pkg/`, and generated package files are ignored by Git. There are no configuration files, environment variables, background services, or runtime state.

## Tech stack

| Technology | Role |
| --- | --- |
| C | Extension and conversion engine implementation |
| GLib / GObject / GIO | Object system, async `GTask`, `GNotification`, MIME matching |
| GdkPixbuf 2 | Image decoding, EXIF/TIFF orientation, desaturation, encoding |
| Nautilus Extension API 4 (`libnautilus-extension-4`) | `NautilusMenuProvider`, `NautilusMenuItem`, `NautilusFileInfo` |
| GNU Make + pkg-config | Build, test, and source installation |
| GLib `GTest` and `GModule` | Unit tests and loading the real extension module in tests |
| `dpkg-buildpackage` + `debhelper` | Debian/Ubuntu `.deb` packaging |
| `makepkg` + `PKGBUILD` | Arch Linux package building |

Source builds were tested on CachyOS/Arch with GNOME Files 51.2, GCC 16.2.1, GdkPixbuf 2.44.8, and GLib 2.90.2. Release package verification is summarized under [Compatibility and support](#compatibility-and-support).

## Building and testing manually

```sh
make                         # build/libnautilus-image-black-white.so
make test                    # build and run both test binaries
./build/test-black-white     # engine tests only
./build/test-extension       # extension provider tests only
make clean                   # remove build/
```

`make test` runs 8 engine tests and 3 extension tests:

- **Engine:** output-path rules, round-trips through every available writable format, alpha preservation, Unicode filenames, atomic overwrite and failure cleanup, permission preservation, read-only directory handling, and EXIF orientation.
- **Extension:** menu filtering (MIME, file type, remote URIs, unsupported formats, mixed selections), loading the real `.so` through Nautilus module entry points, freeing the menu item before the worker finishes, multi-file activation, and partial-failure cleanup.

The end-to-end path was also exercised with a real Nautilus 51.2 process in an isolated nested display: the context menu rendered **Convert to B/W**, activating it created the grayscale `-bw` file with identical R/G/B channels, and the Files application sent the expected notification.

## Building release packages

Release **1.0.0** is the version in `debian/changelog` (`1.0.0-1`) and `packaging/arch/PKGBUILD` (`pkgver=1.0.0`, `pkgrel=1`). The Makefile passes hardening/linker flags from the environment, so both packaging systems apply their standard build flags.

### Debian / Ubuntu `.deb`

On Debian 12+ or Ubuntu 24.04+ with `build-essential`, `debhelper`, `pkg-config`, `libnautilus-extension-dev`, and `libgdk-pixbuf-2.0-dev`:

```sh
dpkg-buildpackage -b -us -uc
```

This builds and tests in the source tree, then writes the binary package and related files to the parent directory:

```text
../nautilus-plugin-image-black-white_1.0.0-1_amd64.deb
```

Build on the oldest Debian/Ubuntu release you intend to support so the resulting binary does not require a newer glibc. The release `.deb` is built in a clean Debian 12 container.

### Arch Linux package

```sh
cd packaging/arch
makepkg -f
```

`makepkg` fetches the pinned `v1.0.0` git tag, builds, runs `make test`, and writes:

```text
nautilus-plugin-image-black-white-1.0.0-1-x86_64.pkg.tar.zst
```

Run `makepkg -si` instead of `makepkg -f` to install the result immediately. Build in a clean Arch Linux environment (container or chroot) so `makepkg.conf` uses generic `x86_64` flags rather than machine-specific tuning.

### Checksums and release assets

Each release attaches:

- `nautilus-plugin-image-black-white_1.0.0-1_amd64.deb`
- `nautilus-plugin-image-black-white-1.0.0-1-x86_64.pkg.tar.zst`
- `SHA256SUMS`

The packages are currently unsigned; verify the downloaded files against `SHA256SUMS` before installing. GitHub's auto-generated source archives for tag `v1.0.0` are listed alongside the packages if you prefer building from a source snapshot.

## Troubleshooting

| Symptom | Likely cause | Fix |
| --- | --- | --- |
| `apt install ./...deb` cannot satisfy `nautilus (>= 43~)` | Distribution ships Nautilus 42 or older (for example Ubuntu 22.04). | Upgrade to Debian 12+/Ubuntu 24.04+, or build from source on a system with Nautilus 43+. |
| `dpkg -i` reports missing dependencies | Local `dpkg` does not resolve dependencies from a `.deb` file. | Run `sudo apt-get install -f` afterwards, or use `sudo apt install ./nautilus-plugin-image-black-white_1.0.0-1_amd64.deb`. |
| Package architecture error (`wrong ELF class`, `amd64`/`x86_64`) | Release packages are x86-64 only. | Build from source on ARM or other architectures. |
| `Package libnautilus-extension-4 was not found` during `make` | Source build dependencies are missing, or Nautilus is older than API 4. | Install the packages from [Build dependencies by distribution](#build-dependencies-by-distribution). |
| **Convert to B/W** missing after installation | The running Files process loaded modules before installation. | Run `nautilus -q`, reopen Files, and right-click the image again. |
| Menu item missing for all images after package install | Module not installed where Nautilus scans, or failed to load. | Check the module path with the command in [Verify the installation](#verify-the-installation), then run `ldd` on the module to check for missing libraries. |
| Menu item missing for one specific image | Format is not writable by GdkPixbuf, file is remote, selection is mixed, or MIME type is not `image/*`. | Check the extension against [Supported formats](#supported-formats). Select only supported local images. |
| Notification says `Could not read image: ...` | File is corrupt, truncated, or its actual content cannot be decoded by GdkPixbuf. | Re-export or repair the source image. The original and any existing `-bw` copy remain untouched. |
| Notification says `Could not create temporary file` or similar permission error | Destination folder is not writable by your user. | Fix folder permissions or choose an image in a writable folder. |
| No desktop notification appears | Do Not Disturb is enabled or notifications are disabled for Files. | Check the destination folder; the file is still written. |
| Existing `-bw` file's thumbnail does not update immediately | Files' thumbnail cache is stale. | Press `F5` in Files or reopen the folder. |
| `nautilus -q` reports no running instance | Files was not running, or another file manager is in use. | Open Files. This extension targets GNOME Files (Nautilus), not Nemo, Caja, Dolphin, or Thunar. |

To inspect load-time warnings, quit Files and start it from a terminal:

```sh
nautilus -q
nautilus --new-window "$HOME/Pictures"
```

## Compatibility and support

- **Desktop:** GNOME Files (Nautilus) with extension API 4. The module is not compatible with Nautilus 42 or older, which used extension API 3.
- **Prebuilt packages (v1.0.0):** `.deb` for `amd64` on Debian 12+ and Ubuntu 24.04+; `.pkg.tar.zst` for `x86_64` Arch Linux. Package installation and extension provider tests are verified on Debian 12, Ubuntu 24.04, and Arch Linux.
- **Source:** Linux/Unix-like systems with Nautilus 43+, GLib, GIO, GdkPixbuf, and a C toolchain. Verified on CachyOS/Arch with GNOME Files 51.2.
- **Issues:** report bugs and feature requests at [github.com/kkazakov/nautilus-plugin-image-black-white/issues](https://github.com/kkazakov/nautilus-plugin-image-black-white/issues).
- **Source:** [github.com/kkazakov/nautilus-plugin-image-black-white](https://github.com/kkazakov/nautilus-plugin-image-black-white).
