#!/usr/bin/env bash
set -euo pipefail

VERSION="${1:-dev}"
PREFIX="${MINGW_PREFIX:-/ucrt64}"
PKG_NAME="quine-mcclusky-${VERSION}-windows-x64"
STAGE="dist/${PKG_NAME}"
ZIP_PATH="dist/${PKG_NAME}.zip"

if [ ! -d "${PREFIX}/bin" ]; then
  echo "Error: MSYS2 prefix '${PREFIX}/bin' not found." >&2
  exit 1
fi

echo "==> Building release binaries (${PREFIX})..."
make clean all GUI_LDFLAGS="-mwindows"

echo "==> Staging ${STAGE}..."
rm -rf "${STAGE}" "${ZIP_PATH}"
mkdir -p "${STAGE}/ui" "${STAGE}/assets" "${STAGE}/etc/gtk-3.0" \
  "${STAGE}/share/glib-2.0/schemas" "${STAGE}/lib/gdk-pixbuf-2.0/2.10.0" \
  "${STAGE}/share/icons" "${STAGE}/THIRD_PARTY_LICENSES"

cp build/qm_gui.exe build/qm_cli.exe "${STAGE}/"
cp ui/main.glade "${STAGE}/ui/"
cp assets/app.ico "${STAGE}/assets/"
cp LICENSE README.md "${STAGE}/"

echo "==> Copying required DLLs via ldd..."
copy_dlls() {
  local bin="$1"
  ldd "$bin" | awk -v pfx="${PREFIX}/bin/" 'tolower(substr($3, 1, length(pfx))) == tolower(pfx) && tolower($3) ~ /\.dll$/ { print $3 }' | sort -u | while read -r dll; do
    if [ -f "$dll" ] && [ ! -f "${STAGE}/$(basename "$dll")" ]; then
      cp "$dll" "${STAGE}/"
    fi
  done
}
copy_dlls "${STAGE}/qm_gui.exe"
copy_dlls "${STAGE}/qm_cli.exe"

echo "==> Copying minimal GTK3 runtime data..."
if [ -d "${PREFIX}/share/glib-2.0/schemas" ]; then
  cp "${PREFIX}/share/glib-2.0/schemas/"*.xml "${STAGE}/share/glib-2.0/schemas/" 2>/dev/null || true
  if command -v glib-compile-schemas >/dev/null 2>&1; then
    glib-compile-schemas "${STAGE}/share/glib-2.0/schemas"
  elif [ -f "${PREFIX}/share/glib-2.0/schemas/gschemas.compiled" ]; then
    cp "${PREFIX}/share/glib-2.0/schemas/gschemas.compiled" "${STAGE}/share/glib-2.0/schemas/"
  fi
fi

if [ -d "${PREFIX}/lib/gdk-pixbuf-2.0/2.10.0/loaders" ]; then
  cp -r "${PREFIX}/lib/gdk-pixbuf-2.0/2.10.0/loaders" "${STAGE}/lib/gdk-pixbuf-2.0/2.10.0/"
  if [ -f "${PREFIX}/lib/gdk-pixbuf-2.0/2.10.0/loaders.cache" ]; then
    PREFIX_WIN="$(cygpath -m "${PREFIX}" 2>/dev/null || echo "${PREFIX}")"
    sed -e "s|${PREFIX_WIN}/||g" -e "s|${PREFIX}/||g" \
      "${PREFIX}/lib/gdk-pixbuf-2.0/2.10.0/loaders.cache" \
      > "${STAGE}/lib/gdk-pixbuf-2.0/2.10.0/loaders.cache"
  fi
  for loader in "${STAGE}/lib/gdk-pixbuf-2.0/2.10.0/loaders/"*.dll; do
    [ -f "$loader" ] && copy_dlls "$loader"
  done
fi

for theme in Adwaita hicolor; do
  if [ -d "${PREFIX}/share/icons/${theme}" ]; then
    cp -r "${PREFIX}/share/icons/${theme}" "${STAGE}/share/icons/"
  fi
done

cat > "${STAGE}/etc/gtk-3.0/settings.ini" <<'EOF'
[Settings]
gtk-theme-name = Adwaita
gtk-icon-theme-name = Adwaita
gtk-font-name = Segoe UI 10
EOF

echo "==> Copying third-party runtime license notices..."
LICENSE_PKGS=(
  gtk3 glib2 pango cairo gdk-pixbuf2 harfbuzz freetype fontconfig fribidi
  at-spi2-core pixman graphite2 libpng libjpeg-turbo libtiff libwebp zlib
  bzip2 xz zstd brotli libepoxy libffi libiconv gettext-runtime pcre2
  gcc-libs winpthreads libwinpthread adwaita-icon-theme adwaita-icon-theme-legacy
  hicolor-icon-theme gsettings-desktop-schemas libdatrie libthai lerc
  libdeflate jbigkit expat librsvg libxml2
)
for pkg in "${LICENSE_PKGS[@]}"; do
  if [ -d "${PREFIX}/share/licenses/${pkg}" ]; then
    cp -r "${PREFIX}/share/licenses/${pkg}" "${STAGE}/THIRD_PARTY_LICENSES/"
  fi
done

cat > "${STAGE}/THIRD_PARTY_NOTICES.md" <<'EOF'
# Third-Party Notices

The Quine-McCluskey Minimizer source code is licensed under the MIT License (see `LICENSE`).

This Windows portable bundle dynamically links against third-party runtime libraries
(GTK 3, GLib, Pango, Cairo, GDK-Pixbuf, HarfBuzz, FreeType, MinGW-w64 runtime, and their
dependencies) redistributed unmodified from MSYS2. License texts for the bundled packages
are included under `THIRD_PARTY_LICENSES/`.

Corresponding source code for LGPL/GPL-licensed libraries is available from:
- MSYS2 package recipes and sources: https://packages.msys2.org/
- GTK & GNOME sources: https://download.gnome.org/sources/
- MinGW-w64 & GCC runtime: https://www.mingw-w64.org/ and https://gcc.gnu.org/
EOF

echo "==> Creating archive ${ZIP_PATH}..."
if command -v python3 >/dev/null 2>&1; then
  python3 - "${STAGE}" "${ZIP_PATH}" <<'PY'
import os, sys, zipfile
stage, out_zip = sys.argv[1], sys.argv[2]
root = os.path.dirname(os.path.abspath(stage))
with zipfile.ZipFile(out_zip, "w", compression=zipfile.ZIP_DEFLATED) as zf:
    for dirpath, _, filenames in os.walk(stage):
        for fn in filenames:
            full = os.path.join(dirpath, fn)
            zf.write(full, os.path.relpath(full, root))
PY
elif command -v zip >/dev/null 2>&1; then
  (cd dist && zip -rq "${PKG_NAME}.zip" "${PKG_NAME}")
else
  powershell.exe -NoProfile -Command "Compress-Archive -Path '${STAGE}' -DestinationPath '${ZIP_PATH}' -Force"
fi

echo "==> Done: ${ZIP_PATH}"
