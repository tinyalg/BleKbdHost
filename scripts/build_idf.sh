#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

activate_idf() {
    # 1. すでに idf.py が使える状態ならそのまま使う
    if command -v idf.py >/dev/null 2>&1; then
        return 0
    fi

    local script=""

    # 2. 環境変数 IDF_ACTIVATE で明示指定されている場合
    if [ -n "${IDF_ACTIVATE:-}" ] && [ -f "$IDF_ACTIVATE" ]; then
        script="$IDF_ACTIVATE"
    else
        # 3. 公式インストーラ標準パス (~/.espressif/tools/activate_idf_*.sh) から最新版を自動検出
        shopt -s nullglob
        local candidates=("$HOME"/.espressif/tools/activate_idf_*.sh)
        shopt -u nullglob
        if [ "${#candidates[@]}" -gt 0 ]; then
            script="$(printf '%s\n' "${candidates[@]}" | sort -V | tail -n 1)"
        # 4. 手動クローン環境 ($IDF_PATH/export.sh) のフォールバック
        elif [ -n "${IDF_PATH:-}" ] && [ -f "$IDF_PATH/export.sh" ]; then
            script="$IDF_PATH/export.sh"
        fi
    fi

    if [ -z "$script" ]; then
        echo "ERROR: ESP-IDF activation script not found." >&2
        echo "Set IDF_ACTIVATE=/path/to/activate_idf.sh or activate ESP-IDF first." >&2
        exit 1
    fi

    echo "Activating ESP-IDF (script process only): $(basename "$script")"
    unset VIRTUAL_ENV PYTHONHOME PYTHONPATH
    set +euo pipefail
    # shellcheck disable=SC1090
    . "$script"
    set -euo pipefail
}

activate_idf

# Stage component into lowercase 'build/blekbdhost' so ESP-IDF CMake resolves
# override_path ("../../..") as component 'blekbdhost' even when repo dir is 'BleKbdHost'.
STAGE_ROOT="build/blekbdhost"
mkdir -p "$STAGE_ROOT/idf_examples"
rsync -a CMakeLists.txt idf_component.yml LICENSE README.md "$STAGE_ROOT/"
rsync -a --delete src/ "$STAGE_ROOT/src/"

# Default target: esp32s3 (override via: IDF_TARGETS="esp32 esp32s3 esp32c3" ./scripts/build_idf.sh)
IDF_TARGETS="${IDF_TARGETS:-esp32s3}"

for target in $IDF_TARGETS; do
    work_dir="$STAGE_ROOT/idf_examples/idf_quickstart_${target}"

    echo "========================================"
    echo " [ESP-IDF] Building idf_quickstart ($target) in $work_dir"
    echo "========================================"

    need_set_target=0
    if [ ! -f "$work_dir/sdkconfig" ] || \
       [ ! -f "$work_dir/build/build.ninja" ] || \
       [ ! -f "$work_dir/sdkconfig.defaults" ] || \
       ! cmp -s idf_examples/idf_quickstart/sdkconfig.defaults "$work_dir/sdkconfig.defaults"; then
        need_set_target=1
    fi

    mkdir -p "$work_dir"
    rsync -a idf_examples/idf_quickstart/CMakeLists.txt idf_examples/idf_quickstart/sdkconfig.defaults "$work_dir/"
    rsync -a --delete idf_examples/idf_quickstart/main/ "$work_dir/main/"

    if [ "$need_set_target" -eq 1 ]; then
        rm -f "$work_dir/dependencies.lock"
        idf.py -C "$work_dir" set-target "$target"
    fi

    idf.py -C "$work_dir" build
done

echo "All ESP-IDF builds completed successfully!"
