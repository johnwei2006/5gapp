#!/bin/sh
# Full Linux verification; invoke from the root. Only output/ is mounted writable.
set -eu
image=local/5gapp-arm:bookworm
docker build -t "$image" - < tests/Dockerfile
mkdir -p output
docker run --rm --network none -v "$PWD:/src:ro" -v "$PWD/output:/src/output" "$image" sh -ec '
    export CROSS_COMPILE=arm-linux-gnueabi-
    make sanitize
    make -j4 HISTORY=1 all output/state
    work=$(mktemp -d)
    run() { qemu-arm -L /usr/arm-linux-gnueabi "$@"; }
    (cd "$work" && run /src/output/state)
    make -j4 CFLAGS="-O2 -g -Werror" all output/bridge
    file output/lora-gateway | grep "ELF 32-bit.*ARM"
    run output/lora-gateway --check-config tests/gateway.json > "$work/config"
    grep "group=1 control_hz=476700000" "$work/config"
    echo "{}" > "$work/global_conf.json"
    cd "$work"
    if run /src/output/lora-gateway >bad.log 2>&1; then
        echo "Invalid startup configuration was accepted" >&2
        exit 1
    fi
    grep "missing or invalid gwConf" bad.log
    echo "PASS ARM CLI: config accepted, invalid startup stopped"
'
sh tests/mqtt.sh "$image"
