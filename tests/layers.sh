#!/bin/sh
# Enforce source boundaries in project-owned code, not vendor libraries.
set -eu
for layer in storage transport protocol infrastructure interface; do
    for file in src/"$layer"/*.[ch]; do
        test -f "$file"
        if grep -En '^[[:space:]]*#[[:space:]]*include.*(application|service)/' "$file"; then
            echo "Reverse dependency in $file" >&2
            exit 1
        fi
    done
done
for file in src/service/*.[ch]; do
    test -f "$file"
    if grep -En '(^#include.*(application/|storage/|mqtt/|sqlite/)|MQTTAsync_|sqlite3_|json_item_|json_object_)' "$file"; then
        echo "Application, database, MQTT or JSON implementation leaked into $file" >&2
        exit 1
    fi
done
echo "PASS layer boundaries: adapters, codecs, services and storage"
