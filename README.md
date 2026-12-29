<p align="center">
  <img src="assets/logo.jpg" alt="Quine-McCluskey logo" width="120" />
</p>

<h1 align="center">Quine-McCluskey Minimizer</h1>

<p align="center">
  Boolean SOP expression minimizer written in pure C99 with a CLI and GTK 3 desktop GUI.
</p>

<p align="center">
  <a href="https://github.com/tofyfathy12/Quine-Mcclusky/actions/workflows/ci.yml"><img src="https://github.com/tofyfathy12/Quine-Mcclusky/actions/workflows/ci.yml/badge.svg" alt="CI status" /></a>
  <a href="https://github.com/tofyfathy12/Quine-Mcclusky/releases"><img src="https://img.shields.io/github/v/release/tofyfathy12/Quine-Mcclusky?label=release" alt="Latest release" /></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/tofyfathy12/Quine-Mcclusky" alt="MIT License" /></a>
  <img src="https://img.shields.io/badge/C-C99-blue" alt="C99" />
  <img src="https://img.shields.io/badge/UI-GTK%203-4A86CF" alt="GTK 3" />
  <img src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux-lightgrey" alt="Windows and Linux" />
</p>

---

## Demo

<p align="center">
  <img src="assets/demo.gif" alt="Quine-McCluskey GTK 3 desktop demo showing minimization before and after adding don't-cares" width="680" />
</p>

```text
$ ./build/qm_cli
Enter number of variables (1-64): 4
Enter comma-separated minterms (e.g. 0, 1, 2): 4, 8, 10, 11, 12, 15
Do you want to add don't-cares? [Y / n] y
Enter comma-separated don't-cares (e.g. 3, 7): 9, 14
Possible Functions:
AB' + AC + BC'D'
AC + AD' + BC'D'
```

## Features

- Implements the **Quine-McCluskey** algorithm and **Petrick's method** with essential prime-implicant reduction and absorption pruning.
- Supports optional **don't-care** terms and outputs **all tied minimum-term** SOP expressions.
- Handles **1 to 64 variables** using sparse `uint64_t` bitmask terms (no `2^n` arrays).
- Strict input validation: catches negative values, out-of-range terms, trailing commas, non-numeric tokens, minterm/don't-care overlaps, and EOF safely.
- Shared C99 core (`qm_core`) powering both the terminal tool (`qm_cli`) and responsive GTK 3 desktop app (`qm_gui`).

## Quick Start (Prebuilt Releases)

Download the latest archive from the [Releases](https://github.com/tofyfathy12/Quine-Mcclusky/releases) page:

- **Windows (x64)**: `quine-mcclusky-<version>-windows-x64.zip` — portable bundle with `qm_gui.exe`, `qm_cli.exe`, and the required GTK 3 DLLs (no MSYS2 needed).
  - Verify integrity in PowerShell: `Get-FileHash .\quine-mcclusky-<version>-windows-x64.zip -Algorithm SHA256` and compare against `SHA256SUMS.txt`.
  - Unsigned open-source binaries may trigger a Windows SmartScreen prompt on first launch.
- **Linux (x86_64)**: `quine-mcclusky-<version>-linux-x86_64.tar.gz` — includes `qm_cli`, `qm_gui`, and `ui/main.glade`. Install GTK 3 runtime libraries (e.g. `sudo apt install libgtk-3-0`) to run `qm_gui`.
  - Verify integrity: `sha256sum -c SHA256SUMS.txt --ignore-missing`.

## Build & Test from Source

### Ubuntu / Debian

```bash
sudo apt-get update
sudo apt-get install -y build-essential pkg-config libgtk-3-dev

make all       # builds build/qm_cli and build/qm_gui
make test      # runs assert-based unit tests
make sanitize  # runs unit tests under GCC AddressSanitizer + UBSan
```

### Windows (MSYS2 UCRT64)

```bash
pacman -S --needed make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-pkgconf \
  mingw-w64-ucrt-x86_64-gtk3 mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-python

make all       # builds build/qm_cli.exe and build/qm_gui.exe (with embedded icon)
make test      # runs unit tests
bash scripts/bundle-windows.sh v1.0.0   # optional: creates portable zip in dist/
```

## Design Decisions & Limitations

- **Bitmask term representation (`value`, `mask`)**: Replaced string-based combining and `2^k` minterm expansion with `uint64_t` bitwise operations — combining checks `mask` equality plus single-bit XOR diff, and coverage is a single `(m & ~mask) == value` check.
- **Sparse deduplication for 64 variables**: Replaced `int freq_arr[1 << n]` stack VLAs (which overflowed the stack and shifted past 31 bits) with `qsort` deduplication and a sorted two-pointer overlap scan in `O(m log m)` memory.
- **Shared core + thin front-ends**: Deduplicated logic that previously lived in two separate 1,200-line files into `src/qm_core.c` with a clean status-code API so unit tests and sanitizers cover the exact code shipped in both CLI and GUI.
- **Executable-relative UI loading**: `qm_gui` locates `ui/main.glade` relative to its own binary path so launching from any working directory works cleanly.
- **Responsive Glade layout**: Uses `GtkGrid`, `GtkHeaderBar`, and built-in Adwaita style classes (`suggested-action`, `dim-label`, `monospace`) instead of fixed coordinates or hardcoded colors, so it adapts to system light and dark themes.
- **Known limitations**:
  - Petrick's method tracks covers in a 64-bit mask and returns an error if more than **64 prime implicants** are generated.
  - Solutions are minimized by **term count** only (equal-term ties are not further ranked by literal count).
  - Variables beyond `Z` use numbered suffixes (`A1`..`Z1`, `A2`..`L2`), with complemented terms written `A1'`.

## Project Structure

```text
.
├── .github/workflows/
│   ├── ci.yml                # Linux (build, test, ASan/UBSan) & Windows UCRT64 CI
│   └── release.yml           # Tagged releases with Windows zip, Linux tarball & SHA-256
├── assets/                   # App icon, Windows resource file, logo, README screenshot
├── include/qm_core.h         # Public C API for parsing and solving
├── scripts/bundle-windows.sh # MSYS2 portable Windows bundler + third-party notices
├── src/
│   ├── qm_core.c             # Shared Quine-McCluskey + Petrick solver
│   ├── main_cli.c            # Interactive terminal wrapper (EOF/CRLF-safe)
│   └── main_gui.c            # GTK 3 desktop wrapper
├── tests/test_qm.c           # Dependency-free assert-based unit tests
├── ui/main.glade             # Responsive GTK 3 GtkBuilder interface
├── LICENSE                   # MIT License
└── Makefile
```

## Story & What I Learned

I originally built this project in early 2025 to learn digital logic minimization by implementing Quine-McCluskey and Petrick's method from scratch in pure C, then added a first desktop interface using GTK 3 and Glade. Later, I refactored the codebase into a shared C99 core, removed committed build artifacts and bundled DLLs from Git, fixed memory and undefined-behavior bugs, redesigned the Glade layout, and added automated unit tests, sanitizers, CI, and release packaging.

## License

Source code is licensed under the [MIT License](LICENSE).

Windows release archives dynamically link against unmodified third-party runtime libraries (GTK 3, GLib, Pango, Cairo, GDK-Pixbuf, MinGW-w64, and dependencies) from MSYS2 and include their license texts and source links inside `THIRD_PARTY_LICENSES/` and `THIRD_PARTY_NOTICES.md`.
