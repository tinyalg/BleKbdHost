# v0.6.0 差分テストシート
- **Target:** v0.5.2 -> v0.6.0
- **Environments:** ホスト実機=M5Stack Gray (`m5core_screen_without_touch` / `m5core_quickstart`)、対向キーボード実機=Logitech K250（パスコード認証あり）・KEY PALETTO（Just Works）、ダミーBLEペリフェラル機=AtomS3R (`atoms3r_quickstart`)、ビルド環境=PlatformIO (`espressif32@^7.1.3` / Arduino / `NimBLE-Arduino@^2.5.2`)
- **Scope:**
  - `startPairing()` および `requestUnpair()` への開始前ガード（`!started`）・状態ガード・二重実行排他フラグ（`commandInProgress`）の追加
  - `cancelPairing()` の非推奨（deprecated）化と無作用（no-op）化
  - `sessionActive` フラグと `disconnectConnectedLink()` によるBLEリンク切断完了の同期待機（Supervision Timeout 連動の待機上限設定および切断後 10ms yield）への統一
  - `connectToTarget()` 失敗経路（接続失敗・HIDサービス欠落・認証失敗・Notify購読0件）への切断同期適用
  - Arduino環境での `BLE_KBD_HOST_DEBUG` 定義時における `CORE_DEBUG_LEVEL`（3未満を3へ引き上げ）と `ESP_LOGI` ログ出力への統一
- **推奨実施順:** 1. 標準ビルド確認 -> 2. 実機手動テスト -> 3. ハーネス/モック検証（最後に標準ビルドへ復元） -> 4. コードレビュー確認

## 0. ビルド・パッケージ整合性確認（標準コード）
- **確認目的:** リポジトリ標準状態（`BleKbdHost.cpp` のみ v0.6.0 適用）でのビルド成功および基本起動の確認
- [x] `git status` で `BleKbdHost.cpp` 以外のサンプルファイルおよび `platformio.ini` に未コミット変更がないことを確認する
- [x] 3つのマニフェスト（`library.properties` / `library.json` / `idf_component.yml`）のバージョンが `0.6.0` に揃っていること
- [x] パッケージ検証スクリプト（`python3 scripts/verify_package.py` / `verify_esp_package.py`）がエラーなく通ること
- [x] PlatformIO 全環境一括ビルド（`sh scripts/build_all.sh`）が警告・エラーなくすべて `SUCCESS` になること
```text
Dependency Graph
|-- NimBLE-Arduino @ 2.6.0
|-- M5Unified @ 0.2.29
|-- Preferences @ 2.0.0
```
- [x] ESP-IDF 全環境一括ビルド（`./scripts/build_idf.sh`）が警告・エラーなくすべて `SUCCESS` になること
```text
h2zero/esp-nimble-cpp (2.6.1)
idf (5.5.6)
```
- [x] M5Stack Gray に標準の `m5core_screen_without_touch` を書き込み、シリアルモニタ（115200 bps）に `=== BleKbdHost ScreenWithoutTouch Example ===` が表示されて起動することを確認する

---

## 1. 基本状態遷移・切断同期・requestUnpair状態ガード（実機手動）
- **確認目的:** 標準サンプル上で、実機キーボードとのペアリング・再接続・切断同期（`disconnectConnectedLink()`）・認証失敗・タイムアウトおよび `requestUnpair()` の状態ガードが仕様通り動作することを確認する
- **共通前提:** 機材=M5Stack Gray + K250 + KEY PALETTO / ビルド=標準コードに環境変数でデバッグログフラグのみ付与して1回書き込み（コマンド: `PLATFORMIO_BUILD_FLAGS="-DBLE_KBD_HOST_DEBUG" pio run -e m5core_screen_without_touch -t upload`）
- **状態リセット手順:** K250 と KEY PALETTO の電源をOFFにする。M5Stack Gray のリセットボタンを押して再起動し、`[State] WaitingReconnect` で起動したときはシリアルから `u` を1回送信して `[State] Idle`（`Saved keyboards (0)`）へ戻す

### 開始状態: Idle（保存ボンド0件・全キーボード電源OFF）
| 結果  | ID  | 検証対象ロジック                          | 操作手順                  | 期待される結果                                                                                       |
| :-: | :-: | --------------------------------- | --------------------- | --------------------------------------------------------------------------------------------- |
|  ○  | 1-1 | `requestUnpair()` の `Idle` 状態ガード  | シリアルモニタから `u` を1回送信する | `[BLE] requestUnpair() ignored while in Idle` がログ出力され、状態が `Idle` のまま変化しない                     |
|  ○  | 1-2 | `startPairing()` の `Idle` 状態からの受理 | シリアルモニタから `p` を1回送信する | `[BLE] PairingScan   : Active scan started (timeout=30000ms)` がログ出力され、状態が `PairingScan` に遷移する |

### 開始状態: PairingScan（保存ボンド0件・スキャン開始から5秒以内・全キーボード電源OFF）
| 結果  | ID  | 検証対象ロジック                                | 操作手順                                                                                                           | 期待される結果                                                                                         |
| :-: | :-: | --------------------------------------- | -------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------- |
|  ○  | 1-3 | `requestUnpair()` の `PairingScan` 状態ガード | `p` 送信で `PairingScan` に入った直後（残り25秒以上）に、シリアルモニタから `u` を1回送信する                                                   | `[BLE] requestUnpair() ignored while in PairingScan` がログ出力され、`PairingScan` が中断されず継続する           |
|  ○  | 1-4 | `PairingScan` 30秒タイムアウト（保存ボンド0件時）       | `p` 送信で `PairingScan` に入った後、全キーボード電源OFFのまま30秒間待機する                                                             | 30秒経過時点で `[BLE] PairingScan timed out` が出力され、`[LastError] PairingTimeout` を表示して `Idle` に遷移する    |
|  ○  | 1-5 | KEY PALETTO（Just Works）での新規接続完了         | `p` 送信で `PairingScan` に入った後、10秒以内に KEY PALETTO を電源ONにしてペアリングモードへ入れる                                            | `Connecting` を経て `Connected` に遷移し、KEY PALETTO で `a` キーを押すと M5Stack Gray 画面に `a` が表示される          |
|  ○  | 1-6 | K250（Passcode Entry）での新規接続完了            | リセット手順で `Idle` に戻してから `p` で `PairingScan` に入り、10秒以内に K250 をペアリングモードへ入れ、シリアルに表示された6桁パスコードを K250 で入力して Enter を押す | `[SMP] Effective Mode: Passcode Entry` を経て `Connected` に遷移し、`Saved keyboards (1)` に K250 が記録される |

### 開始状態: Connecting（保存ボンド0件・K250 パスコード6桁表示中の入力待ち状態）
| 結果  | ID  | 検証対象ロジック                                       | 操作手順                                                                                                | 期待される結果                                                                                                                                                                     |
| :-: | :-: | ---------------------------------------------- | --------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
|  ○  | 1-7 | `requestUnpair()` の `Connecting` 状態ガード（リンク非切断） | K250 のパスコード入力待ち（`Connecting`）中にシリアルから `u` を1回送信し、その2秒後に表示中の正しい6桁パスコードを K250 で入力して Enter を押す         | `u` 送信時に `[BLE] requestUnpair() ignored while in Connecting` が出力されてリンクが切断されず、パスコード入力後に `Connected` へ遷移する                                                                    |
|  ○  | 1-8 | `secureConnection()` 失敗時の `AuthFailed` と切断同期   | リセット手順で `Idle` に戻して再度 K250 のパスコード入力待ち（`Connecting`）に入り、表示値と異なる誤った6桁（全桁000000）を K250 で入力して Enter を押す | `[SMP] secureConnection() failed` に続き `disconnectConnectedLink()` で `[BLE] Disconnected` 完了まで待機した後、スキャン残り時間内であれば1秒後に `PairingScan` が再開し `getLastError()` が `AuthFailed` となる |

### 開始状態: Connected（保存ボンド1件・K250 接続完了状態）
| 結果  |  ID  | 検証対象ロジック                                             | 操作手順                                          | 期待される結果                                                                                                                                                         |
| :-: | :--: | ---------------------------------------------------- | --------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------- |
|  ○  | 1-9  | `Connected` からの `startPairing()` 実行と切断同期             | K250 で文字入力できることを確認した上で、シリアルから `p` を1回送信する     | `Active scan started` より前に `[BLE] Disconnected` がログ出力されて既存リンク切断完了が同期され、その後 `PairingScan` に遷移する                                                                  |
|  ○  | 1-10 | `Connected` からの `requestUnpair()` 実行と切断同期            | K250 が `Connected` の状態で、シリアルから `u` を1回送信する    | `[BLE] Unpairing all saved keyboards...` の直後に `[BLE] Disconnected` が完了してから `[BLE] Unpaired 1 managed keyboard bond(s)` が出力され、`Idle`（`Saved keyboards (0)`）に遷移する |
|  ○  | 1-11 | 対向機電源OFFによる `onDisconnect()` と `WaitingReconnect` 遷移 | K250 が `Connected` の状態で、K250 本体の電源スイッチをOFFにする | `[BLE] Disconnected` が出力され、パッシブスキャンを開始して `[State] WaitingReconnect` に遷移する                                                                                       |

### 開始状態: WaitingReconnect（保存ボンド1件・K250 電源OFF状態）
| 結果  |  ID  | 検証対象ロジック                                           | 操作手順                                                                                 | 期待される結果                                                                                                            |
| :-: | :--: | -------------------------------------------------- | ------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------ |
|  ○  | 1-12 | 保存ボンドを用いた自動再接続                                     | `WaitingReconnect` 状態で、K250 本体の電源スイッチをONにしてキーを1回押す                                   | パスコード再入力なしで `Saved Bond LTK Re-encryption` により再暗号化され、`Connected` に遷移する                                             |
|  ○  | 1-13 | `WaitingReconnect` からの `startPairing()` とタイムアウト復帰先 | `WaitingReconnect`（K250 電源OFF）でシリアルから `p` を送信して `PairingScan` に入り、対向機を一切操作せず30秒間待機する | 30秒経過後に `[BLE] PairingScan timed out` が出力され、保存ボンドが残っているため `[LastError] PairingTimeout` を伴って `WaitingReconnect` に戻る |
|  ○  | 1-14 | `WaitingReconnect` からの `requestUnpair()` 受理        | `WaitingReconnect`（K250 電源OFF）でシリアルから `u` を1回送信する                                    | `[BLE] Unpaired 1 managed keyboard bond(s)` が出力され、スキャンが停止して `Idle`（`Saved keyboards (0)`）に遷移する                     |

---

## 2. 開始前ガード・startPairing状態ガード・排他制御・ログ経路（ハーネス検証）
- **確認目的:** 標準アプリのコマンドフィルタを介さずに API を直接呼び出し、`!started` ガード、`startPairing()` の拒否状態ガード、`commandInProgress` による連続呼び出し排他、`cancelPairing()` の非推奨無作用、`ESP_LOGI` / `DebugLogCallback` の切り替えを確認する
- **共通前提:** 機材=M5Stack Gray + K250 / ビルド=`examples/QuickStart/QuickStart.ino` を v0.6.0 検証用スケッチ（`BleKbdHost v0.6.0 Guard Verification`）に差し替え、下記コマンドで1回書き込み
- **状態リセット手順:** K250 の電源をOFFにし、M5Stack Gray のリセットボタンを押して起動する。`DebugCB=ON` に変更していたときは再起動で `OFF` に戻る。ボンド残存時は `u` 送信で `Idle`、30秒スキャン自動開始時はタイムアウト完了まで30秒待って `Idle` とする

```cpp
// Drop-in verification sketch for v0.6.0 state guards (overwrite examples/QuickStart/QuickStart.ino during test)
#ifdef USE_M5UNIFIED
#include <M5Unified.h>
#endif
#include <Arduino.h>
#include "BleKbdHost.h"

BleKbdHost keyboard;

struct PreBeginCheck {
    bool ran = false;
    bool passed = false;
    BleKbdHost::State preState = BleKbdHost::State::Idle;
    int preCount = -1;
    bool preHasBond = false;
    BleKbdHost::State postState = BleKbdHost::State::Idle;
    int postCount = -1;
} g_bootCheck;

bool g_useDebugCallback = false;

const char* stateToString(BleKbdHost::State st) {
    switch (st) {
        case BleKbdHost::State::Idle:             return "Idle";
        case BleKbdHost::State::WaitingReconnect: return "WaitingReconnect";
        case BleKbdHost::State::PairingScan:      return "PairingScan";
        case BleKbdHost::State::Connecting:       return "Connecting";
        case BleKbdHost::State::Connected:        return "Connected";
        default:                                  return "Unknown";
    }
}

const char* errorToString(BleKbdHost::Error err) {
    switch (err) {
        case BleKbdHost::Error::PairingTimeout:  return "PairingTimeout";
        case BleKbdHost::Error::ConnectFailed:   return "ConnectFailed";
        case BleKbdHost::Error::AuthFailed:      return "AuthFailed";
        case BleKbdHost::Error::NoHidService:    return "NoHidService";
        case BleKbdHost::Error::SubscribeFailed: return "SubscribeFailed";
        default:                                 return nullptr;
    }
}

void debugCallbackPrinter(const char* msg) {
    Serial.printf("[CB] %s\n", msg);
}

void printPairedDevices() {
    int count = keyboard.getPairedCount();
    Serial.printf("Saved keyboards (%d):\n", count);
    if (count == 0) {
        Serial.println("  (none)");
        return;
    }
    for (int i = 0; i < count; i++) {
        BleKbdHost::PairedDevice dev;
        if (keyboard.getPairedDevice(i, dev)) {
            const char* name = (dev.name[0] != '\0') ? dev.name : "(unknown)";
            Serial.printf("  %s %d: %s [%s]\n",
                          dev.connected ? "*" : "-",
                          i + 1,
                          name,
                          dev.address);
        }
    }
}

void printBootCheck() {
    Serial.printf("[SelfCheck] pre-begin(!started) guard: %s "
                  "(pre: state=%s, count=%d, hasBond=%d -> post-begin: state=%s, count=%d)\n",
                  g_bootCheck.passed ? "PASS" : "FAIL",
                  stateToString(g_bootCheck.preState),
                  g_bootCheck.preCount,
                  g_bootCheck.preHasBond ? 1 : 0,
                  stateToString(g_bootCheck.postState),
                  g_bootCheck.postCount);
}

void printState(BleKbdHost::State state) {
    switch (state) {
        case BleKbdHost::State::Idle:
            Serial.println("[State] Idle (Send 'p' to pair, '?' for test commands)");
            break;
        case BleKbdHost::State::WaitingReconnect:
            Serial.println("[State] WaitingReconnect (Send 'p' to pair new, 'u' to unpair)");
            break;
        case BleKbdHost::State::PairingScan:
            Serial.printf("[State] PairingScan (%lus)...\n",
                          (unsigned long)keyboard.getPairingRemainingSec());
            break;
        case BleKbdHost::State::Connecting:
            Serial.println("[State] Connecting...");
            break;
        case BleKbdHost::State::Connected:
            Serial.printf("[State] Connected to: %s (Send 'p' to pair new, 'u' to unpair)\n",
                          keyboard.getDeviceName());
            break;
    }

    const char* errStr = errorToString(keyboard.getLastError());
    if (errStr != nullptr) {
        Serial.printf("  [LastError] %s\n", errStr);
    }
}

void printHelp() {
    Serial.println("\n--- v0.6.0 State Guard Test Commands ---");
    Serial.println("  p : startPairing(30000)  [standard 30s scan]");
    Serial.println("  t : startPairing(10000)  [short 10s scan for quick timeout test]");
    Serial.println("  u : requestUnpair()");
    Serial.println("  c : cancelPairing()      [deprecated no-op check]");
    Serial.println("  1 : Burst 'uuu' in C++   [3x requestUnpair() back-to-back]");
    Serial.println("  2 : Burst 'up'  in C++   [requestUnpair() -> startPairing()]");
    Serial.println("  3 : Burst 'pu'  in C++   [startPairing()  -> requestUnpair()]");
    Serial.println("  d : Toggle setDebugLogCallback (default OFF = test ESP_LOGI path)");
    Serial.println("  i : Show current state, saved bonds, and pre-begin() check result");
    Serial.println("  ? : Show this help");
    Serial.println("----------------------------------------");
}

void setup() {
#ifdef USE_M5UNIFIED
    auto cfg = M5.config();
    M5.begin(cfg);
    M5.Display.setTextSize(M5.Display.width() < 200 ? 1 : 2);
    M5.Display.println("BleKbdHost v0.6.0");
    M5.Display.println("Guard Test\n");
    M5.Display.println("Serial 115200");
    M5.Display.println("Send '?' for help");
#endif

    Serial.begin(115200);
    delay(300);
    Serial.println("\n=== BleKbdHost v0.6.0 Guard Verification ===");

    // 1. Verify calls before begin() are safely ignored (!impl_->started)
    keyboard.startPairing(30000);
    keyboard.requestUnpair();
    g_bootCheck.ran = true;
    g_bootCheck.preState = keyboard.getState();
    g_bootCheck.preCount = keyboard.getPairedCount();
    g_bootCheck.preHasBond = keyboard.hasSavedBond();

    keyboard.setPasscodePairing(true);
    keyboard.begin("ESP32-BleHost");

    // Allow workerTask to run enterDefaultStandby() and verify no stale request leaked
    delay(120);
    g_bootCheck.postState = keyboard.getState();
    g_bootCheck.postCount = keyboard.getPairedCount();

    bool preOk = (g_bootCheck.preState == BleKbdHost::State::Idle) &&
                 (g_bootCheck.preCount == 0) &&
                 (!g_bootCheck.preHasBond);
    bool postOk = (g_bootCheck.postCount > 0)
                      ? (g_bootCheck.postState == BleKbdHost::State::WaitingReconnect)
                      : (g_bootCheck.postState == BleKbdHost::State::Idle);
    g_bootCheck.passed = preOk && postOk;

    printBootCheck();
    printPairedDevices();

    if (!keyboard.hasSavedBond()) {
        Serial.println("Starting 30-second pairing scan...");
        keyboard.startPairing(30000);
    }
}

void handleSerialCommand(char cmd) {
    switch (cmd) {
        case 'p':
        case 'P':
            Serial.println("[CMD] startPairing(30000)");
            keyboard.startPairing(30000);
            break;
        case 't':
        case 'T':
            Serial.println("[CMD] startPairing(10000) [short 10s]");
            keyboard.startPairing(10000);
            break;
        case 'u':
        case 'U':
            Serial.println("[CMD] requestUnpair()");
            keyboard.requestUnpair();
            break;
        case 'c':
        case 'C':
            Serial.println("[CMD] cancelPairing() [expect deprecated warning & no-op]");
            keyboard.cancelPairing();
            break;
        case '1':
            Serial.println("[CMD] C++ burst: requestUnpair() x3");
            keyboard.requestUnpair();
            keyboard.requestUnpair();
            keyboard.requestUnpair();
            break;
        case '2':
            Serial.println("[CMD] C++ burst: requestUnpair() -> startPairing(30000)");
            keyboard.requestUnpair();
            keyboard.startPairing(30000);
            break;
        case '3':
            Serial.println("[CMD] C++ burst: startPairing(30000) -> requestUnpair()");
            keyboard.startPairing(30000);
            keyboard.requestUnpair();
            break;
        case 'd':
        case 'D':
            g_useDebugCallback = !g_useDebugCallback;
            keyboard.setDebugLogCallback(g_useDebugCallback ? debugCallbackPrinter : nullptr);
            Serial.printf("[CMD] DebugLogCallback -> %s\n",
                          g_useDebugCallback ? "ON ([CB] prefix)" : "OFF (ESP_LOGI path)");
            break;
        case 'i':
        case 'I': {
            const char* errStr = errorToString(keyboard.getLastError());
            Serial.printf("\n[Info] State=%s, RemSec=%lu, LastError=%s, DebugCB=%s\n",
                          stateToString(keyboard.getState()),
                          (unsigned long)keyboard.getPairingRemainingSec(),
                          errStr ? errStr : "None",
                          g_useDebugCallback ? "ON" : "OFF");
            printBootCheck();
            printPairedDevices();
            break;
        }
        case '?':
        case 'h':
        case 'H':
            printHelp();
            break;
        default:
            break;
    }
}

void loop() {
    while (Serial.available() > 0) {
        char cmd = (char)Serial.read();
        if (cmd == '\r' || cmd == '\n') continue;
        handleSerialCommand(cmd);
    }

    BleKbdHost::State state;
    if (keyboard.pollStateChange(state)) {
        printState(state);
        if (state == BleKbdHost::State::Connected || state == BleKbdHost::State::Idle) {
            printPairedDevices();
        }
    }

    uint32_t passcode = 0;
    if (keyboard.pollPasscode(passcode)) {
        Serial.printf("  [Passcode] Type %06lu on your keyboard and press Enter\n",
                      (unsigned long)passcode);
    }

    BleKbdHost::KeyEvent ev;
    while (keyboard.pollEvent(ev)) {
        if (ev.ascii != 0) {
            Serial.print(ev.ascii);
        }
    }

    delay(10);
}

```

**ハーネス適用ビルド手順（M5Stack Gray）:**
```bash
# examples/QuickStart/QuickStart.ino に v0.6.0 Guard Verification スケッチを配置した状態で実行
PLATFORMIO_BUILD_FLAGS="-DBLE_KBD_HOST_DEBUG" pio run -e m5core_quickstart -t upload
```

### 開始状態: 起動直後（保存ボンド0件・K250 電源OFF）
| 結果  | ID  | 検証対象ロジック                                                           | 操作手順                                                                | 期待される結果                                                                                                                       |
| :-: | :-: | ------------------------------------------------------------------ | ------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
|  ○  | 2-1 | `cancelPairing()` の deprecated コンパイル警告                             | 上記 `pio run -e m5core_quickstart` のビルドログを確認する                       | `cancelPairing()` 呼び出し箇所に対して `-Wdeprecated-declarations` 警告（`Has no effect. Wait for PairingScan to time out instead.`）が出力される |
|  ○  | 2-2 | `begin()` 実行前（`!started`）の `startPairing()` / `requestUnpair()` 無視 | M5Stack Gray 起動後にシリアルから `i` を1回送信し、`setup()` 冒頭で実行されたセルフチェック結果を確認する | `[SelfCheck] pre-begin(!started) guard: PASS (pre: state=Idle, count=0, hasBond=0 ...)` が出力され、`begin()` 前の要求がワーカーへ漏れていない      |
|  ○  | 2-3 | `CORE_DEBUG_LEVEL` 引き上げと `ESP_LOGI` デフォルト出力経路                      | 起動直後（`DebugCB=OFF` 状態）のシリアル出力ログ形式を確認する                              | `[NVS]` および `[BLE]` の内部ログが `ESP_LOGI` 形式（タグ `BleKbdHost` 付き Info レベル出力）でシリアルに出力されている                                          |
|  ○  | 2-4 | `setDebugLogCallback` 有効時の出力先切り替え                                  | `Idle` 状態でシリアルから `d` を1回送信して `DebugCB -> ON` に切り替え、続けて `u` を1回送信する  | `[CB] [BLE] requestUnpair() ignored while in Idle` のように `[CB]` プレフィックス付きでコールバック出力され、`ESP_LOGI` 側の二重出力が発生しない                   |

### 開始状態: PairingScan（保存ボンド0件・`p` 送信から5秒以内・K250 電源OFF）
| 結果  | ID  | 検証対象ロジック                               | 操作手順                                                                          | 期待される結果                                                                                             |
| :-: | :-: | -------------------------------------- | ----------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------- |
|  ○  | 2-5 | `startPairing()` の `PairingScan` 状態ガード | `PairingScan` 中（残り25秒以下になった時点）にシリアルから `p` を1回送信し、直後に `i` で残り秒数（`RemSec`）を確認する | `[BLE] startPairing() ignored while in PairingScan` が出力され、`RemSec` が30秒にリセットされずカウントダウンがそのまま継続する     |
|  ○  | 2-6 | `cancelPairing()` の実行時警告と無作用（no-op）確認  | `PairingScan` 中（残り20秒以上）にシリアルから `c` を1回送信し、直後に `i` で状態を確認する                   | `cancelPairing() is deprecated and has no effect.` の警告ログが出力され、スキャンが停止せず `State=PairingScan` のまま継続する |

### 開始状態: Connecting（保存ボンド0件・K250 パスコード6桁表示中の入力待ち状態）
| 結果  | ID  | 検証対象ロジック                                      | 操作手順                                                                                      | 期待される結果                                                                                                        |
| :-: | :-: | --------------------------------------------- | ----------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------- |
|  ○  | 2-7 | `startPairing()` の `Connecting` 状態ガード（リンク非切断） | K250 のパスコード入力待ち（`Connecting`）中にシリアルから `p` を1回送信し、2秒後に表示中の正しい6桁パスコードを K250 で入力して Enter を押す | `p` 送信時に `[BLE] startPairing() ignored while in Connecting` が出力されて `abort` 切断が発生せず、パスコード入力後に `Connected` へ遷移する |

### 開始状態: Connected（保存ボンド1件・K250 接続完了状態）
| 結果  | ID  | 検証対象ロジック                                                          | 操作手順                                                                                               | 期待される結果                                                                                                                                       |
| :-: | :-: | ----------------------------------------------------------------- | -------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------- |
|  ○  | 2-8 | `startPairing()` 処理中の後続 `requestUnpair()` 排他（`commandInProgress`） | K250 が `Connected` の状態で、シリアルから `3`（C++ 連続呼び出し: `startPairing(30000)` 直後に `requestUnpair()`）を1回送信する | 先行 `startPairing()` が切断同期を実行している間に後続が `[BLE] requestUnpair() ignored (request already in progress)` で弾かれ、切断完了後にボンドを保持したまま `PairingScan` に遷移する |

### 開始状態: WaitingReconnect（保存ボンド1件・K250 電源OFF状態）
| 結果  |  ID  | 検証対象ロジック                                                          | 操作手順                                                                                                                   | 期待される結果                                                                                                                                             |
| :-: | :--: | ----------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------- |
|  ○  | 2-9  | `requestUnpair()` 3連打時の排他と完了後の `commandInProgress` 解放             | `WaitingReconnect` 状態でシリアルから `1`（C++ 連続呼び出し: `requestUnpair()` 3連打）を1回送信し、`[State] Idle` 遷移後に続けて `t`（10秒スキャン）を1回送信する   | 1回目の `requestUnpair()` のみ実行され、2・3回目は `[BLE] requestUnpair() ignored (request already in progress)` で弾かれ、`Idle` 遷移後の `t` が正常に受理されて `PairingScan` へ入る |
|  ○  | 2-10 | `requestUnpair()` 処理中の後続 `startPairing()` 排他（`commandInProgress`） | K250 を再ペアリングして電源OFFにし、`WaitingReconnect` 状態でシリアルから `2`（C++ 連続呼び出し: `requestUnpair()` 直後に `startPairing(30000)`）を1回送信する | 先行 `requestUnpair()` の完了待ち（100ms 待機区間）中に後続が `[BLE] startPairing() ignored (request already in progress)` で弾かれ、最終的に `PairingScan` へ入らず `Idle` で停止する  |

---

## 3. 接続異常系・無応答リンク切断同期（モック対向機検証＋標準コード復元）
- **確認目的:** 市販キーボードでは再現できない接続失敗・異常GATT構成・無応答消失リンクを AtomS3R ダミーペリフェラルで再現し、`connectToTarget()` の全異常分岐と、無応答リンクに対する `disconnectConnectedLink()` の同期切断・正常復帰を確認する
- **共通前提:** ホスト機=M5Stack Gray（セクション2のハーネスビルドをそのまま継続使用・再書き込み不要） / ダミー対向機=AtomS3R（下記モックスケッチを1回書き込み、AtomS3R の画面ボタン押下で Mode 1〜4 を切替）
- **状態リセット手順:** AtomS3R を対象テストの Mode に切り替える（画面表示で確認）。M5Stack Gray 側はシリアルから `i` で状態確認し、ボンドがあるときは `u` で削除、`PairingScan` 中はタイムアウト完了を待って `[State] Idle`（`Saved keyboards (0)`）にする

**AtomS3R ダミーペリフェラル用コード（検証時のみ `examples/QuickStart/QuickStart.ino` に一時配置して `pio run -e atoms3r_quickstart -t upload` で AtomS3R へ書き込む）:**
```cpp
#include <M5Unified.h>
#include <Preferences.h>
#include <NimBLEDevice.h>
#include <esp_sleep.h>

Preferences prefs;
NimBLEServer* pServer = nullptr;
uint8_t g_mode = 1; // 1:ConnFail, 2:NoHID, 3:SubFail, 4:SilentDrop
bool g_paramUpdated = false;

void drawMode(const char* sub) {
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setCursor(4, 8);
    M5.Display.setTextSize(2);
    M5.Display.setTextColor(TFT_YELLOW);
    M5.Display.printf("MODE %u\n", g_mode);
    M5.Display.setTextSize(1);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.printf("\n%s\n\nBtnA: Next Mode", sub);
}

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);
    prefs.begin("mockhid", false);
    g_mode = prefs.getUChar("mode", 1);
    if (g_mode < 1 || g_mode > 4) g_mode = 1;

    NimBLEDevice::init("AtomDummy");
    NimBLEDevice::deleteAllBonds();
    NimBLEDevice::setSecurityAuth(true, false, true);

    pServer = NimBLEDevice::createServer();

    if (g_mode == 1) {
        drawMode("ConnFail\n(Non-Connectable)");
    } else if (g_mode == 2) {
        NimBLEService* pBat = pServer->createService((uint16_t)0x180F);
        pBat->start();
        drawMode("NoHidService\n(No 0x1812 GATT)");
    } else if (g_mode == 3) {
        NimBLEService* pHid = pServer->createService((uint16_t)0x1812);
        pHid->createCharacteristic((uint16_t)0x2A4D, NIMBLE_PROPERTY::READ); // No NOTIFY
        pHid->start();
        drawMode("SubscribeFailed\n(No Notify Char)");
    } else {
        NimBLEService* pHid = pServer->createService((uint16_t)0x1812);
        pHid->createCharacteristic((uint16_t)0x2A4D,
                                   NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
        pHid->start();
        drawMode("SilentDrop\n(Connect -> Hold\n BtnA 1.5s:RF OFF)");
    }

    NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
    NimBLEAdvertisementData advData;
    advData.setFlags(0x06);
    advData.setName("AtomDummy");
    NimBLEAdvertisementData scanData;
    scanData.addServiceUUID(NimBLEUUID((uint16_t)0x1812));

    pAdv->setAdvertisementData(advData);
    pAdv->setScanResponseData(scanData);
    pAdv->setConnectableMode(g_mode == 1 ? BLE_GAP_CONN_MODE_NON : BLE_GAP_CONN_MODE_UND);
    pAdv->start();
}

void loop() {
    M5.update();
    if (g_mode == 4 && pServer->getConnectedCount() > 0) {
        if (!g_paramUpdated) {
            delay(400);
            auto peers = pServer->getPeerDevices();
            if (!peers.empty()) {
                // Request Latency=0, SupervisionTimeout=1000 (10000ms)
                pServer->updateConnParams(peers[0], 24, 40, 0, 1000);
                g_paramUpdated = true;
                drawMode("CONNECTED (10s TO)\nHold BtnA 1.5s\nto kill RF!");
            }
        }
        if (M5.BtnA.pressedFor(1500)) {
            M5.Display.fillScreen(TFT_RED);
            M5.Display.setCursor(4, 20);
            M5.Display.print("RF OFF (DeepSleep)\nSend 'u' on Host!");
            delay(50);
            esp_deep_sleep_start(); // Instant RF power-off without LL_TERMINATE_IND
        }
        return;
    }

    if (M5.BtnA.wasReleased()) {
        uint8_t next = (g_mode % 4) + 1;
        prefs.putUChar("mode", next);
        ESP.restart();
    }
    delay(20);
}
```

### 開始状態: Idle（保存ボンド0件・M5Stack Gray 待機中）
| 結果  | ID  | 検証対象ロジック                                                        | 操作手順                                                                                                               | 期待される結果                                                                                                                                                                  |
| :-: | :-: | --------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
|  ○  | 3-1 | `connect()` 失敗時の `sessionActive` 解除と `ConnectFailed` 記録         | AtomS3R を `MODE 1 (ConnFail)` に設定して起動させた状態で、M5Stack Gray のシリアルから `t`（10秒スキャン）を送信し、スキャン終了後に `i` を送信する               | M5Stack Gray が `AtomDummy` を検出して `Connecting` に入り、約6秒の接続タイムアウトで `[BLE] connect() failed` となり、`sessionActive` が残存せずスキャン終了後に `State=Idle` かつ `LastError=ConnectFailed` となる |
|  ○  | 3-2 | HIDサービス欠落時の `NoHidService` 記録と `disconnectConnectedLink()` 切断同期 | AtomS3R のボタンを1回押して `MODE 2 (NoHidService)` に切り替え、M5Stack Gray のシリアルから `t`（10秒スキャン）を送信する                            | リンク確立後に `[HID] Service 0x1812 not found; disconnecting` と `[BLE] Disconnected` が順に出力されて同期切断が完了し、1秒後に `PairingScan` が再開して `getLastError()` が `NoHidService` となる           |
|  ○  | 3-3 | Notify特性0件時の `SubscribeFailed` 記録・切断同期・仮ボンド削除                   | AtomS3R のボタンを1回押して `MODE 3 (SubscribeFailed)` に切り替え、M5Stack Gray（`Idle`）のシリアルから `t`（10秒スキャン）を送信し、10秒経過後に `i` を送信する | 暗号化後に `Subscribed=0` で `[BLE] Disconnected` の切断完了を待ってから仮ボンドが削除され、10秒終了後の `i` で `Saved keyboards (0)` かつ `State=Idle`（ボンド残存なし）となる                                         |
|  ○  | 3-4 | `MODE 4` ダミー機への接続と `SilentDrop` 試験準備（3-5 の事前確認） | AtomS3R のボタンを1回押して `MODE 4 (SilentDrop)` に切り替え、M5Stack Gray（`Idle`）のシリアルから `p` を送信して接続させる | `[State] Connected to: AtomDummy` に遷移し、`[BLE] ConnParams Req: ... -> Accepted` がログ出力され、AtomS3R 画面に `CONNECTED (10s TO)` と表示される |
 
### 開始状態: Connected（AtomS3R `MODE 4` 接続完了・`SilentDrop` 待機状態）
| 結果  | ID  | 検証対象ロジック                                                            | 操作手順                                                                                                                         | 期待される結果                                                                                                                                                                                                                                  |
| :-: | :-: | ------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
|  ○  | 3-5 | 対向機無応答消失時の `requestUnpair()` 受理と `disconnectConnectedLink()` による同期切断・正常復帰 | AtomS3R の画面ボタンを1.5秒長押しして赤画面 `RF OFF (DeepSleep)` に遷移させた後、2〜5秒以内に M5Stack Gray のシリアルから `u` を1回送信する（試験後は AtomS3R 側面リセットボタンで復帰） | `[BLE] Unpairing all saved keyboards...` 出力後、`[WARN] disconnectConnectedLink() timed out` を出さずに `[BLE] Disconnected`（`reason` の種別および所要時間は問わない）の完了まで待機してから `[BLE] Unpaired 1 managed keyboard bond(s)` が出力され、`Idle`（`Saved keyboards (0)`）へ正常復帰する |

> **3-5 に関する補足（v0.6.0 スコープ外・次バージョン検討事項）:**
> 実機検証により、(1) 対向機無応答時の `disconnect()` は下層 BLE スタック側の短いタイムアウトで早期に `onDisconnect()` が返ること、(2) `onConnParamsUpdateRequest()` で `Accepted` と応答してもホスト側で接続パラメータ更新を適用していないこと、の2点が確認された。いずれも v0.6.0 の変化点に起因するリグレッションではなく、また同期切断（`onDisconnect()` 完了後にボンド削除へ進む順序保証）も維持されているため、v0.6.0 では待ち時間・切断理由コードを評価対象外とし、両項目は次バージョン以降の改善課題として切り分ける。

### 標準コードへの復元・再ビルド確認（ハーネス / モック検証完了後に実施）
- [x] `git checkout -- examples/QuickStart/QuickStart.ino` を実行し、差し替えたスケッチをリポジトリ標準コードへ復元する
- [x] `git status` を実行し、`BleKbdHost.cpp` 以外に差分が残っていないことを確認する
- [x] `pio run -e m5core_quickstart -t upload`（環境変数 `PLATFORMIO_BUILD_FLAGS` なし）を実行し、M5Stack Gray が標準コードでビルド・起動することを確認する
- [x] `pio run -e atoms3r_quickstart -t upload` を実行し、AtomS3R が標準の `QuickStart` ファームウェアへ復元されて起動することを確認する

---

## 4. 単体テスト / コードレビュー確認（手動再現困難な分岐）
| 結果 | ID | 対象箇所（関数・条件） | 確認観点 | 妥当性判定基準 |
| :---: | :---: | --- | --- | --- |
| PASS | 4-1 | `BleKbdHost::startPairing()`（L1343-L1363） | 1段目の状態判定通過から `commandInProgress.exchange(true)` 取得までの極小窓でワーカーが `PairingScan` / `Connecting` へ遷移したときのロールバック | `commandInProgress` を `false` に戻してから `return` しており、以降のコマンドがロックされたまま残らないこと |
| PASS | 4-2 | `BleKbdHost::requestUnpair()`（L1370-L1389） | 1段目の状態判定通過から `commandInProgress.exchange(true)` 取得までの極小窓で状態が `Idle` / `Connecting` 等へ遷移したときのロールバック | `commandInProgress` を `false` に戻してから `return` しており、以降のコマンドがロックされたまま残らないこと |
| PASS | 4-3 | `Impl::disconnectConnectedLink()`（L441-L471） | 切断待機ループが `xSemaphoreTake(wakeSem, ...)` でセマフォを消費した間に別スレッドから `pairRequested` / `unpairRequested` がセットされたときの起床制御 | 関数末尾で両フラグを `memory_order_acquire` で検査し、保留があれば `notifyWorker()` を再発行して最大500msのポーリング遅延を防いでいること |
| PASS | 4-4 | `Impl::disconnectConnectedLink()`（L430-L455） | NimBLE スタック異常等で Supervision Timeout + 500ms（1500〜33000ms）経過しても `onDisconnect()` が来ないときのデッドロック防止 | 符号付き差分 `remTicks <= 0` で Tick ラップアラウンドに安全にタイムアウト判定し、`[WARN]` ログ出力後に `sessionActive` を `false` へ強制解除してループを抜けること |
| PASS | 4-5 | `Impl::connectToTarget()`（L709-L720） / `Impl::onDisconnect()`（L619-L621） | `connect()` 復帰直前の即時切断（RPA の `toBaseAddress()` 再試行時を含む）における `sessionActive` 取りこぼし防止およびメモリ可視性 | 両 `connect()` 呼び出し前に `disconnectedFlag=false` -> `sessionActive=true` を先行セットし、`onDisconnect()` では `disconnectedFlag(true, release)` -> `sessionActive(false, release)` の順で更新して待機側の `acquire` 観測時に `disconnectedFlag` 吸収が成立すること |
| PASS | 4-6 | `Impl::connectToTarget()`（L723-L726, L762-L765） / `Impl::workerTask()`（L1242-L1245） | `cancelPairRequested` 廃止に伴う、`ConnectFailed` / `AuthFailed` 記録時およびリトライ待機スキップ時の保留コマンド判定 | 削除された `cancelPairRequested` への参照が残っておらず、`unpairRequested` と `pairRequested` のみを参照する一貫した条件になっていること |

### コードレビュー判定根拠（4-1〜4-6）
- **4-1 (`startPairing` 2段目状態再チェック):** L1350 の `commandInProgress.exchange(true, acq_rel)` 取得直後に L1354-L1359 で `getState()` を再確認し、`PairingScan` または `Connecting` に遷移していた場合は L1356 で `commandInProgress.store(false, release)` を実行してから `return` している。受理された要求は `workerTask` L1219 で解放されるためロック残留は生じない。
- **4-2 (`requestUnpair` 2段目状態再チェック):** L1377 の `commandInProgress.exchange(true, acq_rel)` 取得直後に L1381-L1386 で `WaitingReconnect` / `Connected` 以外へ遷移していないか再確認し、遷移していた場合は L1383 で `commandInProgress.store(false, release)` を実行してロールバックしている。受理された要求は `workerTask` L1211 で解放される。
- **4-3 (`disconnectConnectedLink` 末尾の再通知):** L441 および L452 の `xSemaphoreTake` が切断待機中に到着した `wakeSem` を消費し得るのに対し、関数末尾 L468-L471 で `unpairRequested` / `pairRequested` を `acquire` 読み込みし、保留があれば `notifyWorker()` を再発行している。
- **4-4 (`disconnectConnectedLink` 待機上限とラップアラウンド):** L434 で `uint32_t` 拡張計算後に最大 `33000U` ms へクランプしており、`deadline - xTaskGetTickCount()` を `int32_t` にキャストした `remTicks <= 0`（L446-L447）で Tick カウンタ一周時にも安全にタイムアウト判定し、`sessionActive` を `false` に戻して `break` している。
- **4-5 (`sessionActive` / `disconnectedFlag` 更新順序):** 初回 `connect(addr)`（L709-L711）と `connect(toBaseAddress(addr))` 再試行（L714-L716）の両方の直前で `disconnectedFlag=false` -> `sessionActive=true` を先行セットし、失敗時は L719 で `false` に戻している。`onDisconnect()` 側は L619 `disconnectedFlag.store(true, release)` -> L620 `sessionActive.store(false, release)` の順で書き込むため、待機側が `sessionActive == false` を `acquire` 観測した時点で `disconnectedFlag` の可視性が成り立ち、L457 の `exchange(false)` と L464 の 10ms yield が実行される。
- **4-6 (`cancelPairRequested` 廃止後のエラー抑止条件):** `cancelPairRequested` メンバおよび参照はすべて削除され、`ConnectFailed`（L723-L726）、`AuthFailed`（L762-L765）、リトライ待機スキップ（L1242-L1245）のいずれも `unpairRequested` と `pairRequested` の2フラグ判定に統一されている。


# サンプル差分テスト



**Target:** v0.5.2 -> v0.6.0（全8サンプル差分適用版） **Environments:** ホスト実機A=M5Stack Gray（`QuickStart` / `ScreenWithoutTouch` / `KeyReleaseEvents`）、ホスト実機B=M5Stack Core2（`M5Core2_Basic` / `M5Core2_KeyInspector` / `M5_TypingBench`）、ホスト実機C=AtomS3R（ESP-IDF `esp32s3`: `idf_quickstart` / `idf_shared_stack`）、対向キーボード実機=KEY PALETTO（Just Works）、ビルド環境=PlatformIO（Arduino）および ESP-IDF（v5.5系） **Scope:**
  

- 全8サンプルからの非推奨 `cancelPairing()` 呼び出し削除
    
- シリアル・コンソール系5サンプルにおける `p`・`u` コマンドの状態ガードとステータスメッセージ整合
    
- `M5Core2_Basic` における `BtnC` 1.5秒長押しアンペアリングの状態ガードとワンショット化
    
- `M5Core2_KeyInspector` における既存状態ガード下でのペアリング・アンペアリング回帰確認
    
- `M5_TypingBench` における `actionStartPairing()` への改名と無効状態での `resetSession()` 抑止
    

**推奨実施順:** 1. 標準ビルド確認 -> 2. 実機手動テスト（M5Stack Gray 3種 -> M5Stack Core2 3種 -> AtomS3R 2種） -> 3. ハーネス/モック検証（本シートではハーネス不使用） -> 4. コードレビュー確認
  

## 0. ビルド・パッケージ整合性確認（標準コード）

**確認目的:** リポジトリ標準状態での全サンプルのビルド成功および `cancelPairing()` 参照残存がないことの確認
  

- [x] `git grep "cancelPairing" examples/ idf_examples/` を実行し、一致行が0件であることを確認する
    
- [x] `examples/QuickStart/QuickStart.ino` と `docs/getting-started.md` 内の埋め込みコードブロックに差分がないことを確認する
    
- [x] PlatformIO 全環境一括ビルド（`sh scripts/build_all.sh`）が警告・エラーなくすべて `SUCCESS` になること
    
- [x] ESP-IDF 全環境一括ビルド（`./scripts/build_idf.sh`）が警告・エラーなくすべて `SUCCESS` になること
    

## 1. QuickStart（M5Stack Gray / 実機手動）

**確認目的:** `examples/QuickStart` において、`p`・`u` コマンドの状態ガード表示、ペアリング疎通、および同期切断アンペアリングが仕様通り動作することを確認する **共通前提:** 機材=M5Stack Gray + KEY PALETTO / ビルド=標準コード（`pio run -e m5core_quickstart -t upload`、シリアルモニタ 115200 bps） **状態リセット手順:** KEY PALETTO の電源をOFFにして M5Stack Gray を再起動する。各開始状態への移行は次の手順で行う。`PairingScan`: 保存ボンド0件での起動直後（自動スキャン開始から10秒以内）とする（ボンド残存時は `WaitingReconnect` で `u` 送信後に `Idle` で `p` を送信）。`Connected`: `PairingScan` 中に KEY PALETTO の電源をONにしてペアリングモードへ入れ接続を完了させる。`Idle`: `Connected` で `u` を送信（ボンド0件の `PairingScan` 中は30秒経過を待機）して遷移させる。
  

### 開始状態: PairingScan（保存ボンド0件・30秒スキャン開始から10秒以内・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**                   | **操作手順**                                          | **期待される結果**                                                                               |
| ------ | ------ | ------------------------------ | ------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| ○      | 1-1    | `PairingScan` 中の `p` コマンド拒否ガード | シリアルモニタから `p` を1回送信する                             | `Pairing already in progress; wait for timeout.` が出力され、`PairingScan` が中断されず継続する           |
| ○      | 1-2    | `PairingScan` 中の `u` コマンド拒否ガード | シリアルモニタから `u` を1回送信する                             | `Unpair is only available while Connected or WaitingReconnect.` が出力され、`PairingScan` が継続する |
| ○      | 1-3    | `PairingScan` からの新規ペアリング接続     | スキャン残り15秒以上の時点で KEY PALETTO の電源をONにしてペアリングモードへ入れる | `[State] Connected to:` と `Saved keyboards (1):` がシリアル出力される<br>                           |

### 開始状態: Connected（保存ボンド1件・KEY PALETTO 接続完了状態）

| **結果** | **ID** | **検証対象ロジック**                    | **操作手順**                  | **期待される結果**                                                                                           |
| ------ | ------ | ------------------------------- | ------------------------- | ----------------------------------------------------------------------------------------------------- |
| ○      | 1-4    | `Connected` でのキー入力疎通            | KEY PALETTO の `a` キーを1回押す | シリアルモニタに `a` が1文字出力される                                                                                |
| ○      | 1-5    | `Connected` からの `u` コマンド受理と切断同期 | シリアルモニタから `u` を1回送信する     | `Unpairing all saved keyboards...` が出力され、リンク切断完了後に `[State] Idle` と `Saved keyboards (0):` が出力される<br> |

### 開始状態: Idle（保存ボンド0件・スキャン停止状態・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**            | **操作手順**              | **期待される結果**                                                                               |
| ------ | ------ | ----------------------- | --------------------- | ----------------------------------------------------------------------------------------- |
| ○      | 1-6    | `Idle` 中の `u` コマンド拒否ガード | シリアルモニタから `u` を1回送信する | `Unpair is only available while Connected or WaitingReconnect.` が出力され、状態が `Idle` のまま変化しない |
| ○      | 1-7    | `Idle` からの `p` コマンド受理   | シリアルモニタから `p` を1回送信する | `Starting 30-second pairing scan...` に続いて `[State] PairingScan` が出力される<br>                |

## 2. ScreenWithoutTouch（M5Stack Gray / 実機手動）

**確認目的:** `examples/ScreenWithoutTouch` において、`p`・`u` コマンドの状態ガード表示、画面ステータスバッジ更新、文字描画、および同期切断アンペアリングが仕様通り動作することを確認する **共通前提:** 機材=M5Stack Gray + KEY PALETTO / ビルド=標準コード（`pio run -e m5core_screen_without_touch -t upload`、シリアルモニタ 115200 bps） **状態リセット手順:** KEY PALETTO の電源をOFFにして M5Stack Gray を再起動する。各開始状態への移行は次の手順で行う。`PairingScan`: ボンド残存時は `WaitingReconnect` で `u` を送信して `Idle` へ戻した上で `p` を送信し、スキャン開始から10秒以内とする。`Connected`: `PairingScan` 中に KEY PALETTO の電源をONにしてペアリングモードへ入れ接続を完了させる。`Idle`: `Connected` で `u` を送信（ボンド0件の `PairingScan` 中は30秒経過を待機）して遷移させる。
  

### 開始状態: PairingScan（保存ボンド0件・左上バッジ橙色・30秒スキャン開始から10秒以内・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**                   | **操作手順**                                          | **期待される結果**                                                                                |
| ------ | ------ | ------------------------------ | ------------------------------------------------- | ------------------------------------------------------------------------------------------ |
| ○      | 2-1    | `PairingScan` 中の `p` コマンド拒否ガード | シリアルモニタから `p` を1回送信する                             | `Pairing already in progress; wait for timeout.` が出力され、左上バッジが橙色のままスキャンが継続する                |
| ○      | 2-2    | `PairingScan` 中の `u` コマンド拒否ガード | シリアルモニタから `u` を1回送信する                             | `Unpair is only available while Connected or WaitingReconnect.` が出力され、左上バッジが橙色のままスキャンが継続する |
| ○      | 2-3    | `PairingScan` からの新規接続とバッジ更新    | スキャン残り15秒以上の時点で KEY PALETTO の電源をONにしてペアリングモードへ入れる | `[State] Connected to:` がシリアル出力され、画面左上のバッジが緑色に変化する<br>                                     |

### 開始状態: Connected（保存ボンド1件・左上バッジ緑色・KEY PALETTO 接続完了状態）

| **結果** | **ID** | **検証対象ロジック**                    | **操作手順**                  | **期待される結果**                                                                              |
| ------ | ------ | ------------------------------- | ------------------------- | ---------------------------------------------------------------------------------------- |
| ○      | 2-4    | `Connected` での画面文字描画疎通          | KEY PALETTO の `a` キーを1回押す | M5Stack Gray の画面に `a` が1文字表示される                                                          |
| ○      | 2-5    | `Connected` からの `u` コマンド受理と切断同期 | シリアルモニタから `u` を1回送信する     | `Unpairing all saved keyboards...` がシリアル出力され、切断完了後に `[State] Idle` となり左上バッジが薄灰色に変化する<br> |

### 開始状態: Idle（保存ボンド0件・左上バッジ薄灰色・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**            | **操作手順**              | **期待される結果**                                                                             |
| ------ | ------ | ----------------------- | --------------------- | --------------------------------------------------------------------------------------- |
| ○      | 2-6    | `Idle` 中の `u` コマンド拒否ガード | シリアルモニタから `u` を1回送信する | `Unpair is only available while Connected or WaitingReconnect.` が出力され、左上バッジが薄灰色のまま変化しない |
| ○      | 2-7    | `Idle` からの `p` コマンド受理   | シリアルモニタから `p` を1回送信する | `Starting 30-second pairing scan...` がシリアル出力され、左上バッジが橙色に変化する<br>                        |

## 3. KeyReleaseEvents（M5Stack Gray / 実機手動）

**確認目的:** `examples/KeyReleaseEvents` において、`p`・`u` コマンドの状態ガード表示、押下・解放イベント出力、および同期切断アンペアリングが仕様通り動作することを確認する **共通前提:** 機材=M5Stack Gray + KEY PALETTO / ビルド=標準コード（`examples/KeyReleaseEvents/KeyReleaseEvents.ino` を M5Stack Gray 用環境で書き込み、シリアルモニタ 115200 bps） **状態リセット手順:** KEY PALETTO の電源をOFFにして M5Stack Gray を再起動する（起動後1秒の待機を経て初期化される）。各開始状態への移行はセクション1と同じ手順で行う。
  

### 開始状態: PairingScan（保存ボンド0件・30秒スキャン開始から10秒以内・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**                   | **操作手順**                                          | **期待される結果**                                                                                     |
| ------ | ------ | ------------------------------ | ------------------------------------------------- | ----------------------------------------------------------------------------------------------- |
| ○      | 3-1    | `PairingScan` 中の `p` コマンド拒否ガード | シリアルモニタから `p` を1回送信する                             | `Pairing already in progress; wait for timeout.` が出力され、`PairingScan` が継続する                      |
| ○      | 3-2    | `PairingScan` 中の `u` コマンド拒否ガード | シリアルモニタから `u` を1回送信する                             | `[Cmd] Unpair is only available while Connected or WaitingReconnect.` が出力され、`PairingScan` が継続する |
| ○      | 3-3    | `PairingScan` からの新規ペアリング接続     | スキャン残り15秒以上の時点で KEY PALETTO の電源をONにしてペアリングモードへ入れる | `[State] Connected to:` と `(Saved: 1)` がシリアル出力される<br>                                           |

### 開始状態: Connected（保存ボンド1件・`KeyReleaseEvents=ENABLED`・KEY PALETTO 接続完了状態）

| **結果** | **ID** | **検証対象ロジック**                    | **操作手順**                     | **期待される結果**                                                                                |
| ------ | ------ | ------------------------------- | ---------------------------- | ------------------------------------------------------------------------------------------ |
| ○      | 3-4    | `Connected` での押下・解放イベント疎通       | KEY PALETTO の `a` キーを1回押して離す | `[DOWN] key=0x04` と `[UP ] key=0x04` が順に出力され、末尾表示が `Held: (none)` となる                      |
| ○      | 3-5    | `Connected` からの `u` コマンド受理と切断同期 | シリアルモニタから `u` を1回送信する        | `[Cmd] Unpairing all saved keyboards...` が出力され、切断完了後に `[State] Idle (Saved: 0)` が出力される<br> |

### 開始状態: Idle（保存ボンド0件・スキャン停止状態・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**            | **操作手順**              | **期待される結果**                                                                                 |
| ------ | ------ | ----------------------- | --------------------- | ------------------------------------------------------------------------------------------- |
| ○      | 3-6    | `Idle` 中の `u` コマンド拒否ガード | シリアルモニタから `u` を1回送信する | `[Cmd] Unpair is only available while Connected or WaitingReconnect.` が出力され、`Idle` のまま変化しない |
| ○      | 3-7    | `Idle` からの `p` コマンド受理   | シリアルモニタから `p` を1回送信する | `Starting 30-second pairing scan...` に続いて `[State] PairingScan` が出力される<br>                  |

## 4. M5Core2_Basic（M5Stack Core2 / 実機手動）

**確認目的:** `examples/M5Core2_Basic` において、上部ステータスバータップによるペアリング開始ガードと、`BtnC` 1.5秒長押しアンペアリングの状態ガード・ワンショット動作を確認する **共通前提:** 機材=M5Stack Core2 + KEY PALETTO / ビルド=標準コード（`examples/M5Core2_Basic/M5Core2_Basic.ino` を M5Stack Core2 用環境で書き込み） **状態リセット手順:** KEY PALETTO の電源をOFFにして M5Stack Core2 を再起動する。ボンド残存で `KB: STANDBY` 起動となった際は `BtnC` を2秒間長押しして `Idle`（`KB: NONE [TAP TO PAIR]`）へ戻す。`PairingScan` へは `Idle` で上部バーをタップして遷移し、`Connected` へは `PairingScan` 中に KEY PALETTO をペアリングモードへ入れて遷移させる。
  

### 開始状態: Idle（保存ボンド0件・上部バー `KB: NONE [TAP TO PAIR]`・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**               | **操作手順**                       | **期待される結果**                                              |
| ------ | ------ | -------------------------- | ------------------------------ | -------------------------------------------------------- |
| ○      | 4-1    | `Idle` 中の `BtnC` 長押し拒否ガード  | 画面下ベゼル右の `BtnC` を2秒間押し続けてから離す  | アンペアリングが発火せず、上部バーが `KB: NONE [TAP TO PAIR]` のまま変化しない     |
| ○      | 4-2    | `Idle` からの上部バータップによるスキャン開始 | 画面上部のステータスバー（`y < 30`）を1回タップする | 上部バーが橙色の `PAIRING (30s)...` に変化し、`PairingScan` に遷移する<br> |

### 開始状態: PairingScan（保存ボンド0件・上部バー橙色・残り25秒以下でカウントダウン中・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**                     | **操作手順**                                          | **期待される結果**                                                          |
| ------ | ------ | -------------------------------- | ------------------------------------------------- | -------------------------------------------------------------------- |
| ○      | 4-3    | `PairingScan` 中の上部バー再タップ無視       | 残り秒数が25秒以下になった時点で画面上部のステータスバーを1回タップする             | 残り秒数が30秒にリセットされず、そのままカウントダウンが継続する                                    |
| ○      | 4-4    | `PairingScan` 中の `BtnC` 長押し拒否ガード | `BtnC` を2秒間押し続けてから離す                              | スキャンが中断されず、`PAIRING` カウントダウンが継続する                                    |
| ○      | 4-5    | `PairingScan` からの新規ペアリング接続       | スキャン残り15秒以上の時点で KEY PALETTO の電源をONにしてペアリングモードへ入れる | 上部バーが濃緑色の `KB: <デバイス名>` に変化し、下部パネルに `SAVED KEYBOARDS (1)` が表示される<br> |

### 開始状態: Connected（保存ボンド1件・KEY PALETTO 接続完了状態）

| **結果** | **ID** | **検証対象ロジック**                           | **操作手順**                  | **期待される結果**                                                                                        |
| ------ | ------ | -------------------------------------- | ------------------------- | -------------------------------------------------------------------------------------------------- |
| ○      | 4-6    | `Connected` での画面文字描画疎通                 | KEY PALETTO の `a` キーを1回押す | 画面中央のスクロール領域に `a` が1文字表示される                                                                        |
| ○      | 4-7    | `Connected` での `BtnC` 長押しワンショットアンペアリング | `BtnC` を3秒間押し続けてから離す      | 押下1.5秒時点で1回だけアンペアリングが実行され、切断完了後に上部バーが `KB: NONE [TAP TO PAIR]`、下部が `SAVED KEYBOARDS (0)` に遷移する<br> |

## 5. M5Core2_KeyInspector（M5Stack Core2 / 実機手動）

**確認目的:** `examples/M5Core2_KeyInspector` において、v0.6.0 本体と組み合わせた状態ガード・インスペクタ描画・`BtnC` 長押しアンペアリングの回帰動作を確認する **共通前提:** 機材=M5Stack Core2 + KEY PALETTO / ビルド=標準コード（`examples/M5Core2_KeyInspector/M5Core2_KeyInspector.ino` を M5Stack Core2 用環境で書き込み） **状態リセット手順:** セクション4と同じ手順で `Idle`・`PairingScan`・`Connected` の各開始状態へ移行する。
  

### 開始状態: Idle（保存ボンド0件・上部バー `KB: NONE [TAP TO PAIR]`・右下タブ `Unpair`・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**                           | **操作手順**                       | **期待される結果**                                               |
| ------ | ------ | -------------------------------------- | ------------------------------ | --------------------------------------------------------- |
| ○      | 5-1    | `Idle` 中の `BtnC` 長押し拒否ガード（`canUnpair`） | `BtnC` を2秒間押し続けてから離す           | 右下タブが `Hold..` に変化せず `Unpair` のまま維持され、状態も `Idle` のまま変化しない |
| ○      | 5-2    | `Idle` からの上部バータップによるスキャン開始             | 画面上部のステータスバー（`y < 28`）を1回タップする | 上部バーが橙色の `PAIRING (30s)...` に変化し、`PairingScan` に遷移する<br>  |

### 開始状態: PairingScan（保存ボンド0件・上部バー橙色・30秒スキャン開始から10秒以内・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**                                  | **操作手順**                                          | **期待される結果**                                |
| ------ | ------ | --------------------------------------------- | ------------------------------------------------- | ------------------------------------------ |
| ○      | 5-3    | `PairingScan` 中の `BtnC` 長押し拒否ガード（`canUnpair`） | `BtnC` を2秒間押し続けてから離す                              | 右下タブが `Unpair` のまま変化せず、`PairingScan` が継続する |
| ○      | 5-4    | `PairingScan` からの新規ペアリング接続                    | スキャン残り15秒以上の時点で KEY PALETTO の電源をONにしてペアリングモードへ入れる | 上部バーが濃緑色の `KB: <デバイス名>` に変化する<br>          |

### 開始状態: Connected（保存ボンド1件・KEY PALETTO 接続完了状態）

| **結果** | **ID** | **検証対象ロジック**                          | **操作手順**                  | **期待される結果**                                                         |
| ------ | ------ | ------------------------------------- | ------------------------- | ------------------------------------------------------------------- |
| ○      | 5-5    | `Connected` でのインスペクタ描画疎通              | KEY PALETTO の `a` キーを1回押す | インスペクタ枠に `Out: 'a' (0x61)` と `Code:0x04` が表示される                     |
| ○      | 5-6    | `Connected` からの `BtnC` 1.5秒長押しアンペアリング | `BtnC` を2秒間押し続けてから離す      | 右下タブが `Hold..` から `Done!` に変化してアンペアリングが実行され、切断完了後に `Idle` へ遷移する<br> |

## 6. M5_TypingBench（M5Stack Core2 / 実機手動）

**確認目的:** `examples/M5_TypingBench` において、`actionStartPairing()` 改名後のボタン操作と、`actionUnpair()` 無効状態でのセッション進捗リセット抑止を確認する **共通前提:** 機材=M5Stack Core2 + KEY PALETTO / ビルド=標準コード（`examples/M5_TypingBench/M5_TypingBench.ino` を M5Stack Core2 用環境で書き込み） **状態リセット手順:** KEY PALETTO の電源をOFFにして M5Stack Core2 を再起動する（ボンド残存時は10秒のバックライト消灯前に `BtnA` を2.5秒間長押しして `Idle` へ戻し、続けて `BtnA` 短押しで `PairingScan` へ入る）。`Connected`（進捗 `1/44`）へは `1. Pangram` 表示中に KEY PALETTO で `Shift` + `t`（大文字 `T`）を1回入力して移行する。`PairingScan`へは `Connected`から KEY PALETTO の電源をOFFにした後、`BtnA` 短押しで遷移させる。
  

### 開始状態: PairingScan（保存ボンド0件・左下ボタン `WAIT..`・残り25秒以下でカウントダウン中・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**                                          | **操作手順**                                          | **期待される結果**                                        |
| ------ | ------ | ----------------------------------------------------- | ------------------------------------------------- | -------------------------------------------------- |
| ○      | 6-1    | `PairingScan` 中の `BtnA` 短押し無視（`actionStartPairing()`） | ベゼル左の `BtnA` を1回短押しする（長押し判定2.0秒未満で離す）             | 残り秒数が30秒にリセットされず、`BLE: Pairing` のカウントダウンが継続する      |
| ○      | 6-2    | `PairingScan` からの新規ペアリング接続                            | スキャン残り15秒以上の時点で KEY PALETTO の電源をONにしてペアリングモードへ入れる | 上部が緑色の `BLE: <デバイス名>` に変化し、左下ボタンが `PAIR` 表示になる<br> |

### 開始状態: Connected（保存ボンド1件・KEY PALETTO 接続中・ `1. Pangram` 進捗 `0/44`）

| **結果** | **ID** | **検証対象ロジック**                             | **操作手順**                                     | **期待される結果**                                                               |
| ------ | ------ | ---------------------------------------- | -------------------------------------------- | ------------------------------------------------------------------------- |
| ○      | 6-3    | `Connected` でのタイピング進捗更新                  | KEY PALETTO で `Shift` を押しながら `t` キーを1回押す     | 先頭文字 `T` が一致し、上部の進捗が `(1/44)` に進む                                         |
| ○      | 6-4    | `Connected` での画面 `PAIR` タップによる同期切断と再スキャン | 画面左下の `PAIR` ボタン枠内を1回短くタップする（長押し判定2.0秒未満で離す） | 既存リンクが同期切断され、上部が `BLE: Pairing`、左下ボタンが `WAIT..` の `PairingScan` に遷移する<br> |

### 開始状態: PairingScan（進捗 `1/44` 保持状態・スキャン残り15秒以上・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**                                                  | **操作手順**                     | **期待される結果**                                                        |
| ------ | ------ | ------------------------------------------------------------- | ---------------------------- | ------------------------------------------------------------------ |
| ○      | 6-5    | `PairingScan` 中の `BtnA` 2秒長押し無視と進捗非リセット（`actionUnpair()` ガード） | ベゼル左の `BtnA` を2.5秒間押し続けてから離す | アンペアリングが無視されて `PairingScan` が継続し、進捗が `(1/44)` のままリセットされずに維持される<br> |

### 開始状態: Connected（保存ボンド1件・KEY PALETTO 接続中・`1. Pangram` 進捗 `1/44`）

| **結果** | **ID** | **検証対象ロジック**                                  | **操作手順**                     | **期待される結果**                                                               |
| ------ | ------ | --------------------------------------------- | ---------------------------- | ------------------------------------------------------------------------- |
| ○      | 6-6    | `Connected` からの `BtnA` 2秒長押しによるアンペアリングと進捗リセット | ベゼル左の `BtnA` を2.5秒間押し続けてから離す | リンク切断とボンド削除が完了して上部が `BLE: Idle (Tap PAIR)` に遷移し、進捗が `(0/44)` にリセットされる<br> |

### 開始状態: Idle（保存ボンド0件・上部 `BLE: Idle (Tap PAIR)`・お題進捗 `0/44`・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**                    | **操作手順**                              | **期待される結果**                                                           |
| ------ | ------ | ------------------------------- | ------------------------------------- | --------------------------------------------------------------------- |
| ○      | 6-7    | `Idle` 中の `BtnA` 2秒長押し拒否ガード     | ベゼル左の `BtnA` を2.5秒間押し続けてから離す          | 無視され、`BLE: Idle (Tap PAIR)` のまま変化しない                                  |
| ○      | 6-8    | `Idle` からの `BtnA` 短押しによるペアリング開始 | ベゼル左の `BtnA` を1回短押しする（長押し判定2.0秒未満で離す） | 上部が `BLE: Pairing (30s)...`、左下ボタンが `WAIT..` の `PairingScan` に遷移する<br> |

## 7. idf_quickstart（AtomS3R ESP-IDF / 実機手動）

**確認目的:** `idf_examples/idf_quickstart` において、ESP-IDF コンソール上の `p`・`u` 状態ガード表示、キー入力疎通、および同期切断アンペアリングが仕様通り動作することを確認する **共通前提:** 機材=AtomS3R（`esp32s3`）+ KEY PALETTO / ビルド=標準コード（`idf_examples/idf_quickstart` で `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` を有効化し、Arduino ファームウェアからの切り替え直後は `idf.py erase-flash` を先行実行した上で `idf.py flash monitor` を実行） **状態リセット手順:** KEY PALETTO の電源をOFFにして AtomS3R を再起動する。各開始状態（`PairingScan`・`Connected`・`Idle`）への移行はセクション1と同じ手順で行う。
  

### 開始状態: PairingScan（保存ボンド0件・30秒スキャン開始から10秒以内・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**                   | **操作手順**                                          | **期待される結果**                                                                               |
| ------ | ------ | ------------------------------ | ------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| ○      | 7-1    | `PairingScan` 中の `p` コマンド拒否ガード | `idf.py monitor` から `p` を1回送信する                   | `Pairing already in progress; wait for timeout.` が出力され、`PairingScan` が継続する                |
| ○      | 7-2    | `PairingScan` 中の `u` コマンド拒否ガード | `idf.py monitor` から `u` を1回送信する                   | `Unpair is only available while Connected or WaitingReconnect.` が出力され、`PairingScan` が継続する |
| ○      | 7-3    | `PairingScan` からの新規ペアリング接続     | スキャン残り15秒以上の時点で KEY PALETTO の電源をONにしてペアリングモードへ入れる | `[State] Connected to:` と `Saved keyboards (1):` が出力される<br>                               |

### 開始状態: Connected（保存ボンド1件・KEY PALETTO 接続完了状態）

| **結果** | **ID** | **検証対象ロジック**                    | **操作手順**                        | **期待される結果**                                                                                        |
| ------ | ------ | ------------------------------- | ------------------------------- | -------------------------------------------------------------------------------------------------- |
| ○      | 7-4    | `Connected` でのコンソール文字出力疎通       | KEY PALETTO の `a` キーを1回押す       | コンソールに `a` が1文字出力される                                                                               |
| ○      | 7-5    | `Connected` からの `u` コマンド受理と切断同期 | `idf.py monitor` から `u` を1回送信する | `Unpairing all saved keyboards...` が出力され、切断完了後に `[State] Idle` と `Saved keyboards (0):` が出力される<br> |

### 開始状態: Idle（保存ボンド0件・スキャン停止状態・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**            | **操作手順**                        | **期待される結果**                                                                           |
| ------ | ------ | ----------------------- | ------------------------------- | ------------------------------------------------------------------------------------- |
| ○      | 7-6    | `Idle` 中の `u` コマンド拒否ガード | `idf.py monitor` から `u` を1回送信する | `Unpair is only available while Connected or WaitingReconnect.` が出力され、`Idle` のまま変化しない |
| ○      | 7-7    | `Idle` からの `p` コマンド受理   | `idf.py monitor` から `p` を1回送信する | `Starting 30-second pairing scan...` に続いて `[State] PairingScan` が出力される<br>            |

## 8. idf_shared_stack（AtomS3R ESP-IDF / 実機手動）

**確認目的:** `idf_examples/idf_shared_stack` において、共有スタック構成（`initBleStack = false`）での `p`・`u` 状態ガード表示、キー入力疎通、およびキーボードボンド限定の同期切断アンペアリングを確認する **共通前提:** 機材=AtomS3R（`esp32s3`）+ KEY PALETTO / ビルド=標準コード（`idf_examples/idf_shared_stack` で `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` を有効化して `idf.py flash monitor` を実行） **状態リセット手順:** KEY PALETTO の電源をOFFにして AtomS3R を再起動する（保存ボンド0件時は `Idle` で起動する；ボンド残存時は `WaitingReconnect` で `u` を送信して `Idle` へ戻す）。`PairingScan` へは `Idle` で `p` 送信後10秒以内とし、`Connected` へは `PairingScan` 中に KEY PALETTO をペアリングモードへ入れて遷移させる。
  

### 開始状態: Idle（キーボードボンド0件・スキャン停止状態・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**            | **操作手順**                        | **期待される結果**                                                                           |
| ------ | ------ | ----------------------- | ------------------------------- | ------------------------------------------------------------------------------------- |
| ○      | 8-1    | `Idle` 中の `u` コマンド拒否ガード | `idf.py monitor` から `u` を1回送信する | `Unpair is only available while Connected or WaitingReconnect.` が出力され、`Idle` のまま変化しない |
| ○      | 8-2    | `Idle` からの `p` コマンド受理   | `idf.py monitor` から `p` を1回送信する | `Starting 30-second pairing scan...` に続いて `[State] PairingScan` が出力される<br>            |

### 開始状態: PairingScan（キーボードボンド0件・30秒スキャン開始から10秒以内・KEY PALETTO 電源OFF）

| **結果** | **ID** | **検証対象ロジック**                   | **操作手順**                                          | **期待される結果**                                                                               |
| ------ | ------ | ------------------------------ | ------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| ○      | 8-3    | `PairingScan` 中の `p` コマンド拒否ガード | `idf.py monitor` から `p` を1回送信する                   | `Pairing already in progress; wait for timeout.` が出力され、`PairingScan` が継続する                |
| ○      | 8-4    | `PairingScan` 中の `u` コマンド拒否ガード | `idf.py monitor` から `u` を1回送信する                   | `Unpair is only available while Connected or WaitingReconnect.` が出力され、`PairingScan` が継続する |
| ○      | 8-5    | `PairingScan` からの新規ペアリング接続     | スキャン残り15秒以上の時点で KEY PALETTO の電源をONにしてペアリングモードへ入れる | `[State] Connected to:` と `Bond summary (Keyboards=1,` が出力される<br>                         |

### 開始状態: Connected（キーボードボンド1件・KEY PALETTO 接続完了状態）

| **結果** | **ID** | **検証対象ロジック**                    | **操作手順**                        | **期待される結果**                                                                                                            |
| ------ | ------ | ------------------------------- | ------------------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| ○      | 8-6    | `Connected` でのキー入力エコー疎通         | KEY PALETTO の `a` キーを1回押す       | コンソールに `a` が1文字エコー出力される                                                                                                |
| ○      | 8-7    | `Connected` からの `u` コマンド受理と切断同期 | `idf.py monitor` から `u` を1回送信する | `Unpairing BleKbdHost-managed keyboards only...` が出力され、切断完了後に `[State] Idle` と `Bond summary (Keyboards=0,` が出力される<br> |

## 9. 単体テスト / コードレビュー確認（手動再現困難な分岐）

| **結果** | **ID** | **対象箇所（関数・条件）**                                                      | **確認観点**                                                    | **妥当性判定基準**                                                                                                                               |
| ------ | ------ | -------------------------------------------------------------------- | ----------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------- |
| ○      | 9-1    | シリアル・コンソール系5サンプル（`loop()` / `handleSerialCommands()` / `app_main()`） | `Connecting`（GATT 初期化中の短時間遷移）における `p`・`u` 受信時の分岐整合          | `p` は `PairingScan` と同様に進行中メッセージを出して `startPairing()` を呼ばず、`u` は無効状態メッセージを出して `requestUnpair()` を呼ばない条件式（ライブラリ本体ガードと同一条件）になっていること<br>     |
| ○      | 9-2    | `M5_TypingBench.ino`（`actionUnpair()`）                               | `Connecting` 中に2.0秒長押しが満了した際の `resetSession()` 抑止           | `st == State::WaitingReconnect` と `st == State::Connected` の2状態に限定して `requestUnpair()` と `resetSession()` を呼んでおり、他状態ではセッション状態を変更しないこと<br> |
| ○      | 9-3    | `M5Core2_Basic.ino`（`loop()` 内 `BtnC` 長押し判定）                         | `BtnC` を押し続けたまま `Connected` から `Idle` へ遷移した際の再発火防止と非ブロッキング性 | `btnCTriggered` が `!M5.BtnC.isPressed()`（指を離す）まで `true` を維持し、旧コードの `delay(300)` を介さず1回の押下につき1回のみ `requestUnpair()` を発行すること                |
