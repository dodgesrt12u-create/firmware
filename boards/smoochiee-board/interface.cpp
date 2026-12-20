#include "core/bus_HAL.h"
#include "core/powerSave.h"
#include "hal/bright/bright.h"
#include "hal/device.h"
#include "hal/inputs/buttons.h"

// All 5 external tactile buttons mapped to your EasyEDA schematic (Active LOW)
#define SEL_BTN 38  // SW5 (U1 Pin 35 / GPIO38)
#define BTN_ACT LOW
#define DW_BTN  12  // SW1 (U1 Pin 18 / GPIO12)
#define L_BTN   11  // SW2 (U1 Pin 17 / GPIO11)
#define R_BTN    7  // SW3 (U1 Pin 7  / GPIO7)
#define UP_BTN  10  // SW4 (U1 Pin 16 / GPIO10)

static DeviceButtons buttonsCfg() { return DeviceButtons{L_BTN, R_BTN, UP_BTN, DW_BTN, SEL_BTN}; }

/***************************************************************************************
** Function name: _setup_gpio()
** Description:   Initial GPIO and bus setup matched to custom EasyEDA PCB
***************************************************************************************/
void _setup_gpio() {
    // Disable peripherals not present on custom board
    bruceConfigPins.buzzer = -1;
    bruceConfigPins.rfTx = -1;
    bruceConfigPins.rfRx = -1;

    // I2C Bus (U4 Header: SDA = GPIO9, SCL = GPIO14)
    bruceConfigPins.sys_i2c = {(gpio_num_t)9, (gpio_num_t)14};
    bruceConfigPins.i2c_bus = {(gpio_num_t)9, (gpio_num_t)14};

    // Infrared (D1 TX = GPIO17, U5 RX = GPIO13)
    bruceConfigPins.irTx = 17;
    bruceConfigPins.irRx = 13;

    bruceConfigPins.rotation = 1;

    // GPS NEO-6M (ESP32 RX = GPIO1 <- GPS TX, ESP32 TX = GPIO2 -> GPS RX)
    bruceConfigPins.gps_bus = {(gpio_num_t)1, (gpio_num_t)2};

    // Generic / outer SPI bus
    bruceConfigPins.outer_bus = {(gpio_num_t)41, (gpio_num_t)47, (gpio_num_t)48, (gpio_num_t)-1};
    bruceConfigPins.PN532_bus = {(gpio_num_t)41, (gpio_num_t)47, (gpio_num_t)48, (gpio_num_t)-1};

    // CC1101 & MicroSD share primary SPI bus (sck=41, miso=47, mosi=48)
    bruceConfigPins.CC1101_bus = {
        (gpio_num_t)41, (gpio_num_t)47, (gpio_num_t)48, (gpio_num_t)39, (gpio_num_t)40, (gpio_num_t)-1
    }; // sck, miso, mosi, cs(39), gdo0(40), gdo2(unused)

    bruceConfigPins.SDCARD_bus = {
        (gpio_num_t)41, (gpio_num_t)47, (gpio_num_t)48, (gpio_num_t)21
    }; // sck, miso, mosi, cs(21)

    // nRF24L01 on secondary SPI bus (sck=8, miso=3, mosi=16, cs=15, ce=42)
    bruceConfigPins.NRF24_bus = {
        (gpio_num_t)8, (gpio_num_t)3, (gpio_num_t)16, (gpio_num_t)15, (gpio_num_t)42
    }; // sck, miso, mosi, cs(ss), ce

    hal_buttons_init(buttonsCfg(), 5);

    pinMode(bruceConfigPins.CC1101_bus.cs, OUTPUT);
    pinMode(bruceConfigPins.NRF24_bus.cs, OUTPUT);
    pinMode(bruceConfigPins.SDCARD_bus.cs, OUTPUT);

    digitalWrite(bruceConfigPins.CC1101_bus.cs, HIGH);
    digitalWrite(bruceConfigPins.NRF24_bus.cs, HIGH);
    digitalWrite(bruceConfigPins.SDCARD_bus.cs, HIGH);

    bruceConfigPins.rfModule = CC1101_SPI_MODULE;
    setSysI2CBus(&Wire);
    Wire.setPins(bruceConfigPins.sys_i2c.sda, bruceConfigPins.sys_i2c.scl);
    Wire.begin(bruceConfigPins.sys_i2c.sda, bruceConfigPins.sys_i2c.scl);
}

/***************************************************************************************
** Function name: _post_setup_gpio()
** Description:   Second stage gpio setup after TFT is initialized
***************************************************************************************/
void _post_setup_gpio() {
    hal_bright_attach(TFT_BL);
    hal_bright_set(TFT_BL, 100);
}

bool isCharging() {
    return false;
}

int getBattery() {
    return 100; // External boost module used without I2C fuel gauge
}

void _setBrightness(uint8_t brightval) { hal_bright_set(TFT_BL, brightval); }

void InputHandler(void) { hal_buttons_poll_5(buttonsCfg()); }

void powerOff() {
    esp_sleep_enable_ext0_wakeup((gpio_num_t)DW_BTN, BTN_ACT); // Wake on SW1 (RTC GPIO12)
    esp_deep_sleep_start();
}

void checkReboot() {
    int countDown = 0;
    if (digitalRead(L_BTN) == BTN_ACT && digitalRead(R_BTN) == BTN_ACT) {
        uint32_t time_count = millis();
        while (digitalRead(L_BTN) == BTN_ACT && digitalRead(R_BTN) == BTN_ACT) {
            if (millis() - time_count > 500) {
                if (countDown == 0) {
                    int textWidth = tft.textWidth("PWR OFF IN 3/3", 1);
                    tft.fillRect(tftWidth / 2 - textWidth / 2, 7, textWidth, 18, bruceConfig.bgColor);
                }
                tft.setTextSize(1);
                tft.setTextColor(bruceConfig.priColor, bruceConfig.bgColor);
                countDown = (millis() - time_count) / 1000 + 1;
                if (countDown < 4)
                    tft.drawCentreString("PWR OFF IN " + String(countDown) + "/3", tftWidth / 2, 12, 1);
                else {
                    tft.fillScreen(bruceConfig.bgColor);
                    while (digitalRead(L_BTN) == BTN_ACT || digitalRead(R_BTN) == BTN_ACT);
                    delay(200);
                    powerOff();
                }
                delay(10);
            }
        }

        delay(30);
        if (millis() - time_count > 500) {
            tft.fillRect(60, 12, tftWidth - 60, tft.fontHeight(1), bruceConfig.bgColor);
            drawStatusBar();
        }
    }
}
