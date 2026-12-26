#!/bin/sh
# Run from the repository root after building output/bridge.
set -eu
image=$1
broker=$(docker run --rm --network none -d eclipse-mosquitto:2)
trap 'docker stop -t 1 "$broker" >/dev/null' EXIT
docker exec "$broker" mosquitto_sub -h 127.0.0.1 -t kebai/v301/uc/example/102c53dd001/67 \
    -C 1 -W 15 >output/uplink.json &
subscriber=$!
docker run --rm --network "container:$broker" -v "$PWD:/src:ro" -w /src "$image" \
    qemu-arm -L /usr/arm-linux-gnueabi output/bridge &
bridge=$!
wait "$subscriber"
cat output/uplink.json
grep -F '"cmd":"uplink","mid":"0","rxpk":[{"tmst":1234,"data":"QA=="}]' output/uplink.json >/dev/null
docker exec "$broker" mosquitto_pub -h 127.0.0.1 -t kebai/v301/cp/example/102c53dd001/15 -m '{"mid":"0"}'
docker exec "$broker" mosquitto_pub -h 127.0.0.1 -t kebai/v301/cp/example/102c53dd001/17 \
    -m '{"mid":"9","txpk":{"prea":8,"tmst":4000000000,"rfch":0,"powe":14,"freq":473.2,"size":1,"data":"QA==","codr":"4/5","datr":"SF7BW125"}}'
wait "$bridge"
