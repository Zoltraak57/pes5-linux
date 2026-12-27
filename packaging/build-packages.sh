#!/usr/bin/env bash
# Builds the PES5 AppImage and .deb packages. The packages contain the game
# executable and its libraries, but never the game ISO or recompiled source.
#
# Run ./build.sh first so out/build/pes5 exists, then: ./packaging/build-packages.sh
set -euo pipefail

pack_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo=$(CDPATH= cd -- "$pack_dir/.." && pwd)
version="${VERSION:-1.0.0}"
bin="${repo}/out/build/pes5"
dist="${repo}/dist"

if [ ! -x "$bin" ]; then
    echo "PES5: ${bin} does not exist. Build the game first: ./build.sh" >&2
    exit 1
fi
for tool in ldd dpkg-deb; do
    command -v "$tool" >/dev/null 2>&1 || { echo "PES5: missing $tool" >&2; exit 1; }
done
command -v appimagetool >/dev/null 2>&1 || { echo "PES5: missing appimagetool" >&2; exit 1; }

work=$(mktemp -d "${TMPDIR:-/tmp}/pes5-packages.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
mkdir -p "$dist"

# Copy the libraries the binary needs, except the system C/C++ runtime and
# Vulkan loader/driver, which must come from the host.
copy_libs() {
    local libdir="$1" name arrow path rest
    mkdir -p "$libdir"
    while read -r name arrow path rest; do
        [ "$arrow" = "=>" ] || continue
        case "$name" in
            libc.so.*|libm.so.*|libstdc++.so.*|libgcc_s.so.*|libvulkan.so.*|ld-linux*|linux-vdso*|/*) continue ;;
        esac
        [ -f "$path" ] || continue
        install -m 644 -- "$path" "${libdir}/${name}"
    done < <(ldd "$bin")
}

# Shared payload, used by both formats.
stage_payload() {
    local prefix="$1" libdir="$2"
    install -D -m 755 -- "$bin" "${prefix}/lib/pes5/pes5"
    install -D -m 755 -- "$pack_dir/launcher.sh" "${prefix}/bin/pes5"
    install -D -m 644 -- "$pack_dir/pes5.desktop" "${prefix}/share/applications/pes5.desktop"
    install -D -m 644 -- "$pack_dir/pes5.png" "${prefix}/share/icons/hicolor/256x256/apps/pes5.png"
    copy_libs "${libdir}"
}

# ------------------------------------------------------------------- AppImage
appdir="${work}/PES5.AppDir"
mkdir -p "$appdir"
stage_payload "${appdir}/usr" "${appdir}/usr/lib/pes5/lib"
cat > "${appdir}/AppRun" <<'EOF'
#!/bin/sh
APPDIR="${APPDIR:-$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)}"
export APPDIR
exec "$APPDIR/usr/bin/pes5" "$@"
EOF
chmod 755 "${appdir}/AppRun"
cp -- "$pack_dir/pes5.desktop" "${appdir}/pes5.desktop"
cp -- "$pack_dir/pes5.png" "${appdir}/pes5.png"
ln -s pes5.png "${appdir}/.DirIcon"

appimage="${dist}/PES5-${version}-x86_64.AppImage"
echo "[1/2] ${appimage}"
ARCH=x86_64 appimagetool --no-appstream "$appdir" "$appimage"

# ------------------------------------------------------------------------ .deb
debroot="${work}/debroot"
mkdir -p "$debroot/DEBIAN"
stage_payload "${debroot}/usr" "${debroot}/usr/lib/pes5/lib"
if [ -f "${repo}/README.md" ]; then
    install -D -m 644 -- "${repo}/README.md" "${debroot}/usr/share/doc/pes5/README.md"
fi
install -D -m 644 -- "${pack_dir}/README.md" "${debroot}/usr/share/doc/pes5/PACKAGING.md"
installed_size=$(du -sk "$debroot/usr" | cut -f1)
cat > "${debroot}/DEBIAN/control" <<EOF
Package: pes5
Version: ${version}
Section: games
Priority: optional
Architecture: amd64
Maintainer: Zoltraak57 <Zoltraak57@users.noreply.github.com>
Homepage: https://github.com/Zoltraak57/pes5-linux
Installed-Size: ${installed_size}
Depends: libc6 (>= 2.43), libstdc++6 (>= 13), libgcc-s1, libvulkan1
Recommends: zenity | kdialog
Description: Pro Evolution Soccer 5 (original Xbox) for Linux x86-64
 Statically recompiled original Xbox release of Pro Evolution Soccer 5,
 running natively on Linux x86-64. The game disc image (.iso) is not
 included: the launcher finds it or asks for its location on first run.
EOF
cat > "${debroot}/DEBIAN/postinst" <<'EOF'
#!/bin/sh
set -e
if [ "$1" = configure ]; then
    command -v update-desktop-database >/dev/null 2>&1 &&
        update-desktop-database -q /usr/share/applications || true
    command -v gtk-update-icon-cache >/dev/null 2>&1 &&
        gtk-update-icon-cache -q -t /usr/share/icons/hicolor || true
fi
exit 0
EOF
cat > "${debroot}/DEBIAN/postrm" <<'EOF'
#!/bin/sh
set -e
if [ "$1" = remove ] || [ "$1" = purge ]; then
    command -v update-desktop-database >/dev/null 2>&1 &&
        update-desktop-database -q /usr/share/applications || true
    command -v gtk-update-icon-cache >/dev/null 2>&1 &&
        gtk-update-icon-cache -q -t /usr/share/icons/hicolor || true
fi
exit 0
EOF
chmod 755 "${debroot}/DEBIAN/postinst" "${debroot}/DEBIAN/postrm"

deb="${dist}/pes5_${version}_amd64.deb"
echo "[2/2] ${deb}"
dpkg-deb --root-owner-group --build "$debroot" "$deb" >/dev/null
chmod 644 "$deb"

echo
echo "Packages built in ${dist}:"
ls -lh -- "$appimage" "$deb"
