/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
/*
  UnitTest for AdapterSPI::transferWithTransaction
  No device is needed: the MOSI signal is also driven to the MISO pin and read back inside the chip (GPIO matrix).
  ESP-IDF: one output-capable port pin as MISO (SCLK / MOSI stay inside the chip).
  Arduino: three output-capable PortB / PortC pins (SPIClass::begin on core 2.x puts unset pins on the default pins).
*/
#include <gtest/gtest.h>
#include <M5Unified.h>
#include <M5UnitUnified.hpp>
#include <m5_unit_component/adapter_spi.hpp>
#include <SPI.h>
#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_rom_gpio.h>
#include <soc/soc_caps.h>
#include <soc/spi_periph.h>
#include <M5HAL.hpp>
#include <algorithm>
#include <cstdint>
#include <vector>
#include <wiring/m5_unit_unified_wiring.hpp>  // include last; uses M5Unified/M5HAL detected above

using namespace m5::unit;
namespace hal_error = m5::hal::error;

namespace {

// Inline (<= 4), one chunk (<= 64) and split into 64 byte chunks; with remainders over 4 bytes that are not a
// multiple of 4 (on the ESP32 the DMA writes whole words, so these could overrun an rx buffer)
constexpr size_t lengths[] = {1, 3, 4, 5, 7, 63, 64, 65, 69, 127, 130};

// Bytes after the rx data that must stay untouched
constexpr size_t guard_size{8};
constexpr uint8_t guard_byte{0xA5};

struct LoopbackPins {
    int sclk{-1}, mosi{-1}, miso{-1};
};

// The ESP32 PSRAM uses G16 / G17 (e.g. Fire PortC)
bool is_psram_pin(const int pin)
{
#if defined(CONFIG_IDF_TARGET_ESP32)
    return psramFound() && (pin == 16 || pin == 17);
#else
    (void)pin;
    return false;
#endif
}

// Distinct output-capable port pins: PortB / PortC, then PortA if requested and it is not the internal I2C bus
std::vector<int> free_port_pins(const bool with_port_a)
{
    std::vector<m5::pin_name_t> names{m5::pin_name_t::port_b_pin1, m5::pin_name_t::port_b_pin2,
                                      m5::pin_name_t::port_c_pin1, m5::pin_name_t::port_c_pin2};
    if (with_port_a && !m5::unit::wiring::portASharesInternalI2C()) {
        names.push_back(m5::pin_name_t::port_a_pin1);
        names.push_back(m5::pin_name_t::port_a_pin2);
    }
    std::vector<int> pins;
    for (const auto name : names) {
        const int pin = M5.getPin(name);
        if (pin >= 0 && GPIO_IS_VALID_OUTPUT_GPIO(pin) && !is_psram_pin(pin) &&
            std::find(pins.begin(), pins.end(), pin) == pins.end()) {
            pins.push_back(pin);
        }
    }
    return pins;
}

// Three PortB / PortC pins (all three are driven; e.g. Core PortB G36 is input only)
LoopbackPins arduino_pins()
{
    const auto pins = free_port_pins(false);
    if (pins.size() < 3) {
        return LoopbackPins{};
    }
    LoopbackPins p{};
    p.sclk = pins[0];
    p.mosi = pins[1];
    p.miso = pins[2];
    return p;
}

// Drive the MISO pin with the MOSI signal too and read it back as MISO
void loop_back(const int miso, const spi_host_device_t host)
{
    esp_rom_gpio_pad_select_gpio(miso);
    gpio_set_direction(static_cast<gpio_num_t>(miso), GPIO_MODE_INPUT_OUTPUT);
    esp_rom_gpio_connect_out_signal(miso, spi_periph_signal[host].spid_out, false, false);
    esp_rom_gpio_connect_in_signal(miso, spi_periph_signal[host].spiq_in, false);
}

std::vector<uint8_t> make_pattern(const size_t n)
{
    std::vector<uint8_t> v(n);
    for (size_t i = 0; i < n; ++i) {
        v[i] = static_cast<uint8_t>(0x5A ^ (i * 7));
    }
    return v;
}

bool guard_intact(const std::vector<uint8_t>& buf, const size_t n)
{
    return std::all_of(buf.begin() + n, buf.end(), [](const uint8_t v) { return v == guard_byte; });
}

// tx/rx, nullptr tx (0xFF dummy) and nullptr rx for each length
void check_transfer(AdapterSPI& adapter, const char* label)
{
    adapter.beginTransaction();
    for (const auto n : lengths) {
        const auto tx = make_pattern(n);
        std::vector<uint8_t> rx(n + guard_size, guard_byte);

        EXPECT_EQ(adapter.transferWithTransaction(tx.data(), rx.data(), n), hal_error::error_t::OK)
            << label << " n:" << n;
        EXPECT_TRUE(std::equal(tx.begin(), tx.end(), rx.begin())) << label << " n:" << n;
        EXPECT_TRUE(guard_intact(rx, n)) << label << " n:" << n;

        std::fill(rx.begin(), rx.end(), guard_byte);
        EXPECT_EQ(adapter.transferWithTransaction(nullptr, rx.data(), n), hal_error::error_t::OK)
            << label << " n:" << n;
        EXPECT_TRUE(std::all_of(rx.begin(), rx.begin() + n, [](const uint8_t v) { return v == 0xFF; }))
            << label << " n:" << n;
        EXPECT_TRUE(guard_intact(rx, n)) << label << " n:" << n;

        EXPECT_EQ(adapter.transferWithTransaction(tx.data(), nullptr, n), hal_error::error_t::OK)
            << label << " n:" << n;
    }
    adapter.endTransaction();
}

// ESP-IDF implementation on a bus with or without DMA; false if no SPI host is free
bool check_espidf(const int miso, const spi_dma_chan_t dma, const char* label)
{
    spi_bus_config_t bus{};
    bus.mosi_io_num     = -1;
    bus.miso_io_num     = miso;
    bus.sclk_io_num     = -1;
    bus.quadwp_io_num   = -1;
    bus.quadhd_io_num   = -1;
    bus.max_transfer_sz = 256;

    spi_host_device_t host = SPI2_HOST;
    esp_err_t err          = spi_bus_initialize(host, &bus, dma);
#if SOC_SPI_PERIPH_NUM > 2
    if (err == ESP_ERR_INVALID_STATE) {
        host = SPI3_HOST;
        err  = spi_bus_initialize(host, &bus, dma);
    }
#endif
    if (err == ESP_ERR_INVALID_STATE) {  // Every host is in use (e.g. by the LCD)
        M5_LOGW("No free SPI host");
        return false;
    }
    if (err != ESP_OK) {
        ADD_FAILURE() << label << " spi_bus_initialize:" << err;
        return true;
    }

    spi_device_interface_config_t dev{};
    dev.clock_speed_hz = 1000000;
    dev.mode           = 0;
    dev.spics_io_num   = -1;
    dev.queue_size     = 1;
    spi_device_handle_t handle{};
    err = spi_bus_add_device(host, &dev, &handle);
    if (err == ESP_OK) {
        loop_back(miso, host);
        {
            AdapterSPI adapter(handle, GPIO_NUM_NC);
            check_transfer(adapter, label);
        }
        EXPECT_EQ(spi_bus_remove_device(handle), ESP_OK) << label;
    } else {
        ADD_FAILURE() << label << " spi_bus_add_device:" << err;
    }
    EXPECT_EQ(spi_bus_free(host), ESP_OK) << label;
    gpio_reset_pin(static_cast<gpio_num_t>(miso));
    return true;
}

}  // namespace

// Test: ESP-IDF implementation (ESPIDFImpl) on buses without and with DMA
TEST(AdapterSPI, TransferWithTransactionESPIDF)
{
    const auto pins = free_port_pins(true);
    if (pins.empty()) {
        GTEST_SKIP() << "No free port pin for the loopback";
    }
    if (!check_espidf(pins[0], SPI_DMA_DISABLED, "ESP-IDF no DMA") ||
        !check_espidf(pins[0], SPI_DMA_CH_AUTO, "ESP-IDF DMA")) {
        GTEST_SKIP() << "No free SPI host";
    }
}

// Test: Arduino implementation (SPIClassImpl)
TEST(AdapterSPI, TransferWithTransactionArduino)
{
    const auto p = arduino_pins();
    if (p.sclk < 0) {
        GTEST_SKIP() << "No PortB / PortC pins for the loopback";
    }
    // Use a bus other than the one M5GFX gives the LCD (VSPI = SPI3 on the ESP32, SPI2 on the others)
#if defined(CONFIG_IDF_TARGET_ESP32)
    SPIClass spi(HSPI);
    const spi_host_device_t host = SPI2_HOST;
#elif SOC_SPI_PERIPH_NUM > 2
    SPIClass spi(HSPI);
    const spi_host_device_t host = SPI3_HOST;
#else
    if (M5.getDisplayCount()) {
        GTEST_SKIP() << "The only SPI bus may be used by the LCD";
    }
    SPIClass spi(FSPI);
    const spi_host_device_t host = SPI2_HOST;
#endif
    spi.begin(p.sclk, p.miso, p.mosi, -1);  // void on Arduino core 2.x
    EXPECT_NE(spi.bus(), nullptr);
    if (!spi.bus()) {
        return;
    }
    loop_back(p.miso, host);
    {
        AdapterSPI adapter(spi, SPISettings(1000000, MSBFIRST, SPI_MODE0), GPIO_NUM_NC);
        check_transfer(adapter, "Arduino");
    }
    spi.end();
    gpio_reset_pin(static_cast<gpio_num_t>(p.miso));
}
