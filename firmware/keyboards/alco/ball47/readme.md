# PrimebAll v4.1 r2 firmware / Remap

発注済みv4.1 r1基板と無加工RP2040-Zero構成用。USBは片側のみ、両側同時接続は禁止。
TRRSを抜き差しする前に両側のUSBを外します。

初期レイヤー0: 左親指は英字(KC_LNG2)、Space、かな(KC_LNG1)。右親指はEnter、Backspace。
英字/かなはOSの日本語入力設定に依存します。Windows等ではRemapで無変換/変換などへ変更してください。
右追加下段の無刻印キーを押している間がレイヤー1、その間に左かなキーを押すとレイヤー2です。
レイヤー2にLEDのON/OFF、前後パターン、色相、彩度、明るさ、速度、CPI、SC Hold、スクロール量、オートマウスのキーを用意。
レイヤー0〜9の10枚を利用でき、USB接続側ごとに設定が保存されます。
QMKのVIA実装はビルド日をEEPROMの有効判定に使います。ビルド日が異なるUF2へ更新すると、キーマップ・マクロ・レイアウト設定が初期化されます。
更新前に左右それぞれをUSBに接続してRemapでバックアップし、更新後に各側へ復元してください。

Remapにはremap-definition.jsonを登録します。RGBLightの通信コマンドをRGB Matrixへ橋渡しするため、
全50パターンの選択・色・明るさ・保存が使えます。VIA用には別のvia-definition.jsonを使用します。
LEDは左25/右22の全47灯。出力合計128チャンネル単位/灯の上限は全モードとユーザー表示の後に適用します。
設定を最大にしても電源予算は拡大しません。電源異常、USB未構成、左右通信の失効時は消灯します。
実際の光量・消費電流・USB復帰・LED色順・通信・47キーの物理的動作は実機未確認です。

QMK基準コミット: 80973aa0b5413e9a5bbbf9293507f39e870f9aa3
keyboards/alco/ball47を同じQMKツリーへコピーします。
qmk compile -kb alco/ball47 -km default
qmk compile -kb alco/ball47 -km via
左右は同じ種類のUF2を使用。Remapにはvia版を使用します。
