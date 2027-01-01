
# v0.6.0 -> 次期バージョン 差分テストシート

**Target:** v0.6.0 -> 次期バージョン（`ConnParamGate` 分離・複数スロット Consumer Array 対応・デバッグログマクロ刷新）
**Environments:** M5Stack Core2 / PlatformIO（`native`, `KeyReleaseEvents`, `m5core2_inspector`、シリアルモニタ `115200` bps）/ 対向機: Keychron B1 Pro（物理スイッチ `Win`・`BT`、上段メディアキー単独押し設定）
**Scope:**

* `ConnParamGate` 境界値・保留状態遷移および5機種の Report Map 解析・ビット抽出の回帰検証（`native` 単体テスト15件で実施）
* デバッグ無効時（`wantDebug == false`）の `0x2908` ハンドル紐付けと 12バイト 6スロット Consumer Array の押下・離し・連続押下
* Consumer Array 押下維持中の切断時合成 Release 送出と、`WaitingReconnect` からの自動再接続後のハンドル再紐付け
* `-DBLE_KBD_HOST_DEBUG` 定義時の `ESP_LOGI` 出力およびコールバック登録時の排他ルーティング

**実施順:** 0. 単体テスト・全環境ビルド確認 -> 1. 実機手動テスト（`KeyReleaseEvents` 一筆書き） -> 2. ビルドフラグ検証（最後に標準コードへ復元） -> 3. コードレビュー確認

---
## 0. 単体テスト・パッケージ整合性確認（標準コード）

**確認目的:** リポジトリ標準状態での PC 単体テスト全件パスおよび全サンプル・対象環境のビルド成功を確認する。

* [x] `pio test -e native` を実行し、`test_conn_params`（6件）と `test_hid_parser`（9件）の計15件が PASSED になること。
* [x] リポジトリ定型の全ビルド確認スクリプトを実行し、全サンプルおよび対象環境がコンパイルエラーなしでビルド完了すること。

---
## 1. デバッグ無効時の Consumer Array 動作・切断 Release・自動再接続（実機手動 / `KeyReleaseEvents`）

**確認目的:** デバッグコールバック未登録・デバッグフラグ未定義の標準構成で、詳細ログ抑止、`0x2908` 経由の 12バイト Consumer Array デコード、切断時合成 Release、自動再接続後の再紐付け、および Release 無効時の連続押下が機能することを確認する。
**共通前提:** 機材=M5Stack Core2 + Keychron B1 Pro / ビルド=標準 `examples/KeyReleaseEvents`（M5Core2 向けに `USE_M5UNIFIED` 有効で書き込み済、シリアルモニタ `115200` bps 接続）
**状態リセット手順:**

* `State::Idle`（保存ボンド0件）への復帰: Keychron B1 Pro の電源スイッチを `OFF` にし、シリアルモニタから `u` を1文字送信して `[State] Idle (Saved: 0)` が出力されたあと、M5Core2 本体のリセットボタンを1回押す（初期状態は `KeyReleaseEvents: ENABLED`）。
* `State::Connected`（`KeyReleaseEvents: ENABLED`）への復帰: シリアルモニタから `p` を1文字送信し、30秒以内に Keychron B1 Pro の電源スイッチを `BT` に入れてペアリング待機モードにし、`[State] Connected to: Keychron B1 Pro` が出力されることを確認する（`KeyReleaseEvents` が `DISABLED` になっているときは `r` を1文字送信して `ENABLED` に戻す）。
* `State::WaitingReconnect` への復帰: 上記の `State::Connected` 状態から Keychron B1 Pro の電源スイッチを `OFF` にすると、 `[State] WaitingReconnect (Saved: 1)` が出力されることを確認する。

### 開始状態A: `State::Idle`（保存ボンド0件、`KeyReleaseEvents: ENABLED`）

| 結果  | ID  | 検証対象ロジック             | 操作手順                                                                                | 期待される結果                                                                                     |
| --- | --- | -------------------- | ----------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| x   | 1-1 | デフォルトビルドでの内部診断ログ抑止   | M5Core2 本体のリセットボタンを1回押して再起動する。                                                      | シリアルモニタに起動バナーと `[State] Idle (Saved: 0)` が出力され、`[BLE]` プレフィックスおよび `[HID]` プレフィックスの行が出力されない。 |
| x   | 1-2 | デバッグ無効ビルドでの新規ペアリング確立 | Keychron B1 Pro の電源スイッチを `BT` にしてペアリング待機モードにし、シリアルモニタから `p` を1文字送信して30秒以内に接続完了まで待つ。 | シリアルモニタに `[State] Connected to: Keychron B1 Pro (Saved: 1)` が1回出力される。                       |

### 開始状態B: `State::Connected`（Keychron B1 Pro 接続中、`KeyReleaseEvents: ENABLED`）

| 結果  | ID  | 検証対象ロジック                                                     | 操作手順                                                                    | 期待される結果                                                                                                                                                             |
| --- | --- | ------------------------------------------------------------ | ----------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| x   | 1-3 | `wantDebug == false` 時の `0x2908` 紐付けと 12バイト Consumer 押下・離し差分 | Keychron B1 Pro の音量下げキー（`0x00EA`）を1秒間押してから離す。                           | シリアルモニタに `[DOWN] consumer=0x00EA special=VolumeDown(47)`（`Held: [Consumer:0x00EA]`）と `[UP  ] consumer=0x00EA special=VolumeDown(47)`（`Held: (none)`）がこの順で1回ずつ出力される。 |
| x   | 1-4 | `onDisconnect()` における `prevConsumer[]` 保持スロットの合成 Release 送出  | Keychron B1 Pro の音量下げキー（`0x00EA`）を押しっぱなしにしたまま本体の電源スイッチを `OFF` にし、6秒間待つ。 | 切断時に `[UP  ] consumer=0x00EA special=VolumeDown(47)`（`Held: (none)`）が1回出力され、続けて `[State] WaitingReconnect (Saved: 1)` が出力される。                                       |

### 開始状態C: `State::WaitingReconnect`（Keychron B1 Pro ボンド保存済・電源 `OFF`、`KeyReleaseEvents: ENABLED`）

| 結果  | ID  | 検証対象ロジック                               | 操作手順                                               | 期待される結果                                                                         |
| --- | --- | -------------------------------------- | -------------------------------------------------- | ------------------------------------------------------------------------------- |
| x   | 1-5 | 保存ボンドによる自動再接続と `ConnParamGate` 再セットアップ | Keychron B1 Pro の電源スイッチを `BT` に入れ、10秒以内に再接続完了まで待つ。 | ペアリング操作なしでシリアルモニタに `[State] Connected to: Keychron B1 Pro (Saved: 1)` が1回出力される。 |

### 開始状態D: `State::Connected`（自動再接続完了後、`KeyReleaseEvents: ENABLED`）

| 結果  | ID  | 検証対象ロジック                                    | 操作手順                                          | 期待される結果                                                                                                                    |
| --- | --- | ------------------------------------------- | --------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------- |
| x   | 1-6 | 切断クリア後の再接続時における `consumerArrayHandle` 再バインド | Keychron B1 Pro の音量下げキー（`0x00EA`）を1秒間押してから離す。 | シリアルモニタに `[DOWN] consumer=0x00EA special=VolumeDown(47)` と `[UP  ] consumer=0x00EA special=VolumeDown(47)` がこの順で1回ずつ出力される。 |

### 開始状態E: `State::Connected`（Keychron B1 Pro 接続中、`KeyReleaseEvents: DISABLED`）

※移行・リセット手順: `State::Connected`（`KeyReleaseEvents: ENABLED`）の状態でシリアルモニタから `r` を1文字送信し、`[Cmd] KeyReleaseEvents = DISABLED` が出力されていることを確認する。

| 結果  | ID  | 検証対象ロジック                                                     | 操作手順                                                   | 期待される結果                                                                                               |
| --- | --- | ------------------------------------------------------------ | ------------------------------------------------------ | ----------------------------------------------------------------------------------------------------- |
| x   | 1-7 | `wantRelease == false` 時の `prevConsumer[]` リセットと同一メディアキー連続押下 | Keychron B1 Pro の音量下げキー（`0x00EA`）を1秒間隔で2回「押して離す」操作を行う。 | シリアルモニタに `[DOWN] consumer=0x00EA special=VolumeDown(47) ascii=0x00 (none)` が2回出力され、`[UP  ]` 行が出力されない。 |

---
## 2. `BLE_KBD_HOST_DEBUG` ビルドフラグ排他出力（ハーネス検証）

**確認目的:** `-DBLE_KBD_HOST_DEBUG` 定義時に、コールバック未登録時は `ESP_LOGI` へ出力され、コールバック登録時は `BKH_LOGI` がコールバック側のみへ排他出力されることを確認する。
**共通前提:** `platformio.ini` の対象環境（`KeyReleaseEvents` 用環境および `m5core2_inspector` 環境）に以下の `build_flags` を一時追加する。

```ini
build_flags =
    -DBLE_KBD_HOST_DEBUG
```

**状態リセット手順:** 対象環境をビルドして M5Stack Core2 に書き込み、シリアルモニタ（`115200` bps）を接続した状態で本体のリセットボタンを1回押す。

### 開始状態: 起動直後（`KeyReleaseEvents` に `-DBLE_KBD_HOST_DEBUG` を適用、コールバック未登録）

| 結果  | ID  | 検証対象ロジック                                              | 操作手順                           | 期待される結果                                                                                         |
| --- | --- | ----------------------------------------------------- | ------------------------------ | ----------------------------------------------------------------------------------------------- |
| x   | 2-1 | コールバック未登録時の `CORE_DEBUG_LEVEL=3` 自動引上げと `ESP_LOGI` 出力 | M5Core2 本体のリセットボタンを1回押して再起動する。 | シリアルモニタに `BleKbdHost` タグ付きの `ESP_LOGI` 形式で `NVS ledger` 行と `[BLE] Host Security :` 行が1回ずつ出力される。 |

### 開始状態: 起動直後（`m5core2_inspector` に `-DBLE_KBD_HOST_DEBUG` を適用、コールバック登録済）

| 結果  | ID  | 検証対象ロジック                               | 操作手順                           | 期待される結果                                                                                          |
| --- | --- | -------------------------------------- | ------------------------------ | ------------------------------------------------------------------------------------------------ |
| x   | 2-2 | コールバック登録時の `BKH_LOGI` 排他ルーティング（二重出力防止） | M5Core2 本体のリセットボタンを1回押して再起動する。 | シリアルモニタに `[BLE] Host Security :` 行がコールバック形式（`ESP_LOGI` タグなし）で1回だけ出力され、`ESP_LOGI` 形式との二重出力が発生しない。 |

### ハーネス復元・最終確認（セクション2完了時に実施）

* [x] `platformio.ini` から一時追加した `-DBLE_KBD_HOST_DEBUG` を削除し、`git diff platformio.ini` の出力が空であることを確認する。