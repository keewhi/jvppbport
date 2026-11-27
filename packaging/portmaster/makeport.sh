#!/bin/bash
# Packs the PortMaster zip from the PORTMASTER=1 build:
#   build-JVPPBPort-portmaster/jvppbport.zip
# (Run from the repository root; `make portmaster` builds and calls this.)
set -euo pipefail
BUILD=build-JVPPBPort-portmaster
STAGE="$BUILD/stage"
STRIP="${BRICK_SDK:-$HOME/brick-sdk}/compiler/aarch64-linux-gnu/bin/aarch64-linux-gnu-strip"
rm -rf "$STAGE"
mkdir -p "$STAGE/jvppbport"
cp "packaging/portmaster/Pokemon Pinball RS.sh" "$STAGE/"
chmod +x "$STAGE/Pokemon Pinball RS.sh"
cp packaging/portmaster/jvppbport/README.md packaging/portmaster/jvppbport/port.json "$STAGE/jvppbport/"
cp LICENSE.md THIRD_PARTY_NOTICES.md "$STAGE/jvppbport/"
cp "$BUILD/jvppbport" "$STAGE/jvppbport/jvppbport"
if [ -x "$STRIP" ]; then "$STRIP" "$STAGE/jvppbport/jvppbport"; fi
rm -f "$BUILD/jvppbport.zip"
(cd "$STAGE" && python3 - <<'PY'
import os, zipfile
with zipfile.ZipFile("../jvppbport.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for root, dirs, files in os.walk("."):
        for f in sorted(files):
            p = os.path.join(root, f)
            info = zipfile.ZipInfo.from_file(p, os.path.relpath(p, "."))
            mode = 0o755 if (f.endswith(".sh") or f == "jvppbport") else 0o644
            info.external_attr = (0o100000 | mode) << 16
            with open(p, "rb") as fh:
                z.writestr(info, fh.read(), zipfile.ZIP_DEFLATED)
PY
)
echo "Made $BUILD/jvppbport.zip"
