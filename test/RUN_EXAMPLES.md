# リリース前 実機検証チェックシート

**4ボードすべて・5サンプルすべて・3キーボードすべて** を**6テスト** で網羅する手順書です。

- **Target:** v0.4.0 (2026-12-05)
- **Tested Environments:**
  - **[P]** PlatformIO: `espressif32@7.1.3`
  - **[A]** Arduino IDE: `esp32` v3.3.12
  - Libraries:
      ```text
      ├── M5Unified @ 0.2.29 (required: m5stack/M5Unified @ ^0.2.29)
      │   └── M5GFX @ 0.3.1 (required: M5GFX @ >=0.2.35)
      └── NimBLE-Arduino @ 2.6.0 (required: h2zero/NimBLE-Arduino @ ^2.5.2)
      ```
- **Result:** All 6 matrix tests passed on both PlatformIO and Arduino IDE

## 0. 全環境のコンパイル確認（全10環境）

- `platformio.ini` 内の全 `[env:...]` を一括ビルドする：
  ```bash
  % sh scripts/build_all.sh
  ```
  - **期待結果：** 10環境すべてがエラーなく `SUCCESS` でビルド・リンク完了すること。

---

## 1. M5Stack Core2 × `M5Core2_Basic` × Logicool K250
*(確認項目：Unpair、画面パスコード表示、パスコード待ち中のキャンセル、MITMペアリング、保存済み一覧表示)*

```bash
pio run -e m5core2_basic -t upload -t monitor
```

| P | A | 操作手順 | 期待される結果 |
| --- | --- | --- | --- |
| ○ | ○ | **`BtnC`** を 1.5秒長押しする | ボンドが全消去され、上部バーが濃灰色の `KB: NONE [TAP TO PAIR]`、下部リストが `(No saved devices)` になる。 |
| ○ | ○ | K250 をペアリングモード（接続キー長押しでLED高速点滅）にし、**上部バーをタップ** | 上部バーがオレンジ `PAIRING (30s) [TAP:STOP]` → **マゼンタ色 `PASSCODE: XXXXXX [Enter]`** に変わり、シリアルにも同じ6桁が出る。 |
| ○ | ○ | パスコードを打たずに **上部バーをタップ** | 即座にペアリングが中断され、フリーズせず `KB: NONE [TAP TO PAIR]` に戻る。 |
|  ○ | ○ | 再度上部バーをタップ → K250 で **6桁＋`Enter`** を入力 | 上部バーが深緑の `KB: Logi K250` になり、下部リストに `* 1:Logi K250` が表示される。 |
| ○ | ○ | メインキーとテンキーで `hello 123` と打つ | 中央エリアに遅延なく `hello 123` が表示される。 |

---

## 2. M5Stack Core2 × `M5Core2_KeyInspector` × Logicool K250
*(確認項目：`src/internal/` 分割後の動作、ボンド自動再接続、7バイト入力、JIS配列、NumLock切替、ビットマップメディアキー)*

```bash
pio run -e m5core2_inspector -t upload -t monitor
```

| P | A | 操作手順 | 期待される結果 |
| --- | --- | --- | --- |
| ○ | ○ | 書き込み完了後、K250 の任意のキーを1回押してスリープから起こす（#1のボンドを流用） | **パスコード要求なし**で自動再接続され、シリアルに `Saved Bond LTK Re-encryption (MITM Bond)`、`source=NVS Cache`、`[HID] Consumer Map : Bitmap on Report ID=5` が出る。 |
| ○ | ○ | **`BtnA`** で `JIS` に切り替え、`@` `[` `:` `ろ` `¥` `半角/全角` `変換` `無変換` を押す | `Layout: JIS` になり、刻印通りの記号と水色の `HanZen` / `Henkan` / `Muhenkan` が表示され、`UNMAPPED` が出ない。 |
| ○ | ○ | テンキー `7` → **`NumLock`（鍵に1のキー：`0x53`）** → 再度テンキー `7` を押す | 最初の `7` で `'7'` が出て、`NumLock` で画面表示が `NumLock: OFF` に切り替わり、次の `7` で `[Home]` になる（もう一度 `NumLock` を押して `ON` に戻す）。 |
| ○ | ○ | 最上段メディアキー（輝度↓・電卓・再生/一時停止・音量↑）を押し、最後に **`BtnB`** を押す | それぞれ `BrightDown` / `Calculator` / `PlayPause` / `VolUp` と認識され、シリアルに `=== Unmapped Codes so far: None ===` が出る。 |

---

## 3. M5Stack Core2 × `KeyReleaseEvents` × Logicool K250
*(確認項目：7バイトレポートのキー離しイベント、ビットマップメディアキーの `DOWN`/`UP` 対発火、同時押し追跡)*

```bash
pio run -e m5core2_key_release_events -t upload -t monitor
```

| P | A | 操作手順 | 期待される結果 |
| --- | --- | --- | --- |
| ○ | ○ | 書き込み完了後、K250 の任意のキーを1回押して自動再接続させる | シリアルに `[State] Connected to: Logi K250` が出る。 |
| ○ | ○ | `a` を押したまま `b` を押し、`a` を離してから `b` を離す | `[DOWN]` 時のみ ASCII（`'a'`, `'b'`）が入り `Held: [0x04 0x05]` まで増え、`[UP  ]` 時は `ascii=0x00 (none)` で最終的に `Held: (none)` に戻る。 |
| ○ | ○ | 最上段の `音量↑`（F11）と `電卓`（F4）を押して離す | `[DOWN] consumer=0x00E9 ...` と `[UP  ] consumer=0x00E9 ...`（および `0x0192`）がペアで出力され、押しっぱなし扱いにならない。 |

---

## 4. HiLetgo ESP32 × `QuickStart` × BUFFALO BSKBB335SV
*(確認項目：`M5Unified` なしの素のESP32動作、Just Works自動フォールバック、11バイト入力、本番速度での高速再接続)*

```bash
pio run -e quickstart -t upload -t monitor
```

| P | A | 操作手順 | 期待される結果 |
| --- | --- | --- | --- |
| ○ | ○ | シリアルから `u` で初期化後、BUFFALO をペアリングモードにして `p` を送る | **パスコード要求なし（Just Works フォールバック）** で繋がり、`[State] Connected to: BT5 Keyboard` が出る。 |
| ○ | ○ | BUFFALO で `abcdef` と入力する | シリアルモニタに `abcdef` がそのまま出力される（11バイトレポート経路の確認）。 |
| ○ | ○ | BUFFALO の電源を **OFF** → 3秒待って **ON** にする | デバッグログ無しの本番設定で **数秒以内** に `[State] Connected to: BT5 Keyboard` へ復帰し、すぐ文字が打てる（51秒遅延が解消されていること）。 |

---

## 5. M5StickC Plus × `ScreenWithoutTouch` × Logicool K250
*(確認項目：135×240小型画面、USBシリアル経由のパスコード初期登録、ケーブル抜去後のバッテリー単体再接続)*

```bash
pio run -e m5stickc_screen_without_touch -t upload -t monitor
```

| P | A | 操作手順 | 期待される結果 |
| --- | --- | --- | --- |
| ○ | ○ | シリアルから `u` 送信後、K250 をペアリングモードにして `p` を送る | 左上の `26x26` バッジがオレンジ → **マゼンタ色** に変わり、シリアルに `[Passcode] Type XXXXXX on your keyboard and press Enter` が出る。 |
| ○ | ○ | K250 で **6桁＋`Enter`** を打ち、続けて `ok` と入力する | 左上バッジが **緑色** に変わり、StickC Plus の画面に `ok` が表示される。 |
| ○ | ○ | **USBケーブルを抜き**、バッテリー駆動で K250 の電源を入れ直して `solo` と打つ | シリアル未接続・パスコード再入力なしで、バッジが青 → 黄 → **緑** へ自動遷移し、画面に `solo` が表示される。 |

---

## 6. M5Stack Gray × `ScreenWithoutTouch` × THREEPPY MK108
*(確認項目：非タッチ320×240画面、Just Worksフォールバック、8バイト入力＋2バイトメディアキー回帰、JIS切替)*

```bash
pio run -e m5core_screen_without_touch -t upload -t monitor
```

| P | A | 操作手順 | 期待される結果 |
| --- | --- | --- | --- |
| ○ | ○ | シリアルから `u` 送信後、THREEPPY（`Fn+W` Windowsモード）をペアリングモードにして `p` を送る | **パスコード要求なし** で自動接続され、バッジが **緑色**、シリアルが `Connected to: BT board` になる。 |
| ○ | ○ | シリアルから `l` を送って `Layout = JIS` に切り替え、`Shift+2`（`"`）・`Shift+7`（`'`）・`@`・`[` を打つ | M5Stack Gray の画面にJIS刻印通り `"'@[` が表示される（8バイトレポート経路の確認）。 |
| ○ | ○ | THREEPPY のメディアキー（音量など）を1回押し、続けて通常の文字キー `z` を打つ | メディアキー押下でクラッシュや誤文字入力が起きず、直後の `z` が正常に表示される（2バイト Consumer 経路の回帰確認）。 |
