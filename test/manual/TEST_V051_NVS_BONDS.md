# v0.5.1 テストシート（NVS 台帳分離・環境フィンガープリント）

- **Target:** v0.5.1
- **Tested Environments:**
  - **[P]** PlatformIO: `espressif32@7.1.3`
      - Libraries:
        ```text
        ├── M5Unified @ 0.2.29 (required: m5stack/M5Unified @ ^0.2.29)
        │   └── M5GFX @ 0.3.1 (required: M5GFX @ >=0.2.35)
        └── NimBLE-Arduino @ 2.6.0 (required: h2zero/NimBLE-Arduino @ ^2.5.2)
        ```
  - **[E]** ESP-IDF: `v5.5.6`
    - Library: `h2zero/esp-nimble-cpp` `v2.6.0`

- **Scope:**
  1. 自前管理キーボードのみの個別ボンド管理・解除（`initBleStack=false` 併用時の他デバイス保護）
  2. ビルド環境署名（`_env_sig`）によるフレームワーク／IDF 跨ぎ時の古いボンド自動パージ
- **Target Board:** ESP32 1台（HiLetgo ESP32）＋ BLE キーボード 1台（Logicool K250）
  - ※ SoC 非依存の NVS / NimBLE Host 層変更のため、実機検証は `esp32` に集約（`esp32s3` はビルド確認のみ）。

---

## 0. ビルド・マクロ境界確認

- [○] PlatformIO 全環境一括ビルド（`sh scripts/build_all.sh`）がすべて `SUCCESS` になること
- [○] `BLE_KBD_HOST_DEBUG` 有効ビルドが Arduino / ESP-IDF 両方で通ること
  ```bash
  PLATFORMIO_BUILD_FLAGS="-DBLE_KBD_HOST_DEBUG" pio run -e quickstart
  EXTRA_CXXFLAGS="-DBLE_KBD_HOST_DEBUG" idf.py reconfigure build

  ```

---

## 1. Arduino Framework 実機：台帳記録・再利用・個別 Unpair（`-DBLE_KBD_HOST_DEBUG` 有効）

| P | 操作手順 | 期待される結果 |
| --- | --- | --- |
| ○ | `QuickStart` を書き込み、キーボードを新規ペアリングして文字入力する | `SavedBonds=1 (Total=1)` となり、文字入力ができる。 |
| ○ | ESP32 をリセット（EN 押下）する | `[NVS] Reused existing ledger (sig="BkH1|ARD|...", managedBonds=1)` が出力され、パスコードなしで自動再接続・`source=NVS Cache` で名前復元される。 |
| ○ | シリアルから `'u'` を送信して全解除する | `[BLE] Unpaired 1 managed keyboard bond(s)` が出力され、`Error while removing IRK` 等のエラーなく `State::Idle` / `Saved keyboards (0)` に戻る。 |
| ○ | そのまま ESP32 を再度リセットする | `Initialized/reset` ではなく **`[NVS] Reused existing ledger (..., managedBonds=0)`** が出力される（`clearAllPeerNamesInNvs()` での `_env_sig` 書き戻しが機能していること）。 |

---

## 2. フレームワーク跨ぎ上書き（Arduino → ESP-IDF、`erase-flash` なし）

| P | 操作手順 | 期待される結果 |
| --- | --- | --- |
| ○ | **事前準備：** Arduino 版でキーボードを1台ペアリングし、ボンドが保存された状態にする | NVS に `"BkH1|ARD|..."` が保存されている状態になる。 |
| ○ | **`erase-flash` を行わずに** `idf_examples/idf_quickstart` を `idf.py flash monitor` で同じ ESP32 に上書きする | 初回起動時に `I (...) BleKbdHost: NVS ledger initialized/reset: "BkH1|ARD|..." -> "BkH1|IDF|..." (purged N bonds)` が出力され、古いボンド残骸を引きずらず `Saved keyboards (0)` からクリーンに起動する。 |
| ○ | キーボードをペアリングして文字を打ち、続けて ESP32 をリセットする | ペアリング直後に文字が出力され、リセット後は `I (...) BleKbdHost: NVS ledger reused (sig="BkH1|IDF|...", managedBonds=1)` で自動再接続・文字入力が即座に通る。 |

---

## 3. BLE スタック併用モード（`initBleStack=false`）での他ボンド非干渉

- **使用サンプル:** `idf_examples/idf_shared_stack`
- **事前準備:** スマートフォン（nRF Connect）＋ BLE キーボード 1台

| E | 操作手順 | 期待される結果 |
| :---: | --- | --- |
|  ○  | `idf_examples/idf_shared_stack` を書き込み、スマホの BLE アプリから `"ESP32-SharedHost"` に接続して `Keyboard Line`（`6E400003-...`）を **Read** する（PIN 要求時は `123456` を入力） | `[GATT] Phone/peer auth complete: ... bonded=1` が出力され、`Bond summary (Keyboards=0, Total NimBLE=1)` で `[App/Other ]` ボンドが1件記録される。 |
| ○ | キーボード未ペアリングのまま ESP32 をリセット（EN 押下）し、コンソールから `'s'` を送る | `getPairedCount()` が管理外ボンドを含めず `0`（`Keyboards=0, Total NimBLE=1`）を返し、`WaitingReconnect` に入らず **`[State] Idle`** で待機する。 |
| ○ | スマホ側で `6E400003-...` の **Notify** を有効にした状態で、コンソールから `'p'` を送ってキーボードをペアリングし、文字列を打って `Enter` を押す | `Bond summary (Keyboards=1, Total NimBLE=2)`（`[Keyboard *]` と `[App/Other ]`）になり、入力した文字列が `[GATT] Notified phone` とともにスマホ画面へ UTF-8 文字列として届く。 |
| ○ | コンソールから `'u'`（`kbd.requestUnpair()`）を送信する | `[Keyboard]` ボンド1件のみが削除されて `Bond summary (Keyboards=0, Total NimBLE=1)` となり、スマホ側の `[App/Other ]` ボンドが消えずに残ったまま `[State] Idle` に戻る。 |
| ○ | （後片付け確認）コンソールから `'a'` を送信する | スマホ側の `[App/Other ]` ボンドが削除され、`Bond summary (Keyboards=0, Total NimBLE=0)` に戻る。 |

> **補足：スマホ側で `6E400003-...` の Notify を有効にする手順（nRF Connect）**
>
> BLE の GATT Notify は、クライアント（スマホ）側が通知購読（CCCD `0x2902`）を ON にして初めて送信されます。**nRF Connect** では以下の手順で操作します。
> 
> 1. **接続してサービスを展開する**
>    スキャン画面で **`ESP32-SharedHost`** の **CONNECT** をタップし、**CLIENT** タブ内の **Nordic UART Service**（`6E400001-...`）を展開して `6E400003-B5A3-F393-E0A9-E50E24DCCA9E`（`Keyboard Line (Enter to send)`）を表示します。
> 2. **Read（1本矢印 `↓`）をタップしてボンドを作成する**
>.    `6E400003-...` 右側の **1本の下向き矢印（`↓`）** をタップします（PIN 入力は不要ですが、もし OS から求められた場合のみ `123456` を入力）。Value に `(ready)` と表示され、ESP32 コンソールに `[GATT] Phone/peer auth complete: ... bonded=1` が出力されます。
> 3. **Notify（3本矢印 `↓↓↓`）を有効化する**
>    Read 直後に斜線が入った **3本の下向き矢印（`↓↓↓`）** アイコンを **2回タップ** して通知購読を ON にします（`Descriptors` の `0x2902` が `Notifications enabled` になれば有効）。
>
> この状態で BLE キーボードから文字を打って **Enter** を押すたびに、nRF Connect 上の `Value:` が入力文字列に更新されます。なお、Notify の購読状態は切断するとリセットされるため、ESP32 リセット後の再接続時は **`↓↓↓` のタップのみ再度行って** Notify を ON に戻してください。
