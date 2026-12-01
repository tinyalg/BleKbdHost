### サンプルを使ったキー解放イベントのテスト手順（全8項目）

- KeyReleaseEvents exampleをデバイスに書き込み、`Connected` 状態から開始する。

| # | 操作手順 | 確認する仕様 | シリアル出力の期待値 |
| --- | --- | --- | --- |
| **1** | `'a'` を押して離す | 通常文字の押下・解放と `ascii=0` | `[DOWN] key=0x04 ... ascii=0x61 ('a') | Held: [0x04]`<br><br>`[UP  ] key=0x04 ... ascii=0x00 (none) | Held: (none)` |
| **2** | `Enter`・`Backspace`・`Tab` をそれぞれ押して離す | 制御キーの解放時 `special` 維持と `ascii=0` | `[DOWN]` では `special` と `ascii` 両方が入り、`[UP  ]` では **`special` は同じまま `ascii=0x00 (none)**`、`Held: (none)` |
| **3** | `Shift` 単体を押して離す | 修飾キー単体の非発火 | ログが一切出ないこと |
| **4** | `Shift` を押したまま `'a'` を押し、**先に `Shift` を離してから** `'a'` を離す | Shift 先離し時の `keycode` 追跡 | `[DOWN]` は `ascii=0x41 ('A')`、`'a'` を離した瞬間に `[UP  ] key=0x04 mod=0x00 ascii=0x00` が出て **`Held: (none)` に戻る** |
| **5** | `'a'` を押したまま `'b'` を押し、`'a'` だけ離したあと `'b'` を離す | ロールオーバー（片方離し）と順序維持 | `Held: [0x04]` → `[0x04 0x05]` → **`[0x05]`** → **`(none)`** |
| **6** | キーボードの音量キー（またはミュート）を押して離す | Consumer Control の解放 | `[DOWN] consumer=0x00E9 ...` → `[UP  ] consumer=0x00E9 ... ascii=0x00 (none) | Held: (none)` |
| **7** | `'a'` を**押しっぱなしにしたまま**キーボードの電源を OFF にする | BLE切断時の合成リリースイベント | `[UP  ] key=0x04 mod=0x00 ... | Held: (none)` が出たあと、`[State] WaitingReconnect` に遷移する |
| **8** | 再接続後、シリアルから `r` を送信して `'a'` を押して離す（その後もう一度 `r` で戻す） | オプトイン（デフォルト互換）切り替え | `DISABLED` 中は `[DOWN]` のみ出て `[UP  ]` が一切出ないこと |