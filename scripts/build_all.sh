#!/usr/bin/env bash
set -euo pipefail

envs=$(grep -E '^\[env:[^]]+\]' platformio.ini | sed -E 's/^\[env:([^]]+)\]/\1/')

for env in $envs; do
    echo "========================================"
    echo " Building env: $env"
    echo "========================================"
    pio run -e "$env"
done

echo "All PlatformIO environments built successfully!"
