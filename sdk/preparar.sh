#!/bin/bash
# Prepares the SDK and the shader tools after "git submodule update --init". Can be run again: what is done is skipped.
# Prepara el SDK y las herramientas de shaders. Se puede repetir.
set -e
cd "$(dirname "$0")/.."; R=$PWD; S=$R/switch/fh1sdk; H=$R/switch/shaders/herramientas; F=$R/referencia/fh1-nx
[ -f "$S/CMakeLists.txt" ] && [ -d "$F/tools" ] || { echo "first: git submodule update --init"; exit 1; }

echo "== SDK submodules"
git -C "$S" submodule update --init --depth 1 --jobs 8

# Git for Windows writes symbolic links as text files with the target's path: put a copy of the target instead
echo "== symbolic links"
for d in libmspack moltenvk; do
  D=$S/thirdparty/$d
  git -C "$D" ls-files -s | awk '$1 == 120000' | cut -f2 | while IFS= read -r f; do
    [ -L "$D/$f" ] || [ -d "$D/$f" ] && continue
    t=$(dirname "$D/$f")/$(git -C "$D" show "HEAD:$f")
    [ -e "$t" ] || { echo "   no target: $d/$f"; continue; }
    cmp -s "$t" "$D/$f" && continue
    rm "$D/$f"; cp -r "$t" "$D/$f"
  done
done

aplica() {  # folder, patch
  if git -C "$1" apply --check --ignore-whitespace "$2" 2>/dev/null; then git -C "$1" apply --ignore-whitespace "$2"; echo "   applied $(basename "$2")"
  elif git -C "$1" apply --check --ignore-whitespace -R "$2" 2>/dev/null; then echo "   already there: $(basename "$2")"
  else echo "   DOES NOT APPLY: $(basename "$2")"; exit 1; fi
}
echo "== patches"
aplica "$S" "$R/sdk/shiftglue-sdk.patch"
aplica "$S/thirdparty/FFmpeg" "$R/sdk/ffmpeg.patch"

echo "== shader tools"
if [ ! -d "$H/tools" ]; then
  mkdir -p "$H"; cp -r "$F/thirdparty/reblue-XenosRecomp" "$F/thirdparty/uam" "$H/"
  mkdir "$H/tools"; cp "$F"/tools/{deko3d_*,fh1_shader_library,fh1_wrap_d3d_shaders}*.py "$H/tools/"
  # patch, not git apply: this folder is ignored by the repository around it
  tr -d '\r' < "$R/sdk/shader-tools.patch" | patch -d "$H" -p1 --binary
fi
echo done
