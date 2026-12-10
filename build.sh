#!/bin/bash
# Builds the app and build-vita/taiToggle.vpk.
# vita-pack-vpk cannot take paths with spaces, so it runs inside the
# staging folder with relative paths.
set -e
cd "$(dirname "$0")"
export PATH="$VITASDK/bin:$PATH"
V=$(head -n 1 VERSION)
# the Vita's APP_VER is XX.YY: 1.2.3 -> 01.23, so minor and patch stay 0-9
if [[ ! "$V" =~ ^([0-9]+)\.([0-9])\.([0-9])$ ]]; then
  echo "VERSION must be MAJOR.MINOR.PATCH with minor and patch 0-9, not '$V'" >&2
  exit 1
fi
SFO_VER=$(printf '%02d.%s%s' "${BASH_REMATCH[1]}" "${BASH_REMATCH[2]}" "${BASH_REMATCH[3]}")
cmake -S . -B build-vita >/dev/null
make -C build-vita
S=build-vita/stage
rm -rf "$S"
mkdir -p "$S/sce_sys/livearea/contents"
cp build-vita/eboot.bin "$S/eboot.bin"
cp sce_sys/icon0.png "$S/sce_sys/"
cp sce_sys/livearea/contents/* "$S/sce_sys/livearea/contents/"
cd "$S"
vita-mksfoex -s TITLE_ID=TAITOGGLE -s APP_VER=$SFO_VER "taiToggle" sce_sys/param.sfo
rm -f ../taiToggle.vpk
vita-pack-vpk -s sce_sys/param.sfo -b eboot.bin \
  -a sce_sys/icon0.png=sce_sys/icon0.png \
  -a sce_sys/livearea/contents/bg.png=sce_sys/livearea/contents/bg.png \
  -a sce_sys/livearea/contents/startup.png=sce_sys/livearea/contents/startup.png \
  -a sce_sys/livearea/contents/template.xml=sce_sys/livearea/contents/template.xml \
  ../taiToggle.vpk
echo "built build-vita/taiToggle.vpk ($V, APP_VER $SFO_VER)"
