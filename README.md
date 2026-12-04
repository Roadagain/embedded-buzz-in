# embedded-buzz-in
早押し機の組み込みプログラム

## Stream Deck・PCとの連携

PC上のHTTP中継プログラムを使うと、Stream DeckからUSBシリアル経由でリセット・正解・不正解・入力受付モードの切替を操作できます。macOSでは先頭の押下や不正解後の繰り上がりに合わせてPCで効果音も再生できます。

環境構築、起動、Stream Deckの設定、接続状態・現在のモードの確認については [中継プログラムの使い方](bridge/README.md) を参照してください。

## 子機2台の構成

親機には ESP32-DevKitC V4（ESP32-WROOM-32）と、MCP23017を2枚（LED用・導通確認用に各1枚）使用します。PCとは USB で接続し、試作機への給電とスケッチの書き込みに使います。各子機は3.5 mm TRRS（4極）ジャック、モーメンタリの常開スイッチ、赤色LED、330 Ω抵抗で構成します。MCP23017の通常GPIO出力でLEDを駆動します。

### 配線

親機と各子機を4極のストレートケーブルで1対1に接続します。ジャックの端子はプラグとの導通で特定してください。配線とケーブルの抜き差しは親機の電源を切った状態で行います。

| TRRS端子 | 親機・子機1ポート | 親機・子機2ポート | 各子機側 |
| --- | --- | --- | --- |
| Tip（先端） | GPIO32 | GPIO33 | スイッチの片端 |
| Ring 1 | LED用MCP23017（0x20）のGPA0 | LED用MCP23017（0x20）のGPA1 | LEDのアノード（＋） |
| Ring 2 | 導通確認用MCP23017（0x21）のGPA0 | 導通確認用MCP23017（0x21）のGPA1 | Sleeveへ直結 |
| Sleeve（根元） | GND | GND | スイッチのもう片端・330 Ω抵抗経由でLEDのカソード（−） |

330 Ω抵抗は子機側に各1本、`LEDカソード → 330 Ω → Sleeve` の順に入れます。スイッチのGNDはこの抵抗を通さずSleeveへ直結します。抵抗はLEDの電流制限用で、親機から子機内抵抗までの配線が短絡した場合の出力電流は制限しません。LEDの定格・実測電流・明るさを確認してください。従来のGPIO23/16からのLED配線は外します。子機1・2のRing 2による導通確認は専用のMCP23017で行います。従来のGPIO12/14からの導通確認配線は外します。

LED用・導通確認用のMCP23017は親機内で次のように並列接続し、電源・GND・I²Cを共有します。

| ESP32 | LED用MCP23017 | 導通確認用MCP23017 |
| --- | --- | --- |
| 3V3 | VDD（モジュールでは3.3 V対応の電源端子） | VDD（モジュールでは3.3 V対応の電源端子） |
| GND | VSS / GND | GND |
| GPIO25 | SDA | SDA |
| GPIO26 | SCL | SCL |

3V3・GND・GPIO25・GPIO26・GPIO32・GPIO33はすべてESP32-DevKitC V4の3V3側ヘッダー（J2）にあります。GNDは同じ列のIO12とIO13の間にある端子を使えます。I²Cは `Wire.begin(25, 26)` で初期化します。以前のSDA=GPIO21・SCL=GPIO19、子機ボタン=GPIO22/18から配線を変更した後は、更新したファームウェアを再度書き込んでください。

LED用MCP23017は **A0・A1・A2をすべてGND** に固定し、アドレスを `0x20` にします。**RESETは3.3 Vへプルアップ**し、浮かせないでください（モジュールに搭載済みならその回路を確認）。SDA/SCLのプルアップ先も3.3 Vにそろえます。単体ICの場合はVDD–VSS間に0.1 µFのデカップリングコンデンサを近接配置し、I²Cのプルアップを用意します。INTA/INTBは使用しません。モジュールの型番は未記録のため、電源端子名・抵抗・RESET回路は使用基板で確認してください。

子機1のRing 1をGPA0、子機2をGPA1へ移します。旧LED用AW9523はバスから外します。HIGHで点灯、LOWで消灯し、子機側の330 Ω抵抗と共通GNDは維持します。初期化ではBANK=0に設定し、割り込み・内部プルアップを無効化、出力ラッチをLOWにしてから出力化します。GPA2〜6・GPB0〜6は入力、出力専用のGPA7/GPB7はLOW出力にして未接続にします（[MCP23017公式データシート §3.5.1](https://ww1.microchip.com/downloads/aemDocuments/documents/APID/ProductDocuments/DataSheets/MCP23017-Data-Sheet-DS20001952.pdf)）。設定は `firmware/led_outputs.cpp` を参照してください。

MCP23017にはAdafruit BusIOの転送APIを使い、初期化の各書き込みと運用中の書き込みの成功可否を確認します。専用MCP23017ライブラリの追加は不要です。導通確認側は別のMCP23017（0x21）の内部プルアップを使います。旧LED用・導通確認用AW9523はバスから外します。

実機で、初期化・早押し時の点滅・2着の点灯と、電源投入・リセット時の片側／両側／未接続それぞれの起動LEDチェックが正常であることを確認済みです。LEDは明るさから問題ないと判断していますが、LED電流と2灯同時点灯時の電流は未実測です。正誤判定・モード切替は自動テストで検証しています。

子機1のボタンはGPIO32とGNDの間に、子機2のボタンはGPIO33とGNDの間に接続します。スイッチ入力には ESP32 の内部プルアップを使用します。ピンの位置は [ESP32-DevKitC V4 のピン配置](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html) を参照してください。

### 書き込み

Arduino IDEのライブラリマネージャーで **Adafruit BusIO** と **DFRobotDFPlayerMini 1.0.6** をインストールします。`firmware/firmware.ino` を開き、ESP32 Arduino コアの **ESP32 Dev Module** と親機のシリアルポートを選びます。Arduino CLI でも実行できます。`PORT` は `arduino-cli board list` で確認したポートに置き換えてください。

```sh
arduino-cli lib install "Adafruit BusIO"
arduino-cli lib install "DFRobotDFPlayerMini@1.0.6"
arduino-cli compile --fqbn esp32:esp32:esp32 firmware
arduino-cli upload --fqbn esp32:esp32:esp32 --port PORT firmware
```

### DFPlayerによる起動音

起動時にDFR0299（DFPlayer Mini）で `start.mp3` を1回再生します。DFPlayerはファイル名を文字列で指定できないため、カード上では番号を付けて `/mp3/0001start.mp3` に配置します。元の音源ファイルの名前は変更せず、カードへコピーしたファイルだけを変更して構いません。[公式のファイル名規則](https://wiki.dfrobot.com/dfr0299/docs/20906)に従い、先頭の4桁 `0001` を再生コマンドで指定します。

| ESP32側 | DFPlayer側 |
| --- | --- |
| GPIO14 → 1 kΩ直列抵抗 | RX |
| GPIO34 | TX |
| 共通GND | 両方のGND端子 |
| 安定した3.3 Vまたは5 V電源 | VCC |
| スピーカーの片方の線 | SPK1 |
| スピーカーのもう片方の線 | SPK2 |

スピーカーは1個だけ接続し、どちらの線もGNDやESP32のGPIOへ接続しません。以前の直接発音用の330 Ω抵抗は外します。電源の動作範囲は3.2〜5.0 Vです。ESP32の3V3端子から給電する場合は再生時の電圧低下に注意し、小音量から試してください。DFPlayerのVCC–GND近くに0.1 µFと470 µFのコンデンサを並列配置する構成を推奨します。電解コンデンサの＋はVCCへ、−はGNDへ接続します。ESP32をUSB給電しDFPlayerを別の5 V電源で給電する場合はGNDを共通にし、別電源の5 VをESP32の5V端子へ接続しません。

1. FAT16/FAT32形式の32 GB以下のmicroSDカードに `mp3` フォルダーを作り、音源を `0001start.mp3` という名前でコピーします。同じ `0001` で始まる別の音源は置かないでください。
2. macOSではコピー後に `dot_clean /Volumes/カード名` を実行して `._0001start.mp3` などの隠しファイルを取り除き、カードを安全に取り出します。
3. 電源を切ってカードを挿入し、配線を確認してファームウェアを書き込みます。
4. 電源投入またはENボタンで再起動し、起動直後に起動音が1回鳴ることを確認します。発音中も早押し入力とLED表示が動くことを確認してください。

通信は9600 bps・8N1です。[DFRobotDFPlayerMini 1.0.6](https://github.com/DFRobot/DFRobotDFPlayerMini)を使い、音量設定は `volume(10)`、起動音の再生は `playMp3Folder(1)` で行います。`begin(playerSerial, true, false)` でACKを有効にし、リセットと初期化時の接続確認は省きます。microSDだけを挿して使う構成とし、追加で200 ms待機する `outputDevice()` は呼びません。

固定の起動待ちやコマンド間隔は設けません。初期化直後に音量設定を送り、メインループでACKを受信してから再生指示を送ります。ACKはライブラリの `available()` で解析し、公開フィールド `_isSending` がfalseになったことを確認します。この処理は1.0.6の実装に依存するため、ライブラリ更新時はテストと実機での再確認が必要です。ACKを受信してから次のコマンドを送るため、ライブラリ内部の応答待ちループには入りません。音量設定のACKを500 ms以内に受信できなければ `ERROR audio_ack_timeout` を1回出力して再生指示を中止します。待機中も早押し入力・着順記録・LED表示を続けます。起動処理でLEDチェックを行う場合、ACKの処理はその終了後に始めます。

音源自体はDFPlayer側で再生します。物理リセットボタン・シリアル `r`・正誤判定・モード切替では起動音を繰り返しません。正解音・不正解音は未実装です。GPIO34には内部プルアップがないため、UART初期化前に `enableRxInternalPull(false)` を指定しています。

音量は `firmware/startup_sound.cpp` の `VOLUME = 10`（範囲0〜30）です。まずMSI28-12Rで小音量から試してください。青／白リードの小型スピーカーは許容入力が不明なため、音量をさらに下げて試します。カードの準備完了そのものは確認しないため、同時に電源を入れた場合などは起動音が鳴らない可能性があります。ACKに合わせて送信する構成での電源投入・ENリセット時の発音は実機で確認してください。

受信フレームの解析とチェックサム検証はライブラリに任せます。DFPlayerのエラーは従来どおり `ERROR audio_player code=番号`、通信フレームの異常は `ERROR audio_protocol type=番号` と出力します。再生成功の確認や自動再送は行いません。音量設定のACKを待っている間にDFPlayerのエラーや通信フレームの異常を受信した場合は、再生指示を中止します。DFPlayer未接続でも早押し処理は続きます。無音の場合はカード形式・音源の配置・共通GND・TX/RXの交差・電源を確認してください。音声処理はLED初期化失敗時も続きますが、その場合の早押し停止は既存仕様のままです。DFRobotDFPlayerMiniを使った起動音の再生は、固定待機を削除する前の構成で音量10にて実機確認済みです。

### 起動時の点灯チェック

起動時は導通確認を行い、導通ありと確認できた子機のLEDだけを、子機1、子機2の順に200 msずつ点灯します。未接続・状態不明の子機は点灯と待ち時間をスキップし、全消灯してから通常の入力受付を開始します。点灯の待ち時間は接続台数に応じて0 / 200 / 400 msです（I²C初期化・読み取り時間を除く）。点灯時間は `firmware/firmware.ino` の `STARTUP_LED_ON_MS` で調整できます。

LED用MCP23017の初期化に失敗すると `BOOT` に続けて `ERROR led_init_failed` を、点灯チェック中の書き込み失敗では `ERROR led_startup_failed` を出力し、入力受付を開始しません。配線と電源を確認して親機を再起動してください。運用中の書き込み失敗では `ERROR led_write_failed` を連続した失敗につき1回出力し、以降のloopで現在の表示状態を再送します。ボタン入力は継続します。通信断中は消灯できず表示が残る可能性があります。

チェック中の子機ボタンの押下は記録しません。押したままチェックが終了した場合は、一度離してから押し直してください。`PRESS` の経過時間はチェック終了後の入力受付開始を起点にします。シリアル出力は `BOOT`、点灯チェック前に子機1・2の導通確認結果、終了後に `MODE mode=endless_chance` の順です。チェック中に受信したシリアルコマンドは、受信バッファに残っていれば終了後に処理します。通常のリセット・正解・不正解・モード切替では、この点灯チェックは繰り返しません。

実機では、電源を切って子機を接続してから起動し、子機1 → 子機2 → 全消灯の順になることを確認してください。片側のみ接続した場合はその子機のLEDのみ200 ms点灯し、両方未接続なら点灯せず入力受付を開始します。導通確認用MCP23017の初期化・読み取りに失敗した場合も、点灯をスキップして入力受付を開始します。

### 子機1・2の導通確認

導通確認用MCP23017は **A0を3.3 V、A1・A2をGND** に固定し、アドレスを `0x21` にします。RESETはLED側と同様に3.3 Vへプルアップするか、外部リセットを使わない場合は3.3 Vへ直結します。電源・GND・SDA・SCLはLED用ICと共有し、INTA/INTBは使用しません。

子機1のRing 2をGPA0、子機2をGPA1へ接続します。子機内のRing 2–Sleeve（GND）の直結は維持します。ファームウェアがGPA0/GPA1の内部プルアップを有効にし、LOWを導通あり、HIGHを導通なしとして扱います。

```text
導通確認用MCP23017の内部プルアップ ── GPA0またはGPA1 ── Ring 2 ── 子機内でSleeve（GND）へ
```

外付け1 kΩ抵抗なしで、MCP23017の内部プルアップのみを使用した導通確認が実機で安定することを確認済みです。現行2台の構成では外付け1 kΩ抵抗を使用しません。配線変更は電源を切って行ってください。ボタン操作・LED点滅中も導通検知が安定することを実機確認済みです。ケーブル・台数を変更した場合の動作は個別に確認してください。

初期化ではBANK=0、入力極性反転なし、割り込み無効に設定します。GPA0〜6・GPB0〜6は入力、GPA7/GPB7は出力専用なのでLOW出力・未接続にします。出力ラッチをLOWにしてから方向を設定し、検知線をHIGH出力にしません。ESP32だけを再起動した場合もBANK・方向・極性・内部プルアップを再設定します。

LED側で初期化したWireバス（SDA=25、SCL=26）を共有し、メインループで100 msごとにGPIOAを読み取ります。変化を最初に読み取ってから100 ms以上経過し、次の読み取りでも同じ状態なら確定します。ボタン割り込み内ではI²C通信しません。実装・アドレス・ピン設定は `firmware/continuity_inputs.cpp` にあります。

将来の最大10台化に向けた端子対応案は次のとおりです。**現在の実装は子機2台のみ**で、3台目以降の入力・表示・ポートB読み取りは未実装です。LED側・導通確認側ともにGPA7を飛ばし、同じ子機は両ICで同じピン名に揃えます。

| 子機 | LED用（0x20） | 導通確認用（0x21） |
| --- | --- | --- |
| 1 | GPA0 | GPA0 |
| 2 | GPA1 | GPA1 |
| 3 | GPA2 | GPA2 |
| 4 | GPA3 | GPA3 |
| 5 | GPA4 | GPA4 |
| 6 | GPA5 | GPA5 |
| 7 | GPA6 | GPA6 |
| 8 | GPB0 | GPB0 |
| 9 | GPB1 | GPB1 |
| 10 | GPB2 | GPB2 |

起動時の点灯チェック前に現在の状態を1回出力し、その後は100 ms間隔の連続する2回の読み取りで状態変化を確認したときだけ出力します。変化の通知まで通常約100〜200 msかかります。読み取りの間に起きた短い変化は検出できません。

```text
CONTINUITY child=1 connected=1
CONTINUITY child=2 connected=0
```

`connected=1` は導通あり、`connected=0` は導通なしです。確認対象はRing 2とSleeveの往復経路のみで、Tip・Ring 1やボタン・LEDの故障までは検出しません。結果はシリアルへ出力し、起動時の点灯対象を決めます。通常運用中の押下受付・着順・LED表示には影響しません。確認は電源を切って配線を変更し、再起動して行ってください。

初期化失敗では `ERROR continuity_init_failed` と各子機の `CONTINUITY child=番号 connected=unknown` を出力し、再起動まで導通確認を停止します。運用中の読み取り失敗では `ERROR continuity_read_failed` と両子機の状態不明を連続した失敗につき1回通知し、100 ms周期で再試行します。復旧後は連続する2回の読み取りで確認をやり直して確定状態を通知します。通信エラーを導通あり・なしとして扱いません。いずれの場合も早押し受付とLED表示は継続します。

### 入力受付モード

起動時はエンドレスチャンスモードです。シリアルコマンド `m` を送るたびに、エンドレスチャンスと1着のみを切り替えます。切替時は着順・LED・経過時間の起点をリセットし、繰り上がり待機も解除します。リセット・正解・不正解ではモードは変わりません。

| モード | LED | 不正解（`x`） | 正解（`o`） |
| --- | --- | --- | --- |
| エンドレスチャンス | 先頭が点滅、2着が点灯 | 先頭を外し、後続を繰り上げ | 全リセット |
| 1着のみ | 先頭のみ点滅、2着以降は消灯 | 全リセット | 全リセット |

1着のみモードでも後続の押下は着順として記録・出力しますが、回答者には繰り上げません。中継経由の切替と現在モードの確認方法は [中継プログラムの使い方](bridge/README.md) を参照してください。

### シリアル通信

Arduino IDEのシリアルモニターを115200 bpsで開きます。起動時の出力を確認するには、モニターを開いた状態でESP32基板のENボタンを押します。

```text
BOOT
CONTINUITY child=1 connected=1
CONTINUITY child=2 connected=1
MODE mode=endless_chance
PRESS child=1 rank=1 elapsed_ms=120
PRESS child=2 rank=2 elapsed_ms=145
RESET
```

`PRESS` には受け付けた子機番号、着順、最後のリセットからの経過時間を表示します。同じ子機の連打では追加のログは出ません。シリアルコマンド `r` を受信すると `RESET` を表示します。

コマンドは小文字1文字を受信すると即実行し、改行は不要です。CR・LFは無視し、それ以外の未定義の文字（空白を含む）には1文字ごとに `ERROR unknown_command` を返し、状態を変更しません。連続して受信した文字は順番に処理します。

| コマンド | 動作 | 出力 |
| --- | --- | --- |
| `r` | 着順・LED・経過時間の起点を全リセット | `RESET` |
| `o` | 先頭を正解として全リセット | `JUDGE result=correct child=子機番号` → `RESET` |
| `x` | 先頭を不正解とし、現在モードに応じて繰り上げまたは全リセット | 下記参照 |
| `m` | 入力受付モードを切り替えて全リセット | `MODE mode=切替後のモード` → `RESET` |

全リセットでは着順・LED・経過時間の起点をリセットします。`o` と `x` は、回答者がいない場合に `ERROR no_answerer` を返し、状態を変更しません。

エンドレスチャンスモードの `x` は現在の先頭を回答待ちから外し、`JUDGE result=wrong child=子機番号 next_child=次の1着の子機番号` を出力します。次の1着がいない場合は `next_child=0` です。不正解になった子機はすぐ消灯します。元の2着は1秒間点灯を維持してから、新しい先頭として点滅を開始します。後続は消灯を維持し、1秒後に点灯します。待機中も押下を受け付けます。外れた子機は離して押し直すと末尾に再参加できます。このモードの不正解では経過時間の起点を変更しません。

1着のみモードの `x` は `JUDGE result=wrong child=子機番号 next_child=0`、`RESET` の順に出力し、全リセットします。

モードの出力値は `endless_chance`（エンドレスチャンス）と `first_only`（1着のみ）です。起動時は `BOOT`、子機1・2の導通確認結果、点灯チェック後に `MODE mode=endless_chance` の順で出力します。`m` で切り替えると、次のように出力します。

```text
MODE mode=first_only
RESET
```

子機ボタンの押下はGPIOの立ち下がりで検出します。子機の着順は、割り込み処理が呼ばれた順に記録します。回答待ちにいる子機の追加押下は無視します。

子機ボタンは、押下後に離された状態（HIGH）が20 ms以上続くまで次の押下を受け付けません。解放確認中にLOWへ戻った場合は確認をやり直します。不正解・正解・リセット・モード切替でも、この制限を維持します。起動時から押されている子機も一度離す必要があります。最初の押下は待ち時間なしで記録し、立ち上がり・立ち下がりのCHANGE割り込みで解放時間を追跡します。確認時間は `firmware/buzzer_inputs.cpp` の `RELEASE_STABLE_MS` で調整できます。この処理は解放確認後に入るノイズによる誤押下を防ぐものではありません。

### ファームウェアの自動テスト

リポジトリのルートで、C++17対応のコンパイラを使って実行します。GPIO・I²Cドライバ・時刻・シリアルを模擬し、起動時の接続状態に応じた点灯・スキップ・入力受付開始、モード切替、リセット、両モードのLED・正誤判定、子機ボタンの解放確認、MCP23017の初期化失敗・書き込み失敗と再送、子機1・2の導通確認、チャタリング除去、検知用MCP23017の内部プルアップ・初期化・読み取り失敗と復旧を確認します。ESP32実機は使用しません。

音声のテストにはインストール済みのDFRobotDFPlayerMiniをリンクします。以下はmacOS/Linux向けです。第三者ライブラリは別途コンパイルし、プロジェクトのコードには警告をエラーとして扱う設定を適用します。

```sh
DFPLAYER_LIB="$(arduino-cli config get directories.user)/libraries/DFRobotDFPlayerMini"
c++ -std=c++17 -Ifirmware/tests -I"$DFPLAYER_LIB" \
  -c "$DFPLAYER_LIB/DFRobotDFPlayerMini.cpp" -o /tmp/embedded-buzz-in-dfplayer.o
for test in startup_check startup_sound mode_switch mode_judgment button_release led_outputs continuity; do
  c++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/tests -isystem "$DFPLAYER_LIB" \
    "firmware/tests/${test}_test.cpp" firmware/buzzer_inputs.cpp firmware/serial_commands.cpp firmware/led_outputs.cpp firmware/continuity_inputs.cpp firmware/startup_sound.cpp /tmp/embedded-buzz-in-dfplayer.o \
    -o "/tmp/embedded-buzz-in-${test}-test" && \
    "/tmp/embedded-buzz-in-${test}-test"
done
```
