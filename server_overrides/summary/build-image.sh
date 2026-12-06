#!/bin/bash
set -euo pipefail
dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
revision=3219a2803906d71e6613d1f9de6af2e41109ee14
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git -C "$work" init -q
git -C "$work" fetch --quiet --depth=1 https://github.com/xinnan-tech/xiaozhi-esp32-server.git "$revision"
git -C "$work" checkout --quiet --detach FETCH_HEAD
python3 - "$work/Dockerfile-web" "$work/Dockerfile-pinned" <<'PY'
from pathlib import Path
import sys
s = Path(sys.argv[1]).read_text()
for tag, digest in [
    ('node:18', 'c6ae79e38498325db67193d391e6ec1d224d96c693a8a4d943498556716d3783'),
    ('maven:3.9.4-eclipse-temurin-21', 'a9b1581fc335b6eb0f56e2c884e870dbfb6519571475a06a941143d407c51bf7'),
    ('bellsoft/liberica-runtime-container:jre-21-glibc', '402b23da980d80a2a21c602a39e82d7338b5efb8bea737d4aa564e01df01145c'),
]:
    assert s.count('FROM '+tag+' ') + s.count('FROM '+tag+'\n') == 1
    s = s.replace('FROM '+tag, 'FROM '+tag+'@sha256:'+digest)
Path(sys.argv[2]).write_text(s)
PY
docker build --platform linux/arm64 -f "$work/Dockerfile-pinned" -t xiaozhi-web:custom-1795375418 "$work"
docker build --platform linux/arm64 -t xiaozhi-web:local-summary-fix-v1 "$dir"
