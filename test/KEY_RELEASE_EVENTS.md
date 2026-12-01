### サンプルを使ったキー解放イベントのテスト手順（全8項目）

- KeyReleaseEvents exampleをデバイスに書き込み、`Connected` 状態から開始する。

| # | 操作手順 | 確認する仕様 | シリアル出力の期待値 | 結果
| --- | --- | --- | --- | --- |
| **1** | `'a'` を押して離す | 通常文字の押下・解放と `ascii=0` | `[DOWN] key=0x04 ... ascii=0x61 ('a') \| Held: [0x04]`<br><br>`[UP  ] key=0x04 ... ascii=0x00 (none) \| Held: (none)` | ○ |
| **2** | `Enter`・`Backspace`・`Tab` をそれぞれ押して離す | 制御キーの解放時 `special` 維持と `ascii=0` | `[DOWN]` では `special` と `ascii` 両方が入り、`[UP  ]` では **`special` は同じまま `ascii=0x00 (none)**`、`Held: (none)` | ○ |
| **3** | `Shift` 単体を押して離す | 修飾キー単体の非発火 | ログが一切出ないこと | ○ |
| **4** | `Shift` を押したまま `'a'` を押し、**先に `Shift` を離してから** `'a'` を離す | Shift 先離し時の `keycode` 追跡 | `[DOWN]` は `ascii=0x41 ('A')`、`'a'` を離した瞬間に `[UP  ] key=0x04 mod=0x00 ascii=0x00` が出て **`Held: (none)` に戻る** | ○ |
| **5** | `'a'` を押したまま `'b'` を押し、`'a'` だけ離したあと `'b'` を離す | ロールオーバー（片方離し）と順序維持 | `Held: [0x04]` → `[0x04 0x05]` → **`[0x05]`** → **`(none)`** | ○ |
| **6** | キーボードの音量キー（またはミュート）を押して離す | Consumer Control の解放 | `[DOWN] consumer=0x00E9 ...` → `[UP  ] consumer=0x00E9 ... ascii=0x00 (none) \| Held: (none)` | ○ |
| **7** | `'a'` を**押しっぱなしにしたまま**キーボードの電源を OFF にする | BLE切断時の合成リリースイベント | `[UP  ] key=0x04 mod=0x00 ... \| Held: (none)` が出たあと、`[State] WaitingReconnect` に遷移する | ○ |
| **8** | 再接続後、シリアルから `r` を送信して `'a'` を押して離す（その後もう一度 `r` で戻す） | オプトイン（デフォルト互換）切り替え | `DISABLED` 中は `[DOWN]` のみ出て `[UP  ]` が一切出ないこと | ○ |

### 結果

```text
=== BleKbdHost KeyReleaseEvents Example ===
Commands: [p] Pair/Cancel  [u] Unpair  [r] Toggle Release  [l] US/JIS
Saved keyboards (0), KeyReleaseEvents: ENABLED
[State] PairingScan (30s)...
[State] Connecting (Saved: 0)
[State] Connected to: BT5 Keyboard (Saved: 1)
(1)
[DOWN] key=0x04 mod=0x00 special=None(0) ascii=0x61 ('a')   | Held: [0x04]
[UP  ] key=0x04 mod=0x00 special=None(0) ascii=0x00 (none)  | Held: (none)
(2)
[DOWN] key=0x28 mod=0x00 special=Enter(1) ascii=0x0A ('\n')  | Held: [0x28]
[UP  ] key=0x28 mod=0x00 special=Enter(1) ascii=0x00 (none)  | Held: (none)
[DOWN] key=0x2A mod=0x00 special=Backspace(2) ascii=0x08 ('\b')  | Held: [0x2A]
[UP  ] key=0x2A mod=0x00 special=Backspace(2) ascii=0x00 (none)  | Held: (none)
[DOWN] key=0x2B mod=0x00 special=Tab(3) ascii=0x09 ('\t')  | Held: [0x2B]
[UP  ] key=0x2B mod=0x00 special=Tab(3) ascii=0x00 (none)  | Held: (none)
(3)
(4)
[DOWN] key=0x04 mod=0x02 special=None(0) ascii=0x41 ('A')   | Held: [0x04]
[UP  ] key=0x04 mod=0x00 special=None(0) ascii=0x00 (none)  | Held: (none)
(5)
[DOWN] key=0x04 mod=0x00 special=None(0) ascii=0x61 ('a')   | Held: [0x04]
[DOWN] key=0x05 mod=0x00 special=None(0) ascii=0x62 ('b')   | Held: [0x04 0x05]
[UP  ] key=0x04 mod=0x00 special=None(0) ascii=0x00 (none)  | Held: [0x05]
[UP  ] key=0x05 mod=0x00 special=None(0) ascii=0x00 (none)  | Held: (none)
(6)
[DOWN] consumer=0x00EA special=VolumeDown(46) ascii=0x00 (none)  | Held: [Consumer:0x00EA]
[UP  ] consumer=0x00EA special=VolumeDown(46) ascii=0x00 (none)  | Held: (none)
(7)
[DOWN] key=0x04 mod=0x00 special=None(0) ascii=0x61 ('a')   | Held: [0x04]
[State] WaitingReconnect (Saved: 1)
[UP  ] key=0x04 mod=0x00 special=None(0) ascii=0x00 (none)  | Held: (none)
(8)
[State] Connecting (Saved: 1)
[State] Connected to: BT5 Keyboard (Saved: 1)
[Cmd] KeyReleaseEvents = DISABLED
[DOWN] key=0x04 mod=0x00 special=None(0) ascii=0x61 ('a') 
[Cmd] KeyReleaseEvents = ENABLED
```