# nautilus-plugin-image-black-white

A tiny native GNOME Files (Nautilus) extension that adds **Convert to B/W** to the right-click menu of image files. It desaturates each selected image and saves a grayscale copy next to the original as `<filename>-bw.<fileext>`.

- `holiday.jpg` → `holiday-bw.jpg`
- `scan.PNG` → `scan-bw.PNG`
- `diagram.multi.part.webp` → `diagram.multi.part-bw.webp`

The extension is written in C against the Nautilus extension API and GdkPixbuf, with no Python runtime, shell helper, or external image converter.

## Quick start

```sh
git clone https://github.com/kkazakov/nautilus-plugin-image-black-white.git
cd nautilus-plugin-image-black-white

make
make test

sudo make install
nautilus -q
```

Reopen Files after `nautilus -q`, right-click an image, and choose **Convert to B/W**. The new `-bw` file appears in the same folder. See [Installation](#installation) for distribution packages and details.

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

- GNOME Files (Nautilus) 43 or newer with Nautilus extension API 4 (`libnautilus-extension-4`). Tested with Nautilus 51.2.
- GdkPixbuf 2 and GIO/GLib. Tested with GdkPixbuf 2.44.8 and GLib 2.90.2.
- A C compiler, GNU Make, and `pkg-config`.

### Distribution packages

Install the compiler, `pkg-config`, and development headers for Nautilus extension API 4 and GdkPixbuf 2.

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

On other distributions, install equivalents of those packages. The build needs the `libnautilus-extension-4` pkg-config module and the GdkPixbuf and GIO pkg-config modules, plus the corresponding C headers and linker libraries.

Confirm the Nautilus extension package is visible before building:

```sh
pkg-config --modversion libnautilus-extension-4
pkg-config --variable=extensiondir libnautilus-extension-4
```

## Installation

Clone the repository and build from its root:

```sh
git clone https://github.com/kkazakov/nautilus-plugin-image-black-white.git
cd nautilus-plugin-image-black-white
make
make test
```

`make` produces `build/libnautilus-image-black-white.so`. `make test` builds and runs the engine and extension tests.

Install the module:

```sh
sudo make install
```

The install target copies the shared module to Nautilus's compiled-in extension directory, reported by:

```sh
pkg-config --variable=extensiondir libnautilus-extension-4
```

Typical results are `/usr/lib/nautilus/extensions-4` on Arch and `/usr/lib/x86_64-linux-gnu/nautilus/extensions-4` on Debian/Ubuntu. The installed file is `libnautilus-image-black-white.so`.

`sudo` is required because Nautilus loads native extension modules from its system extension directory; it does not scan a per-user extension directory.

Restart Files so the running process loads the new module:

```sh
nautilus -q
```

This closes all open Files windows. Reopen Files and right-click an image. Alternatively, log out and back in.

### Verify the installation

```sh
EXT_DIR="$(pkg-config --variable=extensiondir libnautilus-extension-4)"
ls -l "$EXT_DIR/libnautilus-image-black-white.so"
```

Then right-click a supported local image, for example a PNG or JPEG. The menu should contain **Convert to B/W** above **Properties**.

Packagers can stage installation without touching the host filesystem:

```sh
make DESTDIR="$PWD/stage" install
```

### Uninstall

```sh
sudo make uninstall
nautilus -q
```

Reopen Files. The context-menu item is gone.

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

## Repository map

```text
.
├── Makefile                    # build, test, install, uninstall, clean
├── README.md
├── src/
│   ├── black-white.h           # conversion engine API
│   ├── black-white.c           # GdkPixbuf conversion, naming, atomic output
│   └── black-white-extension.c # NautilusMenuProvider, GTask, GNotification
└── tests/
    ├── test-black-white.c      # engine tests
    └── test-extension.c        # module-loading and provider tests
```

`build/` is generated by `make` and is ignored by Git. There are no configuration files, environment variables, background services, or runtime state.

## Tech stack

| Technology | Role |
| --- | --- |
| C | Extension and conversion engine implementation |
| GLib / GObject / GIO | Object system, async `GTask`, `GNotification`, MIME matching |
| GdkPixbuf 2 | Image decoding, EXIF/TIFF orientation, desaturation, encoding |
| Nautilus Extension API 4 (`libnautilus-extension-4`) | `NautilusMenuProvider`, `NautilusMenuItem`, `NautilusFileInfo` |
| GNU Make + pkg-config | Build, test, and installation |
| GLib `GTest` and `GModule` | Unit tests and loading the real extension module in tests |

Tested on CachyOS/Arch with GNOME Files 51.2, GCC 16.2.1, GdkPixbuf 2.44.8, and GLib 2.90.2.

## Building and testing manually

```sh
make                 # build/libnautilus-image-black-white.so
make test            # build and run both test binaries
./build/test-black-white   # engine tests only
./build/test-extension     # extension provider tests only
make clean           # remove build/
```

`make test` runs 8 engine tests and 3 extension tests:

- **Engine:** output-path rules, round-trips through every available writable format, alpha preservation, Unicode filenames, atomic overwrite and failure cleanup, permission preservation, read-only directory handling, and EXIF orientation.
- **Extension:** menu filtering (MIME, file type, remote URIs, unsupported formats, mixed selections), loading the real `.so` through Nautilus module entry points, freeing the menu item before the worker finishes, multi-file activation, and partial-failure cleanup.

The end-to-end path was also exercised with a real Nautilus 51.2 process in an isolated nested display: the context menu rendered **Convert to B/W**, activating it created the grayscale `-bw` file with identical R/G/B channels, and the Files application sent the expected notification.

## Troubleshooting

| Symptom | Likely cause | Fix |
| --- | --- | --- |
| `Package libnautilus-extension-4 was not found` during `make` | Development package missing, or Nautilus is older than extension API 4. | Install the packages from [Distribution packages](#distribution-packages). Confirm `pkg-config --modversion libnautilus-extension-4` works. |
| **Convert to B/W** missing after `sudo make install` | The running Files process loaded modules before installation. | Run `nautilus -q`, reopen Files, and right-click the image again. |
| Menu item missing for one specific image | Format is not writable by GdkPixbuf, file is remote, selection is mixed, or MIME type is not `image/*`. | Check the extension against [Supported formats](#supported-formats). Select only supported local images. |
| Menu item missing for all images | Module not installed in the directory Nautilus scans, or failed to load. | Run `EXT_DIR="$(pkg-config --variable=extensiondir libnautilus-extension-4)"; ls -l "$EXT_DIR/libnautilus-image-black-white.so"`. Run `ldd "$EXT_DIR/libnautilus-image-black-white.so"` to check for missing libraries. |
| Notification says `Could not read image: ...` | File is corrupt, truncated, or its actual content cannot be decoded by GdkPixbuf. | Re-export or repair the source image. The original and any existing `-bw` copy remain untouched. |
| Notification says `Could not create temporary file` or similar permission error | Destination folder is not writable by your user. | Fix folder permissions or choose an image in a writable folder. |
| No desktop notification appears | Do Not Disturb is enabled or notifications are disabled for Files. | Check the destination folder; the file is still written. |
| Existing `-bw` file's thumbnail does not update immediately | Files' thumbnail cache is stale. | Press `F5` in Files or reopen the folder. |
| `nautilus -q` reports no running instance | Files was not running, or another desktop file manager is in use. | Open Files. This extension targets GNOME Files (Nautilus), not Nemo, Caja, Dolphin, or Thunar. |

To inspect load-time warnings, quit Files and start it from a terminal:

```sh
nautilus -q
nautilus --new-window "$HOME/Pictures"
```

## Compatibility and support

- **Desktop:** GNOME Files (Nautilus) with extension API 4. The module is not compatible with Nautilus 42 or older, which used extension API 3.
- **Platform:** Linux/Unix-like systems with GLib, GIO, GdkPixbuf, and Nautilus's native module loader. The build was verified on Arch Linux with GNOME 51.2.
- **Issues:** report bugs and feature requests at [github.com/kkazakov/nautilus-plugin-image-black-white/issues](https://github.com/kkazakov/nautilus-plugin-image-black-white/issues).
- **Source:** [github.com/kkazakov/nautilus-plugin-image-black-white](https://github.com/kkazakov/nautilus-plugin-image-black-white).
