// ============================================================================
// TFT_eSPI User_Setup.h for ESP32 DevKit v1 + 3.5" SPI ILI9488 + XPT2046 Touch
// ============================================================================
// Copy these definitions into:
//   Documents\Arduino\libraries\TFT_eSPI\User_Setup.h
// (or reference this file from User_Setup_Select.h)
//
// Zero pin conflicts with:
//   - Grove GSR ADC1 : GPIO 34
//   - SHT31 I2C      : GPIO 21 (SDA), GPIO 22 (SCL)
//   - TFT Backlight  : GPIO 32 (PWM)
//   - ESP32 Boot pins: GPIO 0, 2, 12 untouched!
// ============================================================================

#define USER_SETUP_INFO "ESP32_DevKitV1_ILI9488_3.5_Touch"

#define ILI9488_DRIVER

// Hardware VSPI bus on ESP32 DevKit v1
#define TFT_MISO 19   // Connect XPT2046 T_DO here; leave TFT SDO disconnected if touch conflicts
#define TFT_MOSI 23   // Connect both TFT SDI and XPT2046 T_DIN here
#define TFT_SCLK 18   // Connect both TFT SCK and XPT2046 T_CLK here

#define TFT_CS    5   // Display Chip Select
#define TFT_DC   27   // Display Data/Command
#define TFT_RST  26   // Display Reset
#define TOUCH_CS 25   // XPT2046 Touch Chip Select

// Built-in fonts used by ui_tft_ili9488.h
#define LOAD_GLCD     // Font 1 (8px)
#define LOAD_FONT2    // Font 2 (16px)
#define LOAD_FONT4    // Font 4 (26px)
#define LOAD_FONT6    // Font 6 (48px digits for big hydration score)
#define LOAD_GFXFF

#define SMOOTH_FONT

// SPI speeds (27 MHz is reliable on breadboard/jumper wires; drop to 20 MHz if noisy)
#define SPI_FREQUENCY        27000000
#define SPI_READ_FREQUENCY   16000000
#define SPI_TOUCH_FREQUENCY   2500000
