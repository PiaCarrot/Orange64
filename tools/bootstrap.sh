#!/usr/bin/env bash
# Run from WSL or x86-64 Linux. No system install or root privileges needed.
set -euo pipefail
cd "$(dirname "$0")/.."
project="$PWD"
export TMPDIR="${IW64_TMPDIR:-$project/build/qa-temp}"
export TMP="$TMPDIR" TEMP="$TMPDIR"
mkdir -p "$TMPDIR"
test -w "$TMPDIR"
archive="${IW_ARCHIVE:-$(dirname "$project")/IslandWalker64-Archive}"
mkdir -p .sdk
cd .sdk
export N64_INST="$PWD/cross/opt/libdragon"
rdk=69b2092cd429fdd4184dd3c9a7caf8a12a99ec1b
tiny=53a1965050bf95237671896316f90897822b1337
jobs=${JOBS:-8}

# An existing installer in the sibling archive also supports offline rebuilds.
# New downloads stay in the ignored SDK directory.
source_file() {
    local file="$1" saved="$2" url="$3"
    if [[ -s "$saved" ]]; then
        printf '%s\n' "$saved"
    else
        if [[ ! -s "$file" ]]; then
            curl -fLsS --retry 3 -o "$file.partial" "$url" || return
            mv "$file.partial" "$file"
        fi
        printf '%s\n' "$file"
    fi
}
if ! test -x "$N64_INST/bin/mips64-elf-gcc"; then
    compiler=$(source_file toolchain.deb "$archive/.sdk/toolchain.deb" \
        https://github.com/DragonMinded/libdragon/releases/download/toolchain-continuous-prerelease/gcc-toolchain-mips64-amd64.deb)
    echo "fac8e6572493a66468b7d45df41b042f90b1a630ec96aa218bd5fb1f320a0a4d  $compiler" | sha256sum -c -
    dpkg-deb -x "$compiler" cross
fi
if ! test -f rdk/Makefile; then
    package=$(source_file rdk.tgz "$archive/.sdk/rdk.tgz" "https://codeload.github.com/n64brew/realitydevkit/tar.gz/$rdk")
    # The pinned commit and the original preview archive have identical
    # entries under different top-level directory names.
    commit_tar=c917f2f5bf364c73ec19649480d812833f20a66d59dcb4fb1427c76c38b62b85
    preview_tar=5fd6bc2f7e2f6d0438938fdf62b4c4830b3d478375fda7a716e1400fd8f0cf56
    checksum=$(sha256sum < "$package")
    case "${checksum%% *}" in
        "$commit_tar"|"$preview_tar") ;;
        *) echo "Unexpected Reality Dev Kit archive for $rdk" >&2; exit 1 ;;
    esac
    mkdir -p rdk
    tar -xzf "$package" -C rdk --strip-components=1
fi
if ! test -f tiny3d-main/Makefile; then
    package=$(source_file "tiny3d-$tiny.zip" "$archive/tiny3d-main.zip" "https://codeload.github.com/HailToDodongo/tiny3d/zip/$tiny")
    python3 - "$package" "$tiny" <<'PY'
import hashlib, sys, zipfile
from pathlib import Path
# Source ZIPs made from a branch and a pinned commit have different root
# names. Verify the actual build inputs from the supplied revision.
with zipfile.ZipFile(sys.argv[1]) as z:
    files = {}
    for key in z.namelist():
        folder, _, name = key.partition('/')
        if folder not in ('tiny3d-main', 'tiny3d-' + sys.argv[2]) or name.endswith('/'):
            continue
        if name.startswith('src/') or name in ('Makefile','LICENSE','t3d-inst.mk','t3d.mk'):
            files[name] = z.read(key)
digest = hashlib.sha256()
for name, data in sorted(files.items()):
    digest.update(name.encode()+b'\0'+hashlib.sha256(data).digest())
if digest.hexdigest() != 'd1eacc184c717d970066680e89a59617f4f915935880a256f6e5f1ff8746e758':
    raise SystemExit("Unexpected Tiny3D source revision")
for name in sorted(files, key=lambda n: n=='Makefile'):
    path = Path('tiny3d-main') / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(files[name])
PY
fi
make -C rdk -j"$jobs" install-mk
# Inlined SDK headers in the libraries also contribute line numbers to
# the ROM. Map those include paths before compiling the two libraries.
sdk_map="-ffile-prefix-map=$N64_INST=libdragon"
export CFLAGS="${CFLAGS:-} $sdk_map" CXXFLAGS="${CXXFLAGS:-} $sdk_map"
make -C rdk -j"$jobs" libdragon tools
make -C rdk -j"$jobs" install tools-install
make -C tiny3d-main -j"$jobs"
