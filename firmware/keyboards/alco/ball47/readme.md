# PrimebAll v4.1 r2 firmware / Remap

PrimebAllのRP2040-Zero構成用。USBは片側のみ、両側同時接続は禁止。
TRRSを抜き差しする前に両側のUSBを外します。

初期レイヤー0: 左親指は英字(KC_LNG2)、Space、かな(KC_LNG1)。右親指はEnter、Backspace。
英字/かなはOSの日本語入力設定に依存します。Windows等ではRemapで無変換/変換などへ変更してください。
右追加下段の無刻印キーを押している間がレイヤー1、その間に左かなキーを押すとレイヤー2です。
レイヤー2にLEDのON/OFF、前後パターン、色相、彩度、明るさ、速度、CPI、SC Hold、スクロール量、オートマウスのキーを用意。
レイヤー0〜9の10枚、USB接続側ごとの保存領域。修正版ではVIAのEEPROM有効判定をビルド日から固定スキーマ1へ変更します。
従来のv4.1 r2と同じEEPROM配置（10レイヤー・8行×7列）を前提に、有効な旧日付マーカーを読み取り専用で受け入れます。
新規初期化時のみスキーマ1マーカーを記録します。異なる配置の旧版との互換性は保証しません。
更新前に左右それぞれRemapでバックアップしてください。旧UF2への戻しや別のEEPROM配置への変更では初期化される可能性があります。

Remapにはremap-definition.jsonを登録します。RGBLightの通信コマンドをRGB Matrixへ橋渡しするため、
全50パターンの選択・色・明るさ・保存が使えます。VIA用には別のvia-definition.jsonを使用します。
LEDは左25/右22の全47灯。出力合計128チャンネル単位/灯の上限は全モードとユーザー表示の後に適用します。
設定を最大にしても電源予算は拡大しません。電源異常、USB未構成、左右通信の失効時は消灯します。
実際の光量・消費電流・USB復帰・LED色順・通信・47キーの物理的動作は実機未確認です。

## 修正版ソースのビルド
QMK基準コミット: 80973aa0b5413e9a5bbbf9293507f39e870f9aa3
QMKのチェックアウトをこのコミットに固定し、keyboards/alco/ball47を同じQMKツリーへコピーします。
QMKのルートで次のコマンドを実行します。パッチは未適用時のみ適用してください。

```sh
git apply --check keyboards/alco/ball47/tools/primeball-via-schema.patch
git apply keyboards/alco/ball47/tools/primeball-via-schema.patch
qmk compile -kb alco/ball47 -km default
qmk compile -kb alco/ball47 -km via
```

VIA版ではパッチ適用が必須です。未適用の場合はリンクで停止します。
修正版はVIAの一括キー配列・マクロの受信サイズ/保存領域と個別キー座標を検証し、不正な要求を拒否します。
Remapのマトリクステストは従来どおり直接利用できるようVIA_INSECUREを有効にしています。
USB Raw HIDへのアクセスを許可したアプリは押下状態を取得できるため、信頼するアプリのみ接続を許可してください。
左右は同じ種類のUF2を使用。Remapにはvia版を使用します。OLEDの表示仕様は変更していません。

## ビルド確認

固定したQMKのリビジョンでRemap版と標準版のUF2をビルドしました。実機でのRemap操作と、更新前後の左右の設定保持は未確認です。
