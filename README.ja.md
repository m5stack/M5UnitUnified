# M5UnitUnified

[English](README.md)

**M5Stack に色々な M5 ユニットをつないで扱う為の新たなアプローチ**  
M5Stack シリーズ、 M5Unitシリーズの為のライブラリです。

## 概要
M5UnitUnified は、様々な M5 ユニット製品を統一的に扱うためのライブラリです。

### APIの統一化
各ユニットの外部ライブラリは、それぞれ独自の API デザインがされています。  
基本的なAPIを統一し、すべてのユニットが同じように扱えるようにします。

### 接続と通信の統一化
各ユニットの外部ライブラリは独自の通信機能と前提条件が必要です。  
前提条件や通信方法を統一化します。  
将来的には[M5HAL(Hardware Abstraction Layer)](https://github.com/m5stack/M5HAL)と連携し、各ユニットとの通信を統一する予定です。

### ライセンスの統一化
各ユニットの外部ライブラリのライセンスは様々な物が混在しています。  
すべてのM5UnitUnifiedおよび関連ライブラリは、[MITライセンス](LICENSE)下にあります。

## インストール方法
Arduino/PlatformIO のライブラリマネージャーに登録されています

### ArduinoIDE
1. ライブラリマネージャから使用したいユニットのライブラリ (M5Unit-Foo) を選択してください

依存する M5UnitUnified 関連のライブラリは自動で DL されます

### PlatformIO
1. platformio.ini の lib\_deps に記述してください
```ini
lib_deps=m5stack/M5Unit-foo ;使用したいユニットのライブラリ
```

依存する M5UnitUnified 関連のライブラリは自動で DL されます

#### CoreMatrix (ESP32-C61)
pioarduino 55.03.x で CoreMatrix に使う場合は、`-march=rv32imac_zicsr_zifencei -mabi=ilp32` をコンパイル・アセンブル・リンクのフラグに追加してください
([pio_c61_project/c61_march.py](pio_c61_project/c61_march.py) を参照)。無いと起動直後に `Illegal instruction` で停止します。pioarduino 61.04.00 以降では不要です

このリポジトリの CoreMatrix 用テスト env はルートの `platformio.ini` ではなく [pio_c61_project](pio_c61_project) にあります。
pioarduino は ESP32-C61 の Arduino ライブラリを ESP-IDF でビルドし、その際にプロジェクトディレクトリの `CMakeLists.txt` を使用・削除します。
ルートにはこのライブラリ (ESP-IDF component) の `CMakeLists.txt` があるためです

```sh
pio test -d pio_c61_project -e test_CoreMatrix
```

VSCode では `pio_c61_project` を開いてください (またはワークスペースに追加)

> [!NOTE]
> 現行の pioarduino (55.03.x) 向けの暫定的な構成であり、今後のリリースで変更される可能性があります

## 使い方

各ユニットのリポジトリの例も参照のこと。

### Unit コンポーネントを UnitUnified とともに使用する (標準的な使用法)

#### Wire 使用のユニット

```cpp
// 他のユニットを使用する場合、インクルードファイル (*1)、インスタンス (*2)、値の取得 (*3) を変更する
#include <M5Unified.h>
#include <M5UnitUnified.h>
#include <M5UnitUnifiedENV.h>  // *1 使用するユニットのヘッダ

m5::unit::UnitUnified Units;
m5::unit::UnitCO2 unit;  // *2 使用するユニットのインスタンス

void setup() {
    M5.begin();

    auto pin_num_sda = M5.getPin(m5::pin_name_t::port_a_sda);
    auto pin_num_scl = M5.getPin(m5::pin_name_t::port_a_scl);
    M5_LOGI("getPin: SDA:%u SCL:%u", pin_num_sda, pin_num_scl);
    Wire.end();
    Wire.begin(pin_num_sda, pin_num_scl, 400 * 1000U);

    if (!Units.add(unit, Wire)  // unit を UnitUnified マネージャへ追加
        || !Units.begin()) {    // ユニットの始動
        M5_LOGE("Failed to add/begin");
    }
}

void loop() {
    M5.update();
    Units.update();
    if (unit.updated()) {
        // *3 ユニット固有の計測値の取得
        M5.Log.printf("CO2:%u Temp:%f Hum:%f\n", unit.co2(), unit.temperature(), unit.humidity());
    }
}
```

#### I2C_Class (M5Unified 内部 I2C) 使用のユニット
```cpp
// M5Paper 内蔵 SHT30 センサを M5Unified の In_I2C 経由で読み取る例
#include <M5Unified.h>
#include <M5UnitUnified.h>
#include <M5UnitUnifiedENV.h>  // *1 使用するユニットのヘッダ

m5::unit::UnitUnified Units;
m5::unit::UnitSHT30 unit;  // *2 使用するユニットのインスタンス

void setup() {
    M5.begin();

    // M5Unified の In_I2C（内部 I2C バス）を使用
    // ピンや周波数の手動設定は不要
    if (!Units.add(unit, M5.In_I2C)  // I2C_Class を使用してユニットを追加
        || !Units.begin()) {
        M5_LOGE("Failed to add/begin");
    }
}

void loop() {
    M5.update();
    Units.update();
    if (unit.updated()) {
        // *3 ユニット固有の計測値の取得
        M5.Log.printf("Temp:%f Hum:%f\n", unit.temperature(), unit.humidity());
    }
}
```

#### M5HAL Bus (SoftwareI2C) 使用のユニット
```cpp
// 他のユニットを使用する場合、インクルードファイル (*1)、インスタンス (*2)、値の取得 (*3) を変更する
#include <M5Unified.h>
#include <M5UnitUnified.h>
#include <M5UnitUnifiedENV.h>  // *1 使用するユニットのヘッダ
#include <M5HAL.hpp>

m5::unit::UnitUnified Units;
m5::unit::UnitCO2 unit;  // *2 使用するユニットのインスタンス

void setup() {
    M5.begin();

    auto pin_num_sda = M5.getPin(m5::pin_name_t::port_a_sda);
    auto pin_num_scl = M5.getPin(m5::pin_name_t::port_a_scl);

    m5::hal::bus::I2CBusConfig i2c_cfg;
    i2c_cfg.pin_sda = m5::hal::gpio::getPin(pin_num_sda);
    i2c_cfg.pin_scl = m5::hal::gpio::getPin(pin_num_scl);
    auto i2c_bus    = m5::hal::bus::i2c::getBus(i2c_cfg);

    if (!Units.add(unit, i2c_bus ? i2c_bus.value() : nullptr)  // M5HAL Bus を使用してユニットを追加
        || !Units.begin()) {
        M5_LOGE("Failed to add/begin");
    }
}

void loop() {
    M5.update();
    Units.update();
    if (unit.updated()) {
        // *3 ユニット固有の計測値の取得
        M5.Log.printf("CO2:%u Temp:%f Hum:%f\n", unit.co2(), unit.temperature(), unit.humidity());
    }
}
```

#### GPIO 使用のユニット

```cpp
// 他のユニットを使用する場合、インクルードファイル (*1)、インスタンス (*2)、値の取得 (*3) を変更する
#include <M5Unified.h>
#include <M5UnitUnified.h>
#include <M5UnitUnifiedTUBE.h> // *1 使用するユニットのヘッダ

m5::unit::UnitUnified Units;
m5::unit::UnitTubePressure unit; // *2 使用するユニットのインスタンス

void setup()
{
    M5.begin();

    // PortB if available, PortA if not
    auto pin_num_gpio_in  = M5.getPin(m5::pin_name_t::port_b_in);
    auto pin_num_gpio_out = M5.getPin(m5::pin_name_t::port_b_out);
    if (pin_num_gpio_in < 0 || pin_num_gpio_out < 0) {
        M5_LOGW("PortB is not available");
        Wire.end();
        pin_num_gpio_in  = M5.getPin(m5::pin_name_t::port_a_pin1);
        pin_num_gpio_out = M5.getPin(m5::pin_name_t::port_a_pin2);
    }

    if (!Units.add(unit, pin_num_gpio_in, pin_num_gpio_out) // Add unit to UnitUnified manager
        || !Units.begin()) { // Begin each unit
        M5_LOGE("Failed to add/begin");
    }
}

void loop()
{
    M5.update();
    Units.update();
    if (unit.updated()) {
        // *3 ユニット固有の計測値の取得
        M5.Log.printf("Pressure:%.2f\n", unit.pressure());
    }
}
```

#### UART(Serial) 使用のユニット

```cpp
// 他のユニットを使用する場合、インクルードファイル (*1)、インスタンス (*2)、API呼び出し (*3) を変更する
#include <M5Unified.h>
#include <M5UnitUnified.h>
#include <M5UnitUnifiedFINGER.h> // *1 使用するユニットのヘッダ

m5::unit::UnitUnified Units;
m5::unit::UnitFinger unit; // *2 使用するユニットのインスタンス

void setup()
{
    M5.begin();

    // PortC if available, PortA if not
    auto pin_num_in  = M5.getPin(m5::pin_name_t::port_c_rxd);
    auto pin_num_out = M5.getPin(m5::pin_name_t::port_c_txd);
    if (pin_num_in < 0 || pin_num_out < 0) {
        M5_LOGW("PortC is not available");
        Wire.end();
        pin_num_in  = M5.getPin(m5::pin_name_t::port_a_pin1);
        pin_num_out = M5.getPin(m5::pin_name_t::port_a_pin2);
    }

#if SOC_UART_NUM > 2
    auto& s = Serial2;
#elif SOC_UART_NUM > 1
    auto& s = Serial1;
#else
#error "Not enough Serial"
#endif
    s.end();
    // 備考: ユニットによって初期化パラメータは異なる
    s.begin(19200, SERIAL_8N1, pin_num_in, pin_num_out);

    if (!Units.add(unit, s) // Add unit to UnitUnified manager
        || !Units.begin()) { // Begin each unit
        M5_LOGE("Failed to begin");
    }
}

void loop() {
    M5.update();
    Units.update();
    // *3 任意の API 呼び出し...
}

```

#### SPI 使用のユニット

```cpp
// 他のユニットを使用する場合、インクルードファイル (*1)、インスタンス (*2)、API呼び出し (*3) を変更する
#include <M5Unified.h>
#include <M5UnitUnified.h>
#include <M5UnitUnifiedFoo.h> // *1 使用するユニットのヘッダ

m5::unit::UnitUnified Units;
m5::unit::UnitFoo unit; // *2 使用するユニットのインスタンス

void setup()
{
    M5.begin();

    if (!SPI.bus()) {
        auto spi_sclk = M5.getPin(m5::pin_name_t::sd_spi_sclk);
        auto spi_mosi = M5.getPin(m5::pin_name_t::sd_spi_mosi);
        auto spi_miso = M5.getPin(m5::pin_name_t::sd_spi_miso);
        M5_LOGI("getPin: %d,%d,%d", spi_sclk, spi_mosi, spi_miso);
        SPI.begin(spi_sclk, spi_miso, spi_mosi);
    }

    // 備考: ユニットによって初期化パラメータは異なる
    SPISettings settings = {10000000, MSBFIRST, SPI_MODE1};
    if (!Units.add(unit, SPI, settings) || !Units.begin()) {
        M5_LOGE("Failed to begin");
        while (true) {
            m5::utility::delay(10000);
        }
    }
}

void loop() {
    M5.update();
    Units.update();
    // *3 任意の API 呼び出し...
}
```


## サポートされているもの
### サポートされるフレームワーク
- Arduino (Arduino-ESP32 2.x / 3.x)
- ESP-IDF native (5.1 以降)

> **NOTE:** ESP-IDF native でのビルドは ESP-IDF **5.1 以降** (5.x および 6.x) を対象としています。
> ESP32-P4 は ESP-IDF **5.3 以降**が必要です (5.5.7 以降か 6.1 を推奨。それより前の版は ESP32-P4 で起動に失敗することがあります。[esp-idf#19020](https://github.com/espressif/esp-idf/issues/19020))。ESP32-C5 は ESP-IDF **5.5 以降**、ESP32-C61 は ESP-IDF **5.5.2 以降**が必要です。
> CoreP4X (ESP32-P4 rev 3) は ESP-IDF **5.5 以降**が必要です。
> NessoN1 の `wiring::addHatI2C` は HatPort (ESP32-C6 の LP I2C) を使います。ESP-IDF native では ESP-IDF **5.3 以降**、Arduino では Arduino-ESP32 **3.2 以降**が必要です。

将来的には Wire クラス等を直接使わず、全て M5HAL 経由で接続を行えるようになる予定です。

### サポートされる通信
- I2C TwoWire class による
- I2C I2C_Class (M5Unified In_I2C/Ex_I2C) による
- I2C M5HAL Bus (SoftwareI2C を含む) による
- I2C ESP-IDF I2C master bus ハンドル (`i2c_master_bus_handle_t`、ESP-IDF 5.2 以降) による
- I2C ESP-IDF 旧 I2C ドライバのポート (`i2c_port_t`、ESP-IDF 5.1 以前) による
- GPIO (現在は各ユニットに必要な機能のみ搭載）
- UART HardwareSerial class による
- UART ESP-IDF UART ドライバのポート (`uart_port_t`) による
- SPI SPI class による
- SPI ESP-IDF SPI デバイスハンドル (`spi_device_handle_t`) による

> **NOTE:** M5Unified は必須ではありません。M5Unified がなくてもビルドできますが、次のものは使えません。
> - I2C_Class (`M5.In_I2C` / `M5.Ex_I2C`) による I2C は、M5Unified がビルドに含まれているときだけ有効です。
> - wiring helper (`src/wiring/m5_unit_unified_wiring.hpp`) のうち、ボードに合わせてピンを選ぶもの: ピンを返す関数 (`i2cPins()` など) と `addI2C()` / `addGPIO()` / `addUART()` / `addSPI()` / `addHat*()`。これらは、そのヘッダより前に `<M5Unified.h>` を include したときだけ有効です。ピンやバスを渡して使う関数 (`i2cWire()` / `spiBus()` / `ensureI2CBus()` など) は、M5Unified がなくても使えます。
>
> I2C_Class による I2C は、M5Unified が使っている M5GFX の I2C 実装で動きます。

### サポートされるデバイス,ユニット
[Wiki](https://github.com/m5stack/M5UnitUnified/wiki/)を参照


## Examples
使用例は各ユニットのリポジトリ (M5Unit-ENV, M5Unit-HEART 等) を参照してください。


## Doxygen ドキュメント

[GitHub Pages](https://m5stack.github.io/M5UnitUnified/)

あなたのローカルマシンでドキュメントを生成したい場合は、以下のコマンドを実行してください。
```
bash docs/doxy.sh
```
docs/html の下に出力されます。  
Git コミットのハッシュを html に出力したい場合は、 git クローンしたフォルダに対して実行してください。

### 必要な物
- [Doxygen](https://www.doxygen.nl/)
- [Git](https://git-scm.com/)

