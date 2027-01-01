#!/usr/bin/env bash
set -euo pipefail

envs=$(grep -E '^\[env:[^]]+\]' platformio.ini | sed -E 's/^\[env:([^]]+)\]/\1/')

for env in $envs; do
    echo "========================================"
    if [ "$env" = "native" ]; then
        echo " Testing env: $env"
        echo "========================================"
        pio test -e "$env"
    else
        echo " Building env: $env"
        echo "========================================"
        pio run -e "$env"
    fi
done

echo "All PlatformIO environments built and tested successfully!"
