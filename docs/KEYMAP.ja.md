# デフォルトキーマップ

compiled Layer 0は、Open Agent Deckの初回利用・復旧用レイアウトです。開発用
Handyman v2で検証した配置と一致させています。

![Handyman v2 Layer 0 keymap](assets/handyman-v2-keymap.png)

## 普段の操作

| Control | Open Agent Deckでの操作 |
| --- | --- |
| `F13`〜`F17` | Agent 1〜5を選択 |
| `Shift+F13` | 選択中AgentのGit diffを表示 |
| `Shift+F14` | 選択中AgentへFocus |
| `Shift+F15` | providerのAgent画面へ戻る |
| `Shift+F16` | Agentのshell windowを開く／再利用 |
| `Ctrl+F17` | providerのモデル選択画面を開く |
| `Ctrl+F18` | 推論レベル選択画面を開く |
| `F18` | provider UIのナビゲーションモードを切り替え |
| `F19` | 利用可能なときに拒否／Cancel／戻る |
| `F20` | 利用可能なときに表示中の選択肢を決定 |

各wheelは通常の矢印キーとEnterを送るため、一般的なterminalの選択画面でも
利用できます。

- 左・中央wheel：右回し = Up、左回し = Down
- 右下の選択wheel：右回し = Down、左回し = Up
- 3つのwheelの押し込み：Enter

Wheelと矢印キーでprovider画面に表示された選択肢を移動します。F20／F19は、Hostが
承認待ちまたは明示的navigation modeを示す場合だけ入力を送ります。Provider固有の
挙動と安全上の制約はHost
[provider hookガイド](https://github.com/koki-nagatani/open-agent-deck/blob/main/docs/PROVIDER_HOOKS.ja.md)
を参照してください。

## Compiled fallback layout

```text
Agent列:         F13  F14  F15  F16  F17

Host操作:        Esc  Shift+F13  Shift+F14  Shift+F15  Shift+F16
                      Diff       Focus      Agent      Terminal

内側1列目:            Shift+F17  Enter  Up    Enter  Shift+F18
内側2列目:            Shift+F19  Left   Down  Right  Enter
内側3列目:            Ctrl+F17   Ctrl+F18

判断列:                               F18       F19     F20
                                      UI mode   Back    Confirm

Media:              Volume Up  Mute  Volume Down
```

専用media操作はVolume Up、Mute、Volume Downのままです。

HostはF13〜F17とShift+F13〜F16を設定可能なsemantic keymapに従って解釈します。
選択中Agentが`NEEDS_APPROVAL`なら、F20は見えているprovider固有の承認shortcut、
F19はEscape／拒否を送ります。F18で明示的UI navigation modeへ入り、その間F19は
見えているprovider UIへEscape／戻る、F20はEnter／確定を送ります。leaseがない
場合は通常のkeyboard入力を送らず、意図しないterminal入力を防ぎます。

## Remap設定の保持

Remap／VIAのdynamic keymapはkeyboardのEEPROMへ保存されます。通常は新しいUF2を
flashしても残り、compiled layoutより優先されます。

新しいdefaultを試す前に、Remapの**キーマップの保存・復元**で現在の設定を保存して
ください。flash後にcompiled layoutを適用するには、Remapで**キーマップをリセット**を
選びます。現在のdynamic layoutは即座に破棄されるため、既知の正常なkeymapを保存して
から実行してください。保存済みのcloud keymapはRemapから復元できます。

キーマップPDFは見た目のbackupには使えますが、import可能なkeymap fileではありません。
RemapのJSON importはkeyboard definition用で、現在のdynamic keymapのexportでは
ありません。
