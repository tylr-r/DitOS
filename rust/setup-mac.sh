#!/bin/sh
# Run from the repository root on Apple Silicon. Keep every dependency under build/.
set -eu
test "$(uname -sm)" = "Darwin arm64" || { echo "Requires an Apple Silicon Mac" >&2; exit 1; }
test -f src/module/modules.def || { echo "Run from the repository root" >&2; exit 1; }
tools=build/rust-tools
mkdir -p "$tools"

fetch_tool() {
    name=$1 version=$2 sha=$3
    file="$name-$version-macos-arm64.tar.xz"
    if ! test -f "$tools/$file"; then
        curl -fsSL "https://github.com/jvitkauskas/$name/releases/download/pi32v2-$version/$file" -o "$tools/$file.part"
        mv "$tools/$file.part" "$tools/$file"
    fi
    echo "$sha  $tools/$file" | shasum -a 256 -c -
    mkdir -p "$tools/$name"
    tar -xf "$tools/$file" -C "$tools/$name" --strip-components=1
}

checkout() {
    path="$tools/$1"
    if ! test -d "$path/.git"; then
        git init -q "$path"
        git -C "$path" remote add origin "https://github.com/$2.git"
        if test -n "${4:-}"; then
            git -C "$path" sparse-checkout set "$4"
        fi
        git -C "$path" fetch --depth 1 --filter=blob:none origin "$3"
        git -C "$path" checkout -q --detach "$3"
    fi
    test "$(git -C "$path" rev-parse HEAD)" = "$3" || { echo "Unexpected revision in $path" >&2; exit 1; }
}

fetch_tool pi32v2-llvm 23.1.6-2 15fec313f90cfe15d8eb5e897059e2c679c844393c579f8b65b34567f4c2f513
fetch_tool pi32v2-rust 1.100.0-1 ac246b944ce75a33f39a21496320115c6c43fd0525573ef8a09756b826acb187
checkout pi32v2-isa jvitkauskas/pi32v2-isa 2343083761272063f22a7cd1eb390d0f1c708ead
checkout jieli Jieli-Tech/fw-AC63_BT_SDK fdc018de81629e21e594d677cf05f87d288be0f0 cpu/br23/liba
sh tools/sdk/fm_libs.sh "$tools/jieli"
