# ESP32 BLE Macro Key

ESP32をBluetooth LEキーボードとして動かし、1つのボタンで保存済み文字列をPCへ送信するプロジェクトです。  
送信文字列はESP32のNVSに保持され、Wi-Fi `SoftAP` で開く設定ページから更新できます。

## この構成でできること

- ボタン短押しで、ペアリング済みPCへ文字列送信
- 設定用Wi-Fi APは起動中ずっと利用可能
- 設定ページ `http://192.168.4.1/` で送信文字列を更新
- 設定値は再起動後も保持
- BLE接続中なら設定ページからテスト送信
- 送信成功時にLEDが1回点灯
- 外部ライブラリなしで、Arduino IDEとESP32ボードパッケージだけで構築
- 設定用Wi-Fi APはオープンネットワーク

## 想定ハードウェア

- BLE対応のESP32ボード
- タクトスイッチ 1個
- LED 1個
- LED用抵抗 1本

推奨配線:

- `GPIO21` と `GND` の間にスイッチ
- スイッチは `INPUT_PULLUP` 前提なので外付けプルアップ抵抗は不要
- `GPIO23` - 330Ω程度の抵抗 - LEDアノード
- LEDカソード - `GND`

`ESP32-S2` のように Bluetooth 非対応のボードでは動きません。

## 操作仕様

- 短押し: 保存済み文字列をBLE HIDで送信
- 設定用Wi-Fi APは常時有効

## Wi-Fi設定

- SSID: `ESP32-KeyConfig`
- Password: なし
- URL: `http://192.168.4.1/`

スマホやPCでこのAPへ接続すると、OSによってはキャプティブポータルとして自動表示されます。自動表示されない場合はブラウザで `192.168.4.1` を開いてください。オープンネットワークなので、設置場所には注意してください。

## 文字列仕様

このサンプルで保存できるのは以下です。

- ASCII文字
- 改行
- 最大256文字

理由:

- BLE HIDキーボードは「文字列そのもの」ではなく「キー入力」を送ります。
- 日本語や絵文字のようなUTF-8文字列は、相手側IMEやキーボード配列に依存し、期待通りに入力されません。
- 安定動作を優先し、このサンプルではASCIIに限定しています。

## プロジェクト構成

- `ESP32-BLE-Keybord.ino`: Arduino IDEで直接開くメインスケッチ

## Arduino IDE 準備

必要なもの:

- Arduino IDE
- Espressif Systems の `esp32` ボードパッケージ

別途インストールするライブラリ:

- なし

ESP32ボードパッケージに含まれるものをそのまま使います:

- `BLEDevice`
- `BLEHIDDevice`
- `BLESecurity`
- `BLE2902`
- `HIDTypes`
- `HIDKeyboardTypes`
- `WiFi`
- `WebServer`
- `Preferences`
- `DNSServer`

## 書き込み手順

1. Arduino IDEでこのフォルダを開く
2. `ESP32-BLE-Keybord.ino` が自動で開くことを確認する
3. ボードマネージャで `esp32 by Espressif Systems` をインストールする
4. 使用するESP32ボードを選択する
5. `ESP32-BLE-Keybord.ino` の定数を必要に応じて編集する
6. スケッチをビルドしてESP32へ書き込む
7. PCやタブレットから `ESP32 Keybord` をBluetoothキーボードとしてペアリングする
8. ボタン短押しで文字列送信を確認する

## 主要な設定値

`ESP32-BLE-Keybord.ino` 冒頭の定数を変更すると挙動を調整できます。

- `BUTTON_PIN`
- `LED_PIN`
- `MAX_TEXT_LENGTH`
- `AP_SSID`
- `BLE_DEVICE_NAME`

## LED仕様

- プルアップ設定のタクトスイッチを前提
- 文字列送信が成功したときだけLEDが1回点灯
- 既定値では `GPIO23` をLED出力に使用

外付けLEDを使う場合は、`LED_PIN` と `LED_ACTIVE_HIGH` を実配線に合わせて変更してください。
点灯時間は `LED_ON_MS` で変更できます。
