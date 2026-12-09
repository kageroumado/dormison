#!/bin/bash
# Assemble a Sevoflurane engine directory from a wine `make install-lib` staging tree,
# in the layout the live engine uses. Everything that is not wine itself — the ~95
# dependency dylibs, the DXMT and DXVK bundles, gecko/mono, the dock shim — is copied from
# the live engine, which stays read-only. D3DMetal is not: the app places the user's own
# copy of Apple's toolkit into each engine it runs.
#
# usage: package-engine.sh <version> [--allow-dirty] [--deps <tarball>] [--output <dir>]
#        e.g. package-engine.sh dormison-b1
#
# --deps takes those payloads from an engine-deps tarball (pack-engine-deps.sh)
# in place of a live engine, so the engine comes from this repository, the
# build tree and that one file. The tarball's sha256 must be the one in its
# name; it is expanded once beside itself and every file in it is checked
# against its manifest. --output assembles the engine as <dir>/<version>
# where the default is the app's Engines folder.
#
# Before anything is copied, the tree is checked by content (engine-gates.sh):
# the Swift archive carries the build id its sources give now and the staged
# winemac.so carries the same one; wineserver and ntdll.so carry the same
# server protocol version and it is the one the source defines; and the tree
# has no uncommitted change, unless --allow-dirty says to package one anyway.
# `engine-manifest.json` beside `engine-info.json` lists every file in the
# engine with its sha256 and where it came from.
#
# The wine build tree lives outside the repository (DORMISON_BUILD), and
# the live engine is the one the app has installed (SEVO_LIVE_ENGINE names
# another): build-macos/README.md.
set -euo pipefail

VERSION="${1:?usage: package-engine.sh <version> [--allow-dirty] [--deps <tarball>] [--output <dir>]}"
shift
ALLOW_DIRTY=0
DEPS=""
OUTPUT=""
while [ $# -gt 0 ]; do
    case "$1" in
        --allow-dirty) ALLOW_DIRTY=1; shift ;;
        --deps) DEPS="${2:?--deps takes an engine-deps tarball}"; shift 2 ;;
        --output) OUTPUT="${2:?--output takes a directory}"; shift 2 ;;
        *) echo "unknown option $1"; exit 2 ;;
    esac
done

HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(dirname "$HERE")"
ROOT="${DORMISON_BUILD:-$HOME/dormison-build}"
STAGE="$ROOT/stage"
ENGINES="$HOME/Library/Application Support/Sevoflurane/Engines"
OUT="${OUTPUT:-$ENGINES}/$VERSION"

MIN="$(cat "$HERE/macos-min")"
# shellcheck source=engine-gates.sh
. "$HERE/engine-gates.sh"

[ -d "$STAGE/bin" ] || { echo "no staging tree at $STAGE"; exit 1; }
[ -e "$OUT" ] && { echo "$OUT already exists — refusing to overwrite"; exit 1; }

# --- where the payloads a wine build does not produce come from: the deps
# tarball, expanded and checked file by file, or a live engine, the newest
# installed Dormison unless SEVO_LIVE_ENGINE names another. PAYLOADS is the
# origin the manifest gives them. ---
if [ -n "$DEPS" ]; then
    [ -f "$DEPS" ] || { echo "no deps tarball at $DEPS"; exit 1; }
    DEPS_SHA256="$(shasum -a 256 "$DEPS" | cut -d' ' -f1)"
    case "$(basename "$DEPS")" in
        engine-deps-"$(printf '%s' "$DEPS_SHA256" | cut -c1-16)".tar.xz) ;;
        *) echo "$DEPS is not the file its name says: its sha256 is $DEPS_SHA256"; exit 1 ;;
    esac
    DEPS_DIR="${DEPS%.tar.xz}"
    if [ ! -f "$DEPS_DIR/engine-deps/engine-deps.json" ]; then
        echo "==> expanding $(basename "$DEPS")"
        mkdir -p "$DEPS_DIR"
        tar -xJf "$DEPS" -C "$DEPS_DIR"
    fi
    gate_deps_tree "$DEPS_DIR/engine-deps" || exit 1
    LIVE="$DEPS_DIR/engine-deps"
    PAYLOADS=deps-tarball
else
    LIVE="${SEVO_LIVE_ENGINE:-$ENGINES/$(ls "$ENGINES" 2>/dev/null | grep -E '^dormison-[rb][0-9]+$' | sort -t- -k2.2 -n | tail -1)}"
    [ -n "$LIVE" ] && [ -d "$LIVE" ] || { echo "no live engine under $ENGINES (SEVO_LIVE_ENGINE names one, --deps a tarball in its place)"; exit 1; }
    DEPS_SHA256=""
    PAYLOADS=donor
fi

# --- the source: committed, or said to be dirty ---
gate_clean_tree "$REPO" "$ALLOW_DIRTY" || exit 1
DIRTY=false
[ -z "$(git -C "$REPO" status --porcelain --untracked-files=no)" ] || DIRTY=true

# --- the driver's Swift half is linked into winemac.so, so it is built before
# `make`, not here. The archive, its sources and the staged driver carry one
# build id, or the tree is a forgotten rebuild. ---
SWIFT_DIR="$REPO/dlls/winemac.drv/swift"
SWIFT_A="$SWIFT_DIR/libwinemacswift.a"
[ -f "$SWIFT_A" ] || {
    echo "missing $SWIFT_A — run 'make -C $SWIFT_DIR', then rebuild wine"
    exit 1
}
SWIFT_ID="$(make -s -C "$SWIFT_DIR" build-id | cut -d= -f2)"
gate_swift_build_id "$SWIFT_A" "$STAGE/lib/wine/x86_64-unix/winemac.so" "$SWIFT_ID" || exit 1

# --- the server, native when build-native-server.sh has built it: it runs no
# guest code, so it is the one process that need not be translated. Whichever
# it is, it and ntdll.so speak the protocol the source defines. ---
NATIVE_SERVER="$ROOT/server-native/build/server/wineserver"
if [ -f "$NATIVE_SERVER" ]; then
    SERVER="$NATIVE_SERVER"
    SERVER_ARCH=arm64
else
    SERVER="$STAGE/bin/wineserver"
    SERVER_ARCH=x86_64
fi
gate_server_pairing "$SERVER" "$STAGE/lib/wine/x86_64-unix/ntdll.so" "$REPO/include/wine/server_protocol.h" || exit 1
PROTOCOL="$(stamp_of "$SERVER" sevo:server-protocol)"

# --- where each file came from, recorded as it lands: build (stage/),
# native-server, donor (the live engine) or deps-tarball, deps, gstreamer,
# source (built here from build-macos/), packaging (written by this script). ---
ORIGINS="$(mktemp -t engine-origins)"
trap 'rm -f "$ORIGINS"' EXIT
record() {
    local origin="$1" path
    shift
    for path in "$@"; do
        [ -e "$path" ] || [ -L "$path" ] || continue
        find "$path" \( -type f -o -type l \) -print | sed "s|^$OUT/||; s|^|$origin	|" >> "$ORIGINS"
    done
}

echo "==> assembling $OUT"
mkdir -p "$OUT/wine/lib/wine" "$OUT/wine/share"

# --- wine proper, from our build ---
cp -R "$STAGE/bin" "$OUT/wine/bin"

for a in x86_64-unix x86_64-windows i386-windows; do
    [ -d "$STAGE/lib/wine/$a" ] && cp -R "$STAGE/lib/wine/$a" "$OUT/wine/lib/wine/$a"
done
cp -R "$STAGE/share/wine" "$OUT/wine/share/wine"
record build "$OUT/wine/bin" "$OUT/wine/lib/wine" "$OUT/wine/share/wine"

# --- the IPA fonts, beside wine's own: win32u scans share/wine/fonts at every
# boot, and the Replacements wine.inf writes point the Japanese family names
# at IPAGothic and IPAPGothic. The license rides with the faces it covers. ---
echo "==> IPA fonts"
"$HERE/fetch-fonts.sh" | sed 's/^/    /'
for f in ipag.ttf ipagp.ttf IPA_Font_License_Agreement_v1.0.txt; do
    cp "$ROOT/deps/fonts/IPAfont00303/$f" "$OUT/wine/share/wine/fonts/$f"
    record deps "$OUT/wine/share/wine/fonts/$f"
done

# --- strip the PE builds: install-lib leaves full debug info, 1.3 GB of it.
# strip stamps each file it rewrites with a link time, and so does every
# mingw link below; SOURCE_DATE_EPOCH makes that the commit's time, so one
# tree packages to the same bytes on every run. ---
SOURCE_DATE_EPOCH="$(git -C "$REPO" log -1 --format=%ct)"
export SOURCE_DATE_EPOCH
echo "==> stripping PE modules"
for f in "$OUT"/wine/lib/wine/x86_64-windows/*.dll "$OUT"/wine/lib/wine/x86_64-windows/*.exe; do
    [ -f "$f" ] && x86_64-w64-mingw32-strip --strip-all "$f" 2>/dev/null
done
for f in "$OUT"/wine/lib/wine/i386-windows/*.dll "$OUT"/wine/lib/wine/i386-windows/*.exe; do
    [ -f "$f" ] && i686-w64-mingw32-strip --strip-all "$f" 2>/dev/null
done

# --- dependency dylibs, from the live engine or the deps tarball (built by MacPorts, not rebuilt here) ---
find "$LIVE/wine/lib" -maxdepth 1 -name '*.dylib' -exec cp -a {} "$OUT/wine/lib/" \;
record "$PAYLOADS" "$OUT"/wine/lib/*.dylib
# lib/external is where the app places the user's own D3DMetal (Apple's Game Porting
# Toolkit, which may not be redistributed): the engine ships the folder empty.
mkdir -p "$OUT/wine/lib/external"

# --- the server as one universal binary: the native arm64 server, which runs
# untranslated on Apple silicon, and the x86_64 server the wine build made,
# which an Intel Mac runs natively. The kernel picks the slice, so nothing in
# the engine or the app chooses; libinotify beside it is universal already,
# and winebus.so shares it. ---
if [ "$SERVER_ARCH" = arm64 ]; then
    echo "==> universal wineserver: native arm64 + the build's x86_64"
    # The build's server carries the @loader_path/../lib rpath from its link;
    # the native one is given it before the two are joined, because the rpath
    # pass below reads a fat file's load commands as one list and would take
    # the x86_64 slice's rpath for both.
    cp "$NATIVE_SERVER" "$OUT/wine/bin/wineserver.arm64"
    install_name_tool -add_rpath "@loader_path/../lib" "$OUT/wine/bin/wineserver.arm64"
    lipo -create "$OUT/wine/bin/wineserver.arm64" "$STAGE/bin/wineserver" -output "$OUT/wine/bin/wineserver"
    rm -f "$OUT/wine/bin/wineserver.arm64"
    cp "$ROOT/server-native/deps/lib/libinotify.0.dylib" "$OUT/wine/lib/libinotify.0.dylib"
    install_name_tool -id "@rpath/libinotify.0.dylib" "$OUT/wine/lib/libinotify.0.dylib"
    otool -L "$OUT/wine/bin/wineserver" | awk '/libinotify/ {print $1}' | sort -u | while read -r dep; do
        install_name_tool -change "$dep" "@rpath/libinotify.0.dylib" "$OUT/wine/bin/wineserver"
    done
    lipo -info "$OUT/wine/bin/wineserver" | sed 's/^/    /'
    lipo -info "$OUT/wine/lib/libinotify.0.dylib" | sed 's/^/    /'
    record native-server "$OUT/wine/bin/wineserver" "$OUT/wine/lib/libinotify.0.dylib"
    SERVER_ARCH="arm64 x86_64"
fi

# --- every library configure recorded by name: this build dlopens exactly that
# file (win32u opens SONAME_LIBVULKAN, for one), so a name the live engine
# lacks comes from deps/, which is what configure resolved it against. ---
echo "==> checking the sonames configure recorded"
sed -n 's/^#define SONAME_LIB[A-Z0-9_]* "\(.*\)"/\1/p' "$ROOT/build/include/config.h" | while read -r name; do
    [ -e "$OUT/wine/lib/$name" ] && continue
    src="$ROOT/deps/lib/$name"
    if [ ! -f "$src" ]; then
        echo "    $name: in neither the live engine nor deps; the module that opens it will run without it"
        continue
    fi
    echo "    $name: from deps"
    cp "$src" "$OUT/wine/lib/$name"
    install_name_tool -id "@rpath/$name" "$OUT/wine/lib/$name"
    otool -L "$OUT/wine/lib/$name" | tail -n +2 | awk '{print $1}' | while read -r dep; do
        case "$dep" in
            "$ROOT"/deps/lib/*) install_name_tool -change "$dep" "@rpath/$(basename "$dep")" "$OUT/wine/lib/$name" ;;
        esac
    done
    codesign --force --sign - --timestamp=none "$OUT/wine/lib/$name"
    record deps "$OUT/wine/lib/$name"
done

# --- gecko and mono, which a wine build does not produce ---
for d in gecko mono; do
    [ -d "$LIVE/wine/share/wine/$d" ] && cp -R "$LIVE/wine/share/wine/$d" "$OUT/wine/share/wine/$d"
    record "$PAYLOADS" "$OUT/wine/share/wine/$d"
done

# --- GStreamer, which Media Foundation reaches through winegstreamer.
# The plugins named here are the ones a game's video and audio go through;
# everything else they link is found by walking their load commands, so a
# version that splits a library differently still packages completely.
# Upstream ships universal binaries and the engine runs x86_64, so each file
# is thinned on the way in. Install names are already @rpath-relative and the
# plugins carry an @loader_path/.. rpath, which is why libraries land flat in
# wine/lib and plugins one directory below it: nothing needs rewriting.
# mpegpsdemux reads MPEG-1 and MPEG-2 program streams (.mpg, .vob), the
# movies of DirectShow-era visual novels; the parsers and decoders behind it
# (mpegvideoparse, mpegaudioparse, mpg123, avdec_mpeg2video) are here for
# other files already. ---
GST="$ROOT/gstreamer"
if [ -d "$GST/lib/gstreamer-1.0" ]; then
    echo "==> GStreamer plugins and libraries"
    GST_PLUGINS="coreelements typefindfunctions audioconvert audioresample \
videoconvertscale videofilter app playback isomp4 audioparsers videoparsersbad \
wavparse id3demux avi matroska vpx opus vorbis ogg flac mpg123 theora asf \
mpegpsdemux applemedia deinterlace libav"
    queue=""
    for p in $GST_PLUGINS; do
        f="$GST/lib/gstreamer-1.0/libgst$p.dylib"
        [ -f "$f" ] || { echo "    missing plugin $p"; exit 1; }
        queue="$queue $f"
    done
    seen=""
    while [ -n "$queue" ]; do
        next=""
        for f in $queue; do
            base="$(basename "$f")"
            case " $seen " in *" $base "*) continue ;; esac
            seen="$seen $base"
            # A name the engine already carries stays the engine's: libz, libbz2,
            # libintl and libMoltenVK are shared with wine itself, and a second
            # copy under the same install name would be the one some modules got.
            case "$f" in
                */gstreamer-1.0/*) dest="$OUT/wine/lib/gstreamer-1.0" ;;
                *) dest="$OUT/wine/lib" ;;
            esac
            mkdir -p "$dest"
            if [ -e "$OUT/wine/lib/$base" ] && [ "$dest" = "$OUT/wine/lib" ]; then
                echo "    $base: the engine's own copy is kept"
            else
                lipo "$f" -thin x86_64 -output "$dest/$base" 2>/dev/null || cp "$f" "$dest/$base"
                codesign --force --sign - --timestamp=none "$dest/$base" 2>/dev/null || true
                record gstreamer "$dest/$base"
            fi
            for dep in $(otool -L "$f" | tail -n +2 | awk '{print $1}' | sed -n 's|^@rpath/||p'); do
                case " $seen " in *" $dep "*) continue ;; esac
                [ -f "$GST/lib/$dep" ] && next="$next $GST/lib/$dep"
            done
        done
        queue="$next"
    done
    FEATURES='"env-files", "discord-bridge", "media", "fps-unlock", "steam-play-macos"'
else
    echo "warning: no GStreamer at $GST — run build-macos/fetch-gstreamer.sh; video stays silent and black"
    FEATURES='"env-files", "discord-bridge", "fps-unlock", "steam-play-macos"'
fi

# --- pieces DXMT contributes that a wine build does not produce ---
# winemetal.so is the unix half of DXMT's Metal backend; the ICD manifest points
# the Vulkan loader at libMoltenVK. No renderer DLL goes into the module trees
# here: the app stages the picked renderer's over wine's own at every boot
# (EngineRenderers.stage), DXMT's winemetal, nvapi64 and nvngx from dxmt/ and
# D3DMetal's from the user's own toolkit, with nvapi and nvngx beside them
# under the names they export. Never copy nvapi64.dll, nvngx.dll or
# nvngx-on-metalfx.dll from a live engine's x86_64-windows: in an engine that
# has run D3DMetal they are Apple's.
cp -R "$LIVE/wine/lib/wine/x86_64-unix/vulkan" "$OUT/wine/lib/wine/x86_64-unix/vulkan"
cp "$LIVE/wine/lib/wine/x86_64-unix/winemetal.so" "$OUT/wine/lib/wine/x86_64-unix/"
record "$PAYLOADS" "$OUT/wine/lib/wine/x86_64-unix/vulkan" "$OUT/wine/lib/wine/x86_64-unix/winemetal.so"

# --- D3DMetal's unix-side shims: symlinks into ../../external/libd3dshared.dylib ---
for so in atidxx64 d3d10 d3d11 d3d12 dxgi nvapi64 nvngx-on-metalfx; do
    ln -sf ../../external/libd3dshared.dylib "$OUT/wine/lib/wine/x86_64-unix/$so.so"
    record packaging "$OUT/wine/lib/wine/x86_64-unix/$so.so"
done

# --- renderer bundles, verbatim ---
for d in dxmt dxvk; do
    [ -d "$LIVE/$d" ] && cp -R "$LIVE/$d" "$OUT/$d"
    record "$PAYLOADS" "$OUT/$d"
done

# --- DXMT's 32-bit half, in a subdirectory of the same payload dir. A 32-bit
# game's d3d11 is a separate PE from the 64-bit one and has to be swapped in
# its own tree; these reach Metal through wow64 unix calls into the very same
# 64-bit winemetal.so, so there is no 32-bit unix half to ship. The x86_64 set
# stays flat at the top of dxmt/, which is where the app reads it from.
# The release tarball carries both: dxmt-v<n>-builtin.tar.gz has i386-windows
# beside x86_64-windows. ---
DXMT32=""
DXMT32_ORIGIN=deps
for d in "$ROOT"/deps-raw/dxmt/*/i386-windows; do
    [ -d "$d" ] && DXMT32="$d"
done
if [ -z "$DXMT32" ] && [ -d "$LIVE/dxmt/i386-windows" ]; then
    DXMT32="$LIVE/dxmt/i386-windows"
    DXMT32_ORIGIN="$PAYLOADS"
fi
if [ -n "$DXMT32" ]; then
    echo "==> 32-bit DXMT from $DXMT32"
    mkdir -p "$OUT/dxmt/i386-windows"
    cp "$DXMT32"/*.dll "$OUT/dxmt/i386-windows/"
    record "$DXMT32_ORIGIN" "$OUT/dxmt/i386-windows"
else
    echo "warning: no 32-bit DXMT payload — 32-bit D3D11 goes through wined3d"
fi

# --- the dock shim, from this repository's source: it is the engine's face.
# Its install name is its file name: the linker's default is the path it is
# written to, the packager's own folder. ---
echo "==> building the dock shim"
clang -arch arm64 -arch x86_64 -mmacosx-version-min="$MIN" -O2 -Wall -dynamiclib -framework ApplicationServices -framework Security \
    -install_name @rpath/libsevodockshim.dylib -o "$OUT/libsevodockshim.dylib" "$HERE/dock-shim/sevo_dock_shim.c"
codesign -s - -f "$OUT/libsevodockshim.dylib"
record source "$OUT/libsevodockshim.dylib"

# --- the supervisor every native macOS game runs under (dock-shim/sevo_native_supervisor.c) ---
clang -arch arm64 -arch x86_64 -mmacosx-version-min="$MIN" -O2 -Wall -o "$OUT/sevo-native-supervisor" "$HERE/dock-shim/sevo_native_supervisor.c"
codesign -s - -f "$OUT/sevo-native-supervisor"
record source "$OUT/sevo-native-supervisor"

# --- the Steamworks stub a natively run game talks to, both bitnesses (steam-stub/README.md) ---
make -s -C "$HERE/steam-stub"
cp "$HERE/steam-stub/sevo-steamstub.exe" "$HERE/steam-stub/sevo-steamstub32.exe" "$OUT/"
record source "$OUT/sevo-steamstub.exe" "$OUT/sevo-steamstub32.exe"

# --- the Steam bridge a native macOS game's Steamworks goes through
# (steam-bridge/DESIGN.md): generated from the SDK headers fetch-sdk.sh assembles
# from a pinned Proton commit, built into the bridge's own build directory. ---
echo "==> building the steam bridge"
BRIDGE="$ROOT/steam-bridge"
make -s -C "$HERE/steam-bridge" sdk venv generate | sed 's/^/    /'
make -s -j8 -C "$HERE/steam-bridge" mac win ipc native | sed 's/^/    /'
mkdir -p "$OUT/steam-bridge"
cp "$BRIDGE/out/steamclient.dylib" "$BRIDGE/out/libsevosteamipc.dylib" "$OUT/steam-bridge/"
cp "$BRIDGE/out/sevo-steambridge.exe" "$BRIDGE/out/sevo-native.exe" "$BRIDGE/out/sevo-native32.exe" "$OUT/"
cp "$BRIDGE/generated/REPORT.md" "$OUT/steam-bridge/REPORT.md"
record source "$OUT/steam-bridge" "$OUT/sevo-steambridge.exe" "$OUT/sevo-native.exe" "$OUT/sevo-native32.exe"

# --- the Discord relay a game in the bottle reaches the Mac client through ---
make -s -C "$HERE/discord-bridge"
cp "$HERE/discord-bridge/sevo-discord-bridge.exe" "$OUT/"
record source "$OUT/sevo-discord-bridge.exe"

# --- Genshin's frame-rate cap raised from beside the game (fps-unlock/README.md) ---
make -s -C "$HERE/fps-unlock"
cp "$HERE/fps-unlock/sevo-fpsunlock.exe" "$HERE/fps-unlock/sevo-fpsunlock-stub.dll" "$OUT/"
record source "$OUT/sevo-fpsunlock.exe" "$OUT/sevo-fpsunlock-stub.dll"

# --- make our binaries resolve the bundled dylibs through @rpath ---
echo "==> rewriting install names to @rpath"
fix_rpath() {
    local f="$1" rel="$2"
    otool -L "$f" 2>/dev/null | tail -n +2 | awk '{print $1}' | \
    while read -r dep; do
        case "$dep" in
            "$ROOT"/deps/lib/*|/usr/local/*|/opt/homebrew/*)
                install_name_tool -change "$dep" "@rpath/$(basename "$dep")" "$f" 2>/dev/null ;;
        esac
    done
    otool -l "$f" | grep -q "$rel" || install_name_tool -add_rpath "$rel" "$f" 2>/dev/null || true
}
for f in "$OUT"/wine/bin/*; do [ -f "$f" ] && fix_rpath "$f" "@loader_path/../lib"; done
for f in "$OUT"/wine/lib/wine/x86_64-unix/*.so; do [ -f "$f" ] && ! [ -L "$f" ] && fix_rpath "$f" "@loader_path/../../"; done

echo "==> re-signing (install_name_tool invalidates ad-hoc signatures)"
find "$OUT/wine/bin" "$OUT/wine/lib/wine/x86_64-unix" -type f ! -type l \
    -exec codesign --force --sign - --timestamp=none {} \; 2>/dev/null || true

HEAD_COMMIT="$(git -C "$REPO" rev-parse HEAD)"
cat > "$OUT/engine-info.json" <<EOF
{
  "version": "$VERSION",
  "repository": "https://github.com/kageroumado/dormison",
  "commit": "$HEAD_COMMIT",
  "wine": "11.16 + wine-staging 11.16",
  "dxmt": "https://github.com/3Shain/dxmt/releases/download/v0.80/dxmt-v0.80-builtin.tar.gz",
  "dxvk": "https://github.com/Gcenx/DXVK-macOS/releases/download/v1.10.3-20230507-repack/dxvk-macOS-async-v1.10.3-20230507-repack-builtin.tar.gz",
  "d3dmetal": "Apple Game Porting Toolkit payloads installed by the app under d3dmetal/",
  "sync": "msync (WINEMSYNC=1)",
  "server": "$SERVER_ARCH",
  "renderers": ["auto", "dxmt", "dxvk", "d3dmetal", "wined3d"],
  "features": [$FEATURES]
}
EOF
record packaging "$OUT/engine-info.json"

# --- every Mach-O runs on the engine's floor, whatever built it: ours, the
# donor's dylibs, GStreamer's. ---
echo "==> checking every binary against the macOS $MIN floor"
gate_macos_floor "$OUT" "$MIN" || { echo "$OUT is incomplete: trash it, fix the build, package again"; exit 1; }

# --- nothing of Apple's Game Porting Toolkit, which a live engine the app has
# run carries and which may not be redistributed. ---
echo "==> checking that no file is Apple's toolkit"
gate_no_apple_toolkit "$OUT" || { echo "$OUT is incomplete: trash it, fix the donor or the deps tarball, package again"; exit 1; }

# --- the manifest: every file, its sha256 and where it came from, the source
# the build was made from, and the donor or the deps tarball the payloads were
# taken from. ---
echo "==> writing engine-manifest.json"
DONOR_INFO="$LIVE/engine-info.json"
python3 - "$OUT" "$ORIGINS" "$VERSION" "$HEAD_COMMIT" "$(git -C "$REPO" describe --always --dirty --tags 2>/dev/null || echo "$HEAD_COMMIT")" \
    "$DIRTY" "$LIVE" "$DONOR_INFO" "$SERVER_ARCH" "$PROTOCOL" "$SWIFT_ID" "$(basename "${DEPS:-}")" "$DEPS_SHA256" <<'PY'
import datetime, hashlib, json, os, sys

out, origins_path, version, head, describe, dirty, donor, donor_info, server_arch, protocol, swift_id, deps, deps_sha256 = sys.argv[1:14]

origins = {}
with open(origins_path) as f:
    for line in f:
        line = line.rstrip("\n")
        if not line:
            continue
        origin, path = line.split("\t", 1)
        origins.setdefault(path, origin)

components = []
for root, dirs, files in os.walk(out):
    dirs.sort()
    for name in sorted(files):
        full = os.path.join(root, name)
        rel = os.path.relpath(full, out)
        if rel == "engine-manifest.json":
            continue
        entry = {"path": rel, "from": origins.get(rel, "unrecorded")}
        if os.path.islink(full):
            entry["link"] = os.readlink(full)
        else:
            h = hashlib.sha256()
            with open(full, "rb") as f:
                for chunk in iter(lambda: f.read(1 << 20), b""):
                    h.update(chunk)
            entry["sha256"] = h.hexdigest()
        components.append(entry)

unrecorded = [c["path"] for c in components if c["from"] == "unrecorded"]
if unrecorded:
    sys.exit("files with no recorded origin: " + ", ".join(unrecorded))

if deps:
    payloads = {"deps": {"tarball": deps, "sha256": deps_sha256}}
else:
    # By name: its path is the packager's home.
    donor_record = {"name": os.path.basename(donor.rstrip("/"))}
    try:
        with open(donor_info) as f:
            info = json.load(f)
        donor_record["version"] = info.get("version")
        donor_record["commit"] = info.get("commit")
    except (OSError, ValueError):
        donor_record["engine-info"] = "unreadable"
    payloads = {"donor": donor_record}

manifest = {
    "version": version,
    "written": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
    "source": {
        "repository": "https://github.com/kageroumado/dormison",
        "head": head,
        "describe": describe,
        "dirty": dirty == "true",
    },
    **payloads,
    "server": {"arch": server_arch, "protocol": int(protocol)},
    "swift": {"build_id": swift_id},
    "origins": {
        "build": "wine, from this build's install-lib staging tree",
        "native-server": "the arm64 wineserver and its libinotify, from build-native-server.sh",
        "source": "built by package-engine.sh from build-macos/",
        "deps": "the pinned dependency downloads under DORMISON_BUILD/deps and deps-raw",
        "gstreamer": "upstream GStreamer's macOS packages under DORMISON_BUILD/gstreamer, thinned",
        "donor": "copied from the donor engine: the dependency dylibs, gecko, mono, DXMT, DXVK, winemetal and the Vulkan ICD",
        "deps-tarball": "the same payloads, from the engine-deps tarball pack-engine-deps.sh wrote",
        "packaging": "written by package-engine.sh",
    },
    "components": components,
}
with open(os.path.join(out, "engine-manifest.json"), "w") as f:
    json.dump(manifest, f, indent=2)
    f.write("\n")
counts = {}
for c in components:
    counts[c["from"]] = counts.get(c["from"], 0) + 1
print("    " + ", ".join(f"{k}: {v}" for k, v in sorted(counts.items())))
PY

gate_names_nobody "$OUT" || { echo "$OUT is incomplete: trash it and package again"; exit 1; }

echo "==> done: $OUT"
du -sh "$OUT"
