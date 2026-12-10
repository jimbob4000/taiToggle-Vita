#!/bin/bash
# Builds a release into dist/: the VPK at the version in VERSION, and the
# licences. Runs the host tests first. Needs $VITASDK.
set -e
cd "$(dirname "$0")"
V=$(head -n 1 VERSION)
make -s -C test | tail -n 1
./build.sh
rm -rf dist
mkdir dist
cp build-vita/taiToggle.vpk "dist/taiToggle-$V.vpk"
cp LICENSE THIRD_PARTY_NOTICES.md dist/
echo "dist/ ready for release v$V:"
ls -l dist
