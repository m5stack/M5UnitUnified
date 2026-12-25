/*
 * SPDX-FileCopyrightText: 2024 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
/*
  UnitTest for M5UnitComponent
*/
#include <gtest/gtest.h>
#include <M5UnitComponent.hpp>
#include <M5UnitUnified.hpp>
#include <m5_unit_component/adapter.hpp>
#include "unit_dummy.hpp"
#include <Wire.h>
#include <SPI.h>
#include <M5Unified.h>
#include <M5HAL.hpp>
#include <driver/uart.h>
#include <wiring/m5_unit_unified_wiring.hpp>  // include last; uses M5Unified/M5HAL detected above

using namespace m5::unit;

constexpr uint32_t I2C_FREQ{400000U};

// Board-aware connection helpers delegate to the m5::unit::wiring helper. Dogfooding it here also
// compile-checks the header and exercises it on real hardware.
static bool add_with_i2c(UnitUnified& units, Component& u)
{
    return m5::unit::wiring::addI2C(units, u, I2C_FREQ);  // default PortB = SoftwareI2C on NessoN1
}

static bool add_with_gpio(UnitUnified& units, Component& u)
{
    return m5::unit::wiring::addGPIO(units, u);
}

static bool add_with_uart(UnitUnified& units, Component& u)
{
    return m5::unit::wiring::addUART(units, u);
}

static bool add_with_spi(UnitUnified& units, Component& u)
{
    SPISettings settings{1000000, MSBFIRST, SPI_MODE0};
    return m5::unit::wiring::spiBus(units, u, SPI, settings);
}

// Boards without PortB / PortC whose PortA is the internal I2C bus have no GPIO / UART port:
// addGPIO() / addUART() must fail there instead of taking the internal I2C pins
static bool has_gpio_port()
{
    const auto p = m5::unit::wiring::gpioPins();
    return p.rx >= 0 && p.tx >= 0;
}

static bool has_uart_port()
{
    const auto p = m5::unit::wiring::uartPins();
    return p.rx >= 0 && p.tx >= 0;
}

// Test: I2C unit add/begin/update lifecycle (success path)
TEST(Component, Update)
{
    UnitUnified units;
    UnitDummy u;
    EXPECT_FALSE(u.isRegistered());

    {
        auto cfg = u.component_config();
        EXPECT_FALSE(cfg.self_update);  // false as default

        EXPECT_EQ(u.count, 0U);
        EXPECT_TRUE(add_with_i2c(units, u));

        units.update();  // Dont call u.update() because unit was not begun.
        EXPECT_EQ(u.count, 0U);

        EXPECT_TRUE(units.begin());
        units.update();  // Call u.update()
        EXPECT_EQ(u.count, 1U);

        cfg.self_update = true;
        u.component_config(cfg);
        cfg = u.component_config();
        EXPECT_TRUE(cfg.self_update);

        units.update();  // Don't call u.update()
        EXPECT_EQ(u.count, 1U);

        u.update();  // If component_config.self_update is true, you have to call it yourself
        EXPECT_EQ(u.count, 2U);
    }
}

// Test: assign should fail for units with wrong access attribute
TEST(Component, AssignFailMismatch)
{
    UnitUnified units;

    // GPIO unit should fail to assign via I2C
    {
        UnitDummyGPIO gpio_unit;
        EXPECT_TRUE(gpio_unit.canAccessGPIO());
        EXPECT_FALSE(gpio_unit.canAccessI2C());
        EXPECT_FALSE(add_with_i2c(units, gpio_unit));
    }

    // UART unit should fail to assign via I2C
    {
        UnitDummyUART uart_unit;
        EXPECT_TRUE(uart_unit.canAccessUART());
        EXPECT_FALSE(uart_unit.canAccessI2C());
        EXPECT_FALSE(add_with_i2c(units, uart_unit));
    }

    // SPI unit should fail to assign via I2C
    {
        UnitDummySPI spi_unit;
        EXPECT_TRUE(spi_unit.canAccessSPI());
        EXPECT_FALSE(spi_unit.canAccessI2C());
        EXPECT_FALSE(add_with_i2c(units, spi_unit));
    }

    // Unit with no access attribute should fail
    {
        UnitDummyNone none_unit;
        EXPECT_FALSE(none_unit.canAccessI2C());
        EXPECT_FALSE(none_unit.canAccessGPIO());
        EXPECT_FALSE(none_unit.canAccessUART());
        EXPECT_FALSE(none_unit.canAccessSPI());
        EXPECT_FALSE(add_with_i2c(units, none_unit));
    }
}

// Test: units with combined access attributes should succeed on matching bus
TEST(Component, AssignSuccessCombined)
{
    UnitUnified units;

    // I2C+SPI unit should succeed on I2C
    {
        UnitDummyI2CSPI i2cspi_unit;
        EXPECT_TRUE(i2cspi_unit.canAccessI2C());
        EXPECT_TRUE(i2cspi_unit.canAccessSPI());
        EXPECT_FALSE(i2cspi_unit.canAccessGPIO());
        EXPECT_FALSE(i2cspi_unit.canAccessUART());
        EXPECT_TRUE(add_with_i2c(units, i2cspi_unit));
    }

    // All-access unit should succeed on I2C
    {
        UnitDummyAll all_unit;
        EXPECT_TRUE(all_unit.canAccessI2C());
        EXPECT_TRUE(all_unit.canAccessGPIO());
        EXPECT_TRUE(all_unit.canAccessUART());
        EXPECT_TRUE(all_unit.canAccessSPI());
        EXPECT_TRUE(add_with_i2c(units, all_unit));
    }
}

// Test: GPIO unit add success
TEST(Component, AddGPIO)
{
    UnitUnified units;
    UnitDummyGPIO u;
    EXPECT_TRUE(u.canAccessGPIO());
    EXPECT_EQ(u.adapter()->type(), Adapter::Type::Unknown);
    if (has_gpio_port()) {
        EXPECT_TRUE(add_with_gpio(units, u));
        EXPECT_EQ(u.adapter()->type(), Adapter::Type::GPIO);
    } else {
        EXPECT_FALSE(add_with_gpio(units, u));
        EXPECT_EQ(u.adapter()->type(), Adapter::Type::Unknown);
    }
}

// Test: UART unit add success
TEST(Component, AddUART)
{
    UnitUnified units;
    UnitDummyUART u;
    EXPECT_TRUE(u.canAccessUART());
    EXPECT_EQ(u.adapter()->type(), Adapter::Type::Unknown);
    if (has_uart_port()) {
        EXPECT_TRUE(add_with_uart(units, u));
        EXPECT_EQ(u.adapter()->type(), Adapter::Type::UART);
    } else {
        EXPECT_FALSE(add_with_uart(units, u));
        EXPECT_EQ(u.adapter()->type(), Adapter::Type::Unknown);
    }
}

// Test: SPI unit add success
TEST(Component, AddSPI)
{
    UnitUnified units;
    UnitDummySPI u;
    EXPECT_TRUE(u.canAccessSPI());
    EXPECT_EQ(u.adapter()->type(), Adapter::Type::Unknown);
    EXPECT_TRUE(add_with_spi(units, u));
    EXPECT_EQ(u.adapter()->type(), Adapter::Type::SPI);
}

// Test: cross-bus mismatch failures (GPIO/UART/SPI units on wrong bus)
TEST(Component, CrossBusMismatch)
{
    // I2C unit should fail on GPIO/UART/SPI
    {
        UnitUnified units;
        UnitDummy i2c_unit;
        EXPECT_FALSE(add_with_gpio(units, i2c_unit));
    }
    {
        UnitUnified units;
        UnitDummy i2c_unit;
        EXPECT_FALSE(add_with_uart(units, i2c_unit));
    }
    {
        UnitUnified units;
        UnitDummy i2c_unit;
        EXPECT_FALSE(add_with_spi(units, i2c_unit));
    }

    // GPIO unit should fail on I2C/UART/SPI
    {
        UnitUnified units;
        UnitDummyGPIO gpio_unit;
        EXPECT_FALSE(add_with_i2c(units, gpio_unit));
    }
    {
        UnitUnified units;
        UnitDummyGPIO gpio_unit;
        EXPECT_FALSE(add_with_uart(units, gpio_unit));
    }
    {
        UnitUnified units;
        UnitDummyGPIO gpio_unit;
        EXPECT_FALSE(add_with_spi(units, gpio_unit));
    }

    // UART unit should fail on I2C/GPIO/SPI
    {
        UnitUnified units;
        UnitDummyUART uart_unit;
        EXPECT_FALSE(add_with_i2c(units, uart_unit));
    }
    {
        UnitUnified units;
        UnitDummyUART uart_unit;
        EXPECT_FALSE(add_with_gpio(units, uart_unit));
    }
    {
        UnitUnified units;
        UnitDummyUART uart_unit;
        EXPECT_FALSE(add_with_spi(units, uart_unit));
    }

    // SPI unit should fail on I2C/GPIO/UART
    {
        UnitUnified units;
        UnitDummySPI spi_unit;
        EXPECT_FALSE(add_with_i2c(units, spi_unit));
    }
    {
        UnitUnified units;
        UnitDummySPI spi_unit;
        EXPECT_FALSE(add_with_gpio(units, spi_unit));
    }
    {
        UnitUnified units;
        UnitDummySPI spi_unit;
        EXPECT_FALSE(add_with_uart(units, spi_unit));
    }
}

// Test: combined-access units on matching buses
TEST(Component, CombinedAccessMultiBus)
{
    // I2C+SPI unit should succeed on both I2C and SPI
    {
        UnitUnified units;
        UnitDummyI2CSPI u;
        EXPECT_TRUE(add_with_i2c(units, u));
    }
    {
        UnitUnified units;
        UnitDummyI2CSPI u;
        EXPECT_TRUE(add_with_spi(units, u));
    }
    // I2C+SPI unit should fail on GPIO and UART
    {
        UnitUnified units;
        UnitDummyI2CSPI u;
        EXPECT_FALSE(add_with_gpio(units, u));
    }
    {
        UnitUnified units;
        UnitDummyI2CSPI u;
        EXPECT_FALSE(add_with_uart(units, u));
    }

    // All-access unit should succeed on everything the board has a port for
    {
        UnitUnified units;
        UnitDummyAll u;
        EXPECT_TRUE(add_with_i2c(units, u));
    }
    {
        UnitUnified units;
        UnitDummyAll u;
        EXPECT_EQ(add_with_gpio(units, u), has_gpio_port());
    }
    {
        UnitUnified units;
        UnitDummyAll u;
        EXPECT_EQ(add_with_uart(units, u), has_uart_port());
    }
    {
        UnitUnified units;
        UnitDummyAll u;
        EXPECT_TRUE(add_with_spi(units, u));
    }
}

// Test: order and adapter after add/begin
TEST(Component, OrderAndAdapter)
{
    UnitUnified units;
    UnitDummy u;

    EXPECT_EQ(u.order(), 0U);
    EXPECT_EQ(u.adapter()->type(), Adapter::Type::Unknown);

    EXPECT_TRUE(add_with_i2c(units, u));

    // After add, order should be > 0 and adapter type should be I2C
    EXPECT_GT(u.order(), 0U);
    EXPECT_EQ(u.adapter()->type(), Adapter::Type::I2C);
}

// Test: a child behind a hub runs at its own clock, capped by the parent's
TEST(Component, ChildClock)
{
    // Children with their own adapter (hub)
    {
        UnitUnified units;
        UnitDummyHub hub;
        UnitDummy slow, fast, none;
        auto set_clock = [](Component& u, const uint32_t clock) {
            auto ccfg  = u.component_config();
            ccfg.clock = clock;
            u.component_config(ccfg);
        };
        set_clock(slow, I2C_FREQ / 4);
        set_clock(fast, I2C_FREQ * 2);
        set_clock(none, 0);
        EXPECT_TRUE(hub.add(slow, 0));
        EXPECT_TRUE(hub.add(fast, 1));
        EXPECT_TRUE(hub.add(none, 2));
        EXPECT_TRUE(add_with_i2c(units, hub));

        auto hub_ad = hub.asAdapter<AdapterI2C>(Adapter::Type::I2C);
        EXPECT_NE(hub_ad, nullptr);
        EXPECT_EQ(hub_ad ? hub_ad->clock() : 0U, I2C_FREQ);

        auto ad = slow.asAdapter<AdapterI2C>(Adapter::Type::I2C);
        EXPECT_NE(ad, nullptr);
        EXPECT_EQ(ad ? ad->clock() : 0U, I2C_FREQ / 4);  // lowered to the child's own
        ad = fast.asAdapter<AdapterI2C>(Adapter::Type::I2C);
        EXPECT_EQ(ad ? ad->clock() : 0U, I2C_FREQ);  // capped by the parent
        ad = none.asAdapter<AdapterI2C>(Adapter::Type::I2C);
        EXPECT_EQ(ad ? ad->clock() : 0U, I2C_FREQ);          // 0: the parent's
        EXPECT_EQ(hub_ad ? hub_ad->clock() : 0U, I2C_FREQ);  // the parent is not changed
    }
    // A child sharing the parent's adapter (default ensure_adapter) leaves the parent's clock as it is
    {
        UnitUnified units;
        UnitDummy parent, child;
        auto pcfg         = parent.component_config();
        pcfg.max_children = 1;
        parent.component_config(pcfg);
        auto ccfg  = child.component_config();
        ccfg.clock = I2C_FREQ / 4;
        child.component_config(ccfg);
        EXPECT_TRUE(parent.add(child, 0));
        EXPECT_TRUE(add_with_i2c(units, parent));

        EXPECT_EQ(child.adapter(), parent.adapter());
        auto ad = parent.asAdapter<AdapterI2C>(Adapter::Type::I2C);
        EXPECT_EQ(ad ? ad->clock() : 0U, I2C_FREQ);
    }
}

// Test: duplicate add should fail
TEST(Component, DuplicateAdd)
{
    UnitUnified units;
    UnitDummy u;

    EXPECT_TRUE(add_with_i2c(units, u));
    EXPECT_TRUE(u.isRegistered());
    // Second add of same unit should fail
    EXPECT_FALSE(add_with_i2c(units, u));
}

// Test: addUART() rx_buffer_size keeps a burst longer than the default 256 byte RX buffer
TEST(Wiring, AddUARTRxBufferSize)
{
    const auto pins = m5::unit::wiring::uartPins();
    if (pins.rx < 0 || pins.tx < 0) {
        GTEST_SKIP() << "No UART port on this board";
    }
#if M5_UNIT_UNIFIED_WIRING_HP_UART_NUM > 2
    constexpr uart_port_t port = UART_NUM_2;  // Serial2
#else
    constexpr uart_port_t port = UART_NUM_1;  // Serial1
#endif
    HardwareSerial& serial = m5::unit::wiring::defaultUartSerial();

    constexpr size_t burst = 640;
    uint8_t out[burst]{};
    for (size_t i = 0; i < burst; ++i) {
        out[i] = static_cast<uint8_t>(i);
    }
    // Received bytes after sending the burst through the internal loopback
    auto received = [&serial, &out]() {
        EXPECT_EQ(uart_set_loop_back(port, true), ESP_OK);
        m5::utility::delay(5);  // let a garbage byte from the switch arrive before dropping it
        while (serial.available()) {
            serial.read();
        }
        serial.write(out, burst);
        serial.flush();
        m5::utility::delay(10);
        const size_t n = serial.available();
        uart_set_loop_back(port, false);
        return n;
    };

    // 0 keeps the default 256 bytes: the burst overflows it
    {
        UnitUnified units;
        UnitDummyUART u;
        EXPECT_TRUE(m5::unit::wiring::addUART(units, u));
        EXPECT_LT(received(), burst);
    }
    {
        UnitUnified units;
        UnitDummyUART u;
        EXPECT_TRUE(m5::unit::wiring::addUART(units, u, 115200, m5::unit::wiring::UartConfig::Default, 1024));
        EXPECT_EQ(received(), burst);
    }
    // Not larger than the hardware FIFO: rejected
    {
        UnitUnified units;
        UnitDummyUART u;
        EXPECT_FALSE(m5::unit::wiring::addUART(units, u, 115200, m5::unit::wiring::UartConfig::Default, 64));
        EXPECT_FALSE(u.isRegistered());
    }

    serial.end();
    serial.setRxBufferSize(256);
}

// Test: PortA is not borrowed for GPIO / UART when it is the internal I2C bus
TEST(Wiring, NoFallbackToInternalI2C)
{
    // Boards whose PortA pins are the internal I2C pins: the rows of M5Unified (0.3.2) _pin_table_i2c_ex_in
    // whose In and Ex pins are the same. Add a board here when M5Unified adds one.
    const auto board  = M5.getBoard();
    const bool shared = board == m5::board_t::board_M5Stack || board == m5::board_t::board_ArduinoNessoN1 ||
                        board == m5::board_t::board_M5CoreMatrix || board == m5::board_t::board_M5ToughC5;
    EXPECT_EQ(m5::unit::wiring::portASharesInternalI2C(), shared);

    const int8_t sda  = M5.getPin(m5::pin_name_t::in_i2c_sda);
    const int8_t scl  = M5.getPin(m5::pin_name_t::in_i2c_scl);
    auto not_internal = [sda, scl](const int8_t pin) { return pin < 0 || (pin != sda && pin != scl); };

    using m5::unit::wiring::GpioRole;
    for (const auto role : {GpioRole::Both, GpioRole::InOnly, GpioRole::OutOnly}) {
        const auto g = m5::unit::wiring::gpioPins(role);
        EXPECT_TRUE(not_internal(g.rx)) << "role " << static_cast<int>(role);
        EXPECT_TRUE(not_internal(g.tx)) << "role " << static_cast<int>(role);
        if (shared) {
            EXPECT_FALSE(g.fallback_a) << "role " << static_cast<int>(role);
        }
    }
    const auto u = m5::unit::wiring::uartPins();
    EXPECT_TRUE(not_internal(u.rx));
    EXPECT_TRUE(not_internal(u.tx));
    if (shared) {
        EXPECT_FALSE(u.fallback_a);
    }
}
