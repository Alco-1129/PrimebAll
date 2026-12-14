# PrimebAll v4.1 ファームウェアソース

RP2040-Zeroを無加工・表面直付け、モジュールのUSB-Cを使用する構成用です。
USBは左右どちらか片側だけへ接続してください。両側同時USBは禁止です。
TRRSの抜き差しは両側USBを外して行います。旧版と混用しないでください。

ソースZIPのkeyboards/alco/ball47をQMKへコピーし、同じ版を左右へ使用します。
基準QMKコミット: 80973aa0b5413e9a5bbbf9293507f39e870f9aa3
通常版: qmk compile -kb alco/ball47 -km default
Remap版: qmk compile -kb alco/ball47 -km via

最大10レイヤー(0〜9)、USB接続側ごとの保存領域です。Remap用定義JSONはソース内です。
SC Holdを押している間、閾値で縦/横を判定してスクロールし、斜め出力を抑制します。
CPI-/CPI+、SCR-/SCR+、AM Toggleを割当できます。
左OLEDは現在レイヤー、右OLEDはボール移動・オートマウス・スクロール状態・押下キー表示です。
ソースをそのまま収録しており、この掲載作業では再ビルド・実機試験を行っていません。
旧v3.1のUF2をこの構成用の完成バイナリとして使用しないでください。
