#!/usr/bin/env bash
# PES5 launcher for the AppImage and .deb packages.
#
# The packages do not contain the game disc image. This script finds the PES5
# .iso (explicitly, from a saved choice, beside the AppImage, in common folders,
# or with a file picker), links it into a writable user data folder next to the
# game executable, and starts the game from there so settings, logs and saves
# are always writable.
set -euo pipefail

# --------------------------------------------------------------------- paths
self_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ -n "${APPDIR:-}" ] && [ -x "${APPDIR}/usr/lib/pes5/pes5" ]; then
    prefix="${APPDIR}/usr"
elif [ -x "${self_dir}/../lib/pes5/pes5" ]; then
    prefix=$(CDPATH= cd -- "${self_dir}/.." && pwd)
elif [ -x "${self_dir}/usr/lib/pes5/pes5" ]; then
    prefix="${self_dir}/usr"
else
    echo "PES5: game executable not found next to $self_dir" >&2
    exit 1
fi
src_bin="${prefix}/lib/pes5/pes5"
bundled_libdir="${prefix}/lib/pes5/lib"
if [ -d "$bundled_libdir" ]; then
    export LD_LIBRARY_PATH="${bundled_libdir}${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi

home_dir="${HOME:-}"
if [ -z "$home_dir" ]; then
    home_dir=$(getent passwd "$(id -u)" 2>/dev/null | cut -d: -f6 || true)
fi
if [ -z "$home_dir" ]; then
    echo "PES5: cannot determine the home folder (HOME is not set)" >&2
    exit 1
fi
data_dir="${XDG_DATA_HOME:-${home_dir}/.local/share}/pes5"
config_dir="${XDG_CONFIG_HOME:-${home_dir}/.config}/pes5"
config_file="${config_dir}/iso"
assets_dir="${data_dir}/assets"
if ! mkdir -p "$data_dir" "$assets_dir" "$config_dir"; then
    echo "PES5: cannot create $data_dir" >&2
    exit 1
fi

# --------------------------------------------------------------- messages
show_error() {
    local msg="$1"
    echo "PES5: $msg" >&2
    if [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
        if command -v zenity >/dev/null 2>&1; then
            zenity --error --title="PES5" --text="$msg" >/dev/null 2>&1 || true
        elif command -v kdialog >/dev/null 2>&1; then
            kdialog --title "PES5" --error "$msg" >/dev/null 2>&1 || true
        fi
    fi
}

die() {
    show_error "$1"
    exit 1
}

usage() {
    cat <<'EOF'
Usage: pes5 [--iso PATH] [game options]

  --iso PATH   use this PES5 disc image (.iso) and remember it
  PES5_ISO     environment variable with the disc image path (not remembered)
  --help       show this help

Without --iso, PES5 uses the last selected image, an image beside the AppImage,
in the current folder, in standard user folders (Downloads, Documents, Desktop,
ISO, Games) or on removable media. If none is found, a file picker opens.
Settings and saves are kept in ~/.local/share/pes5/.
EOF
}

# ---------------------------------------------------------------- helpers
iso_from_path() {
    local p="$1" found
    if [ -f "$p" ]; then
        realpath -- "$p"
        return 0
    fi
    if [ -d "$p" ]; then
        found=$(find -L "$p" -maxdepth 1 -type f -iname '*.iso' -print -quit 2>/dev/null || true)
        if [ -n "$found" ]; then
            realpath -- "$found"
            return 0
        fi
    fi
    return 1
}

pick_iso() {
    local start_dir="$1" choice=""
    [ -d "$start_dir" ] || start_dir="$home_dir"
    if [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
        if command -v zenity >/dev/null 2>&1; then
            choice=$(zenity --file-selection --title="PES5 - Select the game ISO" \
                --file-filter="Disc image (*.iso) | *.iso *.ISO" \
                --filename="${start_dir%/}/" 2>/dev/null) || return 1
        elif command -v kdialog >/dev/null 2>&1; then
            choice=$(kdialog --getopenfilename "$start_dir" "Disc image (*.iso *.ISO)" \
                --title "PES5 - Select the game ISO" 2>/dev/null) || return 1
        fi
        if [ -n "$choice" ]; then
            printf '%s\n' "$choice"
            return 0
        fi
    fi
    if [ -t 0 ] && [ -t 1 ]; then
        read -r -p "PES5: path to the PES5 ISO: " choice || return 1
        if [ -n "$choice" ]; then
            printf '%s\n' "$choice"
            return 0
        fi
    fi
    return 1
}

# ------------------------------------------------------------- arguments
args=()
explicit_iso=""
from_env=0
i=1
while [ "$i" -le "$#" ]; do
    a="${!i}"
    case "$a" in
        --iso)
            i=$((i + 1))
            [ "$i" -le "$#" ] || die "--iso needs a path"
            explicit_iso="${!i}"
            ;;
        --iso=*)
            explicit_iso="${a#--iso=}"
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            if [ -z "$explicit_iso" ] && [ "${a,,}" = *.iso ] && [ -f "$a" ]; then
                explicit_iso="$a"
            else
                args+=("$a")
            fi
            ;;
    esac
    i=$((i + 1))
done

# ------------------------------------------------------------- find the ISO
iso=""
saved_iso=""
if [ -f "$config_file" ]; then
    IFS= read -r saved_iso < "$config_file" || true
fi

if [ -n "$explicit_iso" ]; then
    iso=$(iso_from_path "$explicit_iso") || die "ISO not found: $explicit_iso"
elif [ -n "${PES5_ISO:-}" ]; then
    from_env=1
    iso=$(iso_from_path "$PES5_ISO") || die "PES5_ISO does not exist: $PES5_ISO"
elif [ -n "$saved_iso" ] && [ -f "$saved_iso" ]; then
    iso=$(realpath -- "$saved_iso")
fi

if [ -z "$iso" ]; then
    declare -a candidates=()
    declare -A seen=()
    add_candidate() {
        local rp
        rp=$(realpath -- "$1" 2>/dev/null) || return 0
        if [ -z "${seen[$rp]:-}" ]; then
            seen[$rp]=1
            candidates+=("$rp")
        fi
    }
    scan_dir() {
        local dir="$1" depth="${2:-1}" f
        [ -d "$dir" ] || return 0
        while IFS= read -r -d '' f; do
            add_candidate "$f"
        done < <(find -L "$dir" -maxdepth "$depth" -type f -iname '*.iso' -print0 2>/dev/null | sort -z)
    }

    # The player's data folder may already contain an ISO (or our previous link).
    scan_dir "$assets_dir" 1
    # Beside an AppImage, where users most often put the ISO.
    if [ -n "${APPIMAGE:-}" ]; then
        appimage_dir=$(dirname -- "$APPIMAGE")
        scan_dir "$appimage_dir" 1
        scan_dir "$appimage_dir/assets" 1
        scan_dir "$appimage_dir/ISO" 1
        scan_dir "$appimage_dir/iso" 1
    fi
    # Working directory and system data folder (deb).
    scan_dir "$PWD" 1
    scan_dir "$PWD/assets" 1
    scan_dir "$PWD/ISO" 1
    scan_dir "$PWD/iso" 1
    scan_dir "${prefix}/share/pes5" 2
    scan_dir "${prefix}/share/pes5/assets" 1
    if [ -n "$home_dir" ]; then
        for d in "$home_dir/Downloads" "$home_dir/Documents" "$home_dir/Desktop" \
                 "$home_dir/ISO" "$home_dir/iso" "$home_dir/Games"; do
            scan_dir "$d" 2
        done
        if command -v xdg-user-dir >/dev/null 2>&1; then
            for key in DOWNLOAD DOCUMENTS DESKTOP; do
                d=$(xdg-user-dir "$key" 2>/dev/null || true)
                [ -n "$d" ] && scan_dir "$d" 2
            done
        fi
    fi
    user_name="${USER:-$(id -un 2>/dev/null || true)}"
    if [ -n "$user_name" ]; then
        for d in "/run/media/${user_name}" "/media/${user_name}"; do
            scan_dir "$d" 3
        done
    fi

    if [ "${#candidates[@]}" -gt 0 ]; then
        # Prefer a file that looks like PES5 when several images are around.
        for c in "${candidates[@]}"; do
            base=$(basename -- "$c" | tr '[:upper:]' '[:lower:]')
            case "$base" in
                *pes*|*pro*evolution*|*winning*eleven*|*we5*|*we9*)
                    iso="$c"
                    break
                    ;;
            esac
        done
        # A single image is unambiguous, whatever its name.
        if [ -z "$iso" ] && [ "${#candidates[@]}" -eq 1 ]; then
            iso="${candidates[0]}"
        fi
        # Several unrelated images: ask only when a desktop dialog is available.
        if [ -z "$iso" ] && [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
            start_dir=$(dirname -- "${candidates[0]}")
            picked=$(pick_iso "$start_dir") || exit 1
            iso=$(iso_from_path "$picked") || die "not an ISO file: $picked"
        fi
        # Headless fallback: first candidate in priority order.
        if [ -z "$iso" ]; then
            iso="${candidates[0]}"
        fi
    fi
fi

if [ -z "$iso" ]; then
    picked=$(pick_iso "$home_dir") || die "No PES5 ISO selected. Put the .iso beside the AppImage, in ~/Downloads or ~/Documents, or run: pes5 --iso /path/to/game.iso"
    iso=$(iso_from_path "$picked") || die "not an ISO file: $picked"
fi

# Resolve once more and remember the choice.
iso=$(realpath -- "$iso")
[ -f "$iso" ] || die "ISO not found: $iso"
if [ "$from_env" -eq 0 ]; then
    tmp_config="${config_file}.tmp.$$"
    printf '%s\n' "$iso" > "$tmp_config"
    mv -f -- "$tmp_config" "$config_file"
fi

# ----------------------------------------------- writable runtime directory
link="${assets_dir}/game.iso"
iso_dir=$(dirname -- "$iso")
assets_real=$(realpath -- "$assets_dir")
if [ "$iso_dir" = "$assets_real" ]; then
    if [ -L "$link" ]; then
        rm -f -- "$link"
    fi
else
    ln -sfn -- "$iso" "$link"
fi

dst_bin="${data_dir}/pes5"
if [ ! -f "$dst_bin" ] || ! cmp -s -- "$src_bin" "$dst_bin"; then
    tmp_bin="${dst_bin}.tmp.$$"
    cp -f -- "$src_bin" "$tmp_bin"
    chmod 755 "$tmp_bin"
    mv -f -- "$tmp_bin" "$dst_bin"
fi

printf 'PES5: ISO %s\n' "$iso"
if [ "${#args[@]}" -gt 0 ]; then
    exec "$dst_bin" "${args[@]}"
else
    exec "$dst_bin"
fi
