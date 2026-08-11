# Handyman v2への書き込みと復旧

この文書は、Open Agent Deck開発版ファームウェアをHandyman v2へ安全に
書き込み、問題があった場合に上流版へ戻すための手順です。

## 用語

「flash」または「書き込み」とは、Handyman本体で動くファームウェアをUF2
ファイルから更新することです。Remapのキーマップ保存はキー設定のバックアップ
であり、ファームウェア本体のバックアップではありません。

## 書き込み前の準備

この開発版は、有線のRP2040-Zero版Handyman v2を対象にしています。Agent状態
表示の確認には、オプションのSK6812MINI-E RGB LEDが22個実装されている必要が
あります。別controller版やLED未実装機では、この開発版の書き込みテストを
行わないでください。

1. RemapのGitHub **キーマップの保存・復元**で現在のkeymapを保存し、所有する
   keymap一覧に保存済みentryが表示されることを確認します。PDF cheat sheetや
   import用keyboard-definition JSONは復元可能なkeymap backupではありません。
   [デフォルトキーマップ](KEYMAP.ja.md)も確認してください。
2. 上流Handyman v2の
   [復旧用UF2](https://github.com/Taro-Hayashi/Handyman-v2/releases/latest/download/tarohayashi_handymanv2_vial.uf2)
   をMacへダウンロードし、削除しない場所へ保存します。
3. 開発版UF2が次の場所に生成されていることを確認します。

   ```text
   open-agent-deck-firmware/build/handyman_v2_default.uf2
   ```

4. HandymanのRP2040-Zeroにある物理`BOOT`ボタンへアクセスできることを確認
   します。[上流のBOOTボタン写真](https://github.com/Taro-Hayashi/Handyman-v2/blob/main/doc/img/IMG_8012.jpg)
   で場所を確認してください。これはHandyman本体のresetボタンではありません。
   上流資料では、そのresetボタンは有線構成では機能しないと説明されています。
   完成品でRP2040-Zeroへ安全にアクセスできない場合は、ケースを無理に開けず、
   [上流の組立手順](https://github.com/Taro-Hayashi/Handyman-v2/blob/main/doc/BUILD.md)
   または販売者の案内を確認してから進めてください。

## 開発版UF2を書き込む

1. HandymanからUSBケーブルを抜きます。
2. 写真で確認したRP2040-Zeroの物理`BOOT`ボタンを押したままUSBケーブルを
   Macへ接続します。本体のresetボタンは使いません。
3. FinderにRP2040のUSBドライブが表示されたら、`BOOT`ボタンを離します。
   一般的には`RPI-RP2`という名前で表示されます。
4. `build/handyman_v2_default.uf2`を、そのUSBドライブへコピーします。
5. コピーが完了するとUSBドライブが自動的に消え、Handymanが再起動します。
   コピー中にケーブルを抜かないでください。

RP2040へのUF2コピーにはQMK Toolboxは不要です。QMK公式の
[RP2040 flashing手順](https://docs.qmk.fm/flashing#raspberry-pi-rp2040-uf2)
も参照してください。

## Open Agent Deck通信を確認する

ホストリポジトリでdevice依存を導入し、ファームウェア情報を取得します。

```bash
cd ../open-agent-deck
uv sync --extra device
uv run agent-console device info
```

期待する出力：

```text
Protocol 1.5; firmware 0.3.5; slots 5; capabilities 0x001f
```

続いて5スロットのsnapshotを1回送ります。

```bash
uv run agent-console device snapshot --selected 3 \
  off idle running needs_approval completed
```

`State snapshot applied.`と表示されたら、GET_INFOとACKを含むRaw HID通信は
成功です。現在の開発版では、上段の左端から右端をAgent 1〜5として、物理LED
index 4〜0へ割り当てています。想定表示は左から順に、消灯、暗い白、選択中の
明るい青、暗い黄、暗い緑です。

実際の権限要求でも確認します。選択中Agentが`NEEDS_APPROVAL`へ変わった瞬間は
Agentキーが短く点滅し、その後はアンバーで点灯し続けます。同時にprovider本来の
完全な選択肢UIが表示されます。F18はinactiveのまま、見えている二択への操作として
F20が緑、F19が赤になることを確認します。

F18を押してnavigation modeへ入ります。F18がアンバー、
F20が緑、F19が赤になることを確認します。F18をもう一度押すと3キーがinactive
表示へ戻ります。再度navigation modeへ入り、wheelまたは矢印でprovider本来の
選択肢を選び、F20がEnter、F19がEscapeを送ることを確認します。これは見えない
判断へのHook承認／拒否ではなく、表示中provider UIへの操作です。

保存済みcloud keymapを確認してから、Remapの**キーマップをリセット**を実行して
compiled [default keymap](KEYMAP.ja.md)を適用します。Agent列、Host操作列、中央の
矢印、3つのEnter押し込み、F18〜F20、media操作、3 encoderの両方向を確認します。
右側の選択wheelは、左回りでUp、右回りでDownを送る必要があります。

Raw HIDを有効にしてHostを起動した後、正常終了します。終了後はAgent／判断LEDが
lifecycle表示をやめ、ほかのキーと同じ通常keyboard layerの点灯へ戻ることを確認
します。

## 必ず確認する項目

- Agent 1〜5のLED位置が意図した5キーと一致する
- 色と選択中の明るさが識別できる
- 承認待ちのAgentキーの短い点滅とアンバー表示が識別できる
- navigation modeのF18/F19/F20表示が承認注意状態でも維持される
- Remapへ接続でき、保存したキーマップを確認できる
- キーマップをリセットするとcompiled default配置が正しく復元される
- 通常キーがすべて入力できる
- 3個のencoderが両方向に動く
- Host終了後、Agent／判断LEDが通常keyboard layerの点灯へ戻る
- USBを抜き差ししても通常起動する

問題があれば、次の復旧手順を実行してから報告してください。

## 上流ファームウェアへ戻す

1. HandymanからUSBケーブルを抜きます。
2. 物理`BOOT`ボタンを押したまま再接続します。
3. 表示されたRP2040 USBドライブへ、事前に保存した上流の復旧用UF2をコピー
   します。
4. 再起動後にRemapへ接続します。
5. 必要ならGitHubへ保存したキーマップを読み込み、デバイスへ書き戻します。

UF2書き込みだけでRemapの保存設定が必ず消えるわけではありませんが、保持を
前提にしないでください。復旧用UF2とキーマップの両方を用意してから開発版を
書き込みます。
