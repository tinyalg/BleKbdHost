# テスト

## 状態遷移のテスト

**「遷移エッジの網羅（フェーズ1〜3）」**と**「同一エッジの別条件・別エラー種別の確認（フェーズ4）」** で構成します。

### 全体前提

- **検証環境：** M5Stack Core2 / NimBLE-Arduino 2.5.2 / BT5 Keyboard / nRF Connect（モバイル版）
- **対象環境：** `m5core2_quickstart`（環境切り替えなしで完結）
- **コマンド入力：** 手順中の `p`・`u` はすべて **PC 側のシリアルモニタ** から送信する（BLE キーボード側の打鍵は入力文字として表示されるのみでコマンドにはならない）
- **対象外：**
  - `[*]` → `Idle`（ボンド 0 件起動）：`QuickStart` の `setup()` がボンド 0 件時に自動で `startPairing(30000)` を呼ぶ仕様のため対象外
  - `Error::ConnectFailed`：BLE リンク確立中の電波途絶や瞬断に依存するため、本手順での個別確認は対象外

### 状態遷移表（マトリクス）

| 遷移前 ＼ 遷移後 | `Idle` | `WaitingReconnect` | `PairingScan` | `Connecting` | `Connected` |
| --- | --- | --- | --- | --- | --- |
| **`[*]`（起動時）** | (a) | (b) | — | — | — |
| **`Idle`** | — | — | (c) | — | — |
| **`WaitingReconnect`** | (d) | — | (e) | (f) | — |
| **`PairingScan`** | (g) | (h) | — | (i) | — |
| **`Connecting`** | (j) | (k) | (l) | — | (m) |
| **`Connected`** | (n) | (o) | (p) | — | — |

#### 遷移条件一覧

* **(a)** `begin()` 実行時、保存済みボンドが 0 件 *(※`QuickStart` では直後に `startPairing()` が呼ばれるため手動テスト対象外)*
* **(b)** `begin()` 実行時、保存済みボンドが 1 件以上 `[2-6]`
* **(c)** `startPairing()` 呼び出し `[1-1]`
* **(d)** `requestUnpair()` 呼び出しによる全ボンド消去 `[2-7]`
* **(e)** `startPairing()` 呼び出し `[2-5]`
* **(f)** 保存済みボンドと一致するデバイスのアドバタイズを検出 `[2-2]`
* **(g)** ボンド 0 件で `cancelPairing()` またはタイムアウト（`PairingTimeout`）、もしくはボンド有無を問わず `requestUnpair()` `[1-2, 4-1, 4-2]`
* **(h)** ボンド 1 件以上で `cancelPairing()` またはタイムアウト（`PairingTimeout`） `[2-4, 4-3]`
* **(i)** HID サービス（`0x1812`）を含むアドバタイズを検出 `[1-3]`
* **(j)** 新規ペアリング中の接続処理失敗かつスキャン残り時間切れで、ボンド 0 件（`SubscribeFailed` 時の自動ロールバック後を含む） `[3-2]`
* **(k)** 再接続時の接続処理失敗、または新規ペアリング中の接続処理失敗かつスキャン残り時間切れで、ボンド 1 件以上 `[3-3]`
* **(l)** 新規ペアリング中の接続処理失敗（`ConnectFailed` / `NoHidService` / `AuthFailed` / `SubscribeFailed`）、かつスキャン残り時間あり `[3-1, 4-4, 4-5]`
* **(m)** BLE 接続・HID サービス確認・暗号化・Report 購読（1 件以上）がすべて成功 `[1-3, 2-2]`
* **(n)** `requestUnpair()` 呼び出しによる切断＋全ボンド消去 `[2-8]`
* **(o)** キーボード側の電源 OFF または通信切断（ボンド 1 件以上保持） `[2-1]`
* **(p)** `startPairing()` 呼び出しによる既存接続の切断＋新規スキャン開始 `[2-3]`


### 構成

- **フェーズ1・2（基本操作）：** 手元の対応キーボード1台と `p` / `u` だけで、15 遷移中 **12 遷移** を待ち時間なしで一気に通過します。
- **フェーズ3（異常戻り）：** 残る `Connecting` からの失敗戻り **3 遷移** を、`nRF Connect` を使ってタイミング勝負なしで確実に回収します。
- **フェーズ4（別条件・別エラー）：** 30 秒タイムアウトや `AuthFailed` / `SubscribeFailed`（新規時のボンド自動ロールバック含む）など、フェーズ1〜3 で採用しなかったサブ条件を確認します。

---

### フェーズ1：初回ペアリングの基本フロー（ボンド0件 → 接続）

開始前に `u` を送信し、`State::Idle`（`Saved keyboards (0)`）の状態からスタートします。

| # | 操作手順 | 確認する遷移（代表条件） | 期待値 | 結果 |
| --- | --- | --- | --- | --- |
| **1-1** | `p` を送信する。 | `Idle` → `PairingScan` | `[State] PairingScan (30s)...` | ○ |
| **1-2** | すぐに `p` を送信する（キャンセル）。 | `PairingScan` → `Idle` *(キャンセル)* | `[State] Idle`、`Saved keyboards (0)` | ○ |
| **1-3** | `p` を送信し、対応キーボードをペアリングモードにする。 | `PairingScan` → `Connecting`<br>`Connecting` → `Connected` *(新規)* | `[State] Connecting...` → `[State] Connected to: <機種名>`、`Saved keyboards (1)`。打鍵文字がシリアルに出る。 | ○ |

---

### フェーズ2：保存済みキーボードの運用・再起動・解除フロー（ボンド1件）

フェーズ1完了直後（`Connected`、ボンド1件）から続けて実行します。

| # | 操作手順 | 確認する遷移（代表条件） | 期待値 | 結果 |
| --- | --- | --- | --- | --- |
| **2-1** | キーボードの電源をOFFにする。 | `Connected` → `WaitingReconnect` | `[State] WaitingReconnect` | ○ |
| **2-2** | キーボードの電源をONにし、キーを1回押す。 | `WaitingReconnect` → `Connecting`<br>`Connecting` → `Connected` *(再接続)* | 再ペアリング不要で `[State] Connected to: <機種名>` に復帰し、打鍵文字が出る。 | ○ |
| **2-3** | 接続中に `p` を送信する。 | `Connected` → `PairingScan` | 切断され `[State] PairingScan (30s)...` へ移行する。 | ○ |
| **2-4** | すぐに `p` を送信する（キャンセル）。 | `PairingScan` → `WaitingReconnect` *(キャンセル)* | ボンドありのため `[State] WaitingReconnect` へ戻る。 | ○ |
| **2-5** | キーボード電源をOFFにした状態で `p` を送信する。 | `WaitingReconnect` → `PairingScan` | `[State] PairingScan (30s)...` へ移行する。 | ○ |
| **2-6** | キーボード電源OFFのまま ESP32 をリセット起動する。 | `[*]` → `WaitingReconnect` | 起動ログに `Saved keyboards (1)`（NVSキャッシュ名）と `[State] WaitingReconnect` が出る。 | ○ |
| **2-7** | `u` を送信する。 | `WaitingReconnect` → `Idle` | `[State] Idle`、`Saved keyboards (0)` | ○ |
| **2-8** | `p` で対応キーボードを再ペアリングして `Connected` にした後、接続中に `u` を送信する。 | `Connected` → `Idle` | 切断＋全消去され `[State] Idle`、`Saved keyboards (0)` | ○ |

---

### フェーズ3：`Connecting` 失敗戻りの 3 遷移（異常系エッジ回収）

スマホアプリ **nRF Connect** で以下を設定し、フェーズ2 完了直後（`Idle`、ボンド 0 件）から続けて実行します。

- **Advertiser：** Service UUID `0x1812` を設定
- **GATT Server：** HID Service（`0x1812`）を置かない（空にする）

| # | 操作手順 | 確認する遷移（代表条件） | 期待値 | 結果 |
| --- | --- | --- | --- | --- |
| **3-1** | `p` を送信し、すぐ `nRF Connect` のアドバタイズをONにする。スキャン再開を確認したらアドバタイズをOFFにする。 | `Connecting` → `PairingScan` *(残り時間あり)* | `[State] Connecting...` → `[State] PairingScan (<残り秒数>s)...`、`[LastError] NoHidService`（ボンド0件のまま）。 | ○ |
| **3-2** | 3-1の再開スキャンが残り2〜3秒になったタイミングで再度 `nRF Connect` をONにし、`Idle` が出たらOFFにする。 | `Connecting` → `Idle` *(ボンド0件・時間切れ)* | `[State] Connecting...` → `[State] Idle`、`[LastError] NoHidService`、`Saved keyboards (0)`。 | ○ |
| **3-3** | `p` で対応キーボードをペアリングしてボンド1件を作り、`p` を送信（キーボードには触れない）。残り2〜3秒で `nRF Connect` をONにし、遷移後にOFFにする。 | `Connecting` → `WaitingReconnect` *(ボンドあり・時間切れ)* | `[State] Connecting...` → `[State] WaitingReconnect`、`[LastError] NoHidService`。 | ○ |

*(ここまでで `m5core2_quickstart` で通過可能な全15遷移が1回ずつ網羅完了します)*

---

### フェーズ4：複数遷移条件（サブトリガー）と別エラー種別の確認

フェーズ1〜3 で省略した「同じ遷移先の別条件」と、未確認の `Error` 種別を確認します。4-4・4-5 は **nRF Connect** で以下を設定して実行します（事前にスマホの Bluetooth 設定に `ESP32-BleHost` が残っていれば削除しておく）。

- **Advertiser：** Service UUID `0x1812` を設定
- **GATT Server：** **空の HID Service（`0x1812` のみ・配下の Characteristic なし）** を設定

| # | 前提状態 | 操作手順 | 確認する別条件 / エラー種別 | 期待値 | 結果 |
| --- | --- | --- | --- | --- | --- |
| **4-1** | `Idle`（ボンド0件） | `p` を送信し、30秒間なにもせず待つ。 | `PairingScan` → `Idle`<br>*(条件：タイムアウト / `PairingTimeout`)* | 30秒後に `[State] Idle`、`[LastError] PairingTimeout`、`Saved keyboards (0)` | ○ |
| **4-2** | `WaitingReconnect`（ボンド1件） | `p` を送信し、スキャン中に `u` を送信する。 | `PairingScan` → `Idle`<br>*(条件：`requestUnpair()`)* | ボンド全消去され `[State] Idle`、`Saved keyboards (0)`（`LastError` なし） | ○ |
| **4-3** | `WaitingReconnect`（ボンド1件） | `p` を送信し、30秒間なにもせず待つ。 | `PairingScan` → `WaitingReconnect`<br>*(条件：タイムアウト / `PairingTimeout`)* | 30秒後に `[State] WaitingReconnect`、`[LastError] PairingTimeout` | ○ |
| **4-4** | `Idle`（ボンド 0 件） | `p` を送信してすぐ `nRF Connect` のアドバタイズを ON にし、スマホのペアリング確認を **キャンセル／拒否** してアドバタイズを OFF にする。続けて `p` でスキャンをキャンセルする。 | `Connecting` → `PairingScan`<br>*(別エラー：`AuthFailed`)* | `[State] PairingScan (<残り秒数>s)...`、`[LastError] AuthFailed`。キャンセル後に `[State] Idle`、`Saved keyboards (0)`。 | ○ |
| **4-5** | `Idle`（ボンド 0 件） | `p` を送信してすぐ `nRF Connect` のアドバタイズを ON にし、スマホのペアリング確認を **ペアリング／許可** してアドバタイズを OFF にする。続けて `p` でスキャンをキャンセルする。<br>*(終了後、スマホ側 Bluetooth 設定から `ESP32-BleHost` を削除)* | `Connecting` → `PairingScan`<br>*(別エラー：`SubscribeFailed` ＋ 新規時ボンド自動ロールバック)* | `[State] PairingScan (<残り秒数>s)...`、`[LastError] SubscribeFailed`。キャンセル後に `[State] Idle`、`Saved keyboards (0)`（ゴミボンド残存・NVS `NOT_FOUND` ログなし）。 | ○ |

## 結果

### フェーズ1

```text
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
[State] PairingScan (30s)...
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
[State] PairingScan (30s)...
[State] Connecting...
[State] Connected to: BT5 Keyboard
Saved keyboards (1):
  * 1: BT5 Keyboard [da:9a:3d:a4:2b:00]
Wow!
```

### フェーズ2

```text
[State] WaitingReconnect (Send 'p' to pair new, 'u' to unpair)
[State] Connecting...
 [State] Connected to: BT5 Keyboard
Saved keyboards (1):
  * 1: BT5 Keyboard [da:9a:3d:a4:2b:00]
[State] PairingScan (30s)...
[State] WaitingReconnect (Send 'p' to pair new, 'u' to unpair)
[State] PairingScan (30s)...
ets Jul 29 2019 12:21:46

rst:0x1 (POWERON_RESET),boot:0x17 (SPI_FAST_FLASH_BOOT)
configsip: 0, SPIWP:0xee
clk_drv:0x00,q_drv:0x00,d_drv:0x00,cs0_drv:0x00,hd_drv:0x00,wp_drv:0x00
mode:DIO, clock div:2
load:0x3fff0030,len:1184
load:0x40078000,len:13232
load:0x40080400,len:3028
entry 0x400805e4

=== BleKbdHost QuickStart ===
Saved keyboards (1):
  - 1: BT5 Keyboard [da:9a:3d:a4:2b:00]
[State] WaitingReconnect (Send 'p' to pair new, 'u' to unpair)
Unpairing all saved keyboards...
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
[State] PairingScan (30s)...
[State] Connecting...
[State] Connected to: BT5 Keyboard
Saved keyboards (1):
  * 1: BT5 Keyboard [da:9a:3d:a4:2c:00]
Unpairing all saved keyboards...
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
```

### フェーズ3

#### 3-1と3-2

```text
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
[State] PairingScan (30s)...
[State] Connecting...
[State] PairingScan (23s)...
  [LastError] NoHidService
[State] Connecting...
  [LastError] NoHidService
[State] PairingScan (2s)...
  [LastError] NoHidService
[State] Connecting...
  [LastError] NoHidService
[State] Idle (Send 'p' to pair)
  [LastError] NoHidService
Saved keyboards (0):
  (none)
```

#### 3-3

```text
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
[State] PairingScan (30s)...
[State] Connecting...
[State] Connected to: BT5 Keyboard
Saved keyboards (1):
  * 1: BT5 Keyboard [da:9a:3d:a4:2d:00]
[State] PairingScan (30s)...
[State] Connecting...
[State] PairingScan (2s)...
  [LastError] NoHidService
[State] Connecting...
  [LastError] NoHidService
[State] WaitingReconnect (Send 'p' to pair new, 'u' to unpair)
  [LastError] NoHidService
```

### フェーズ4

#### 4-1

```text
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
[State] PairingScan (30s)...
[State] Idle (Send 'p' to pair)
  [LastError] PairingTimeout
Saved keyboards (0):
  (none)
```

#### 4-2

```text
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
[State] PairingScan (30s)...
[State] Connecting...
[State] Connected to: BT5 Keyboard
Saved keyboards (1):
  * 1: BT5 Keyboard [da:9a:3d:a4:2e:00]
[State] WaitingReconnect (Send 'p' to pair new, 'u' to unpair)
[State] PairingScan (30s)...
Unpairing all saved keyboards...
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
```

#### 4-3

```text
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
[State] PairingScan (30s)...
[State] Connecting...
[State] Connected to: BT5 Keyboard
Saved keyboards (1):
  * 1: BT5 Keyboard [da:9a:3d:a4:30:00]
[State] WaitingReconnect (Send 'p' to pair new, 'u' to unpair)
[State] PairingScan (30s)...
[State] WaitingReconnect (Send 'p' to pair new, 'u' to unpair)
  [LastError] PairingTimeout
```

#### 4-4

```text
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
[State] PairingScan (30s)...
[State] Connecting...
[State] PairingScan (25s)...
  [LastError] AuthFailed
[State] Idle (Send 'p' to pair)
  [LastError] AuthFailed
Saved keyboards (0):
  (none)
```

#### 4-5

```text
[State] Idle (Send 'p' to pair)
Saved keyboards (0):
  (none)
[State] PairingScan (30s)...
[State] Connecting...
[State] PairingScan (22s)...
  [LastError] SubscribeFailed
[State] Idle (Send 'p' to pair)
  [LastError] SubscribeFailed
Saved keyboards (0):
  (none)
```