#ifndef PINS_H
#define PINS_H

// ==========================================
// BOARD SELECTION (Matches platformio.ini build_flags)
// ==========================================
#define BOARD_WROOM_DA       0
#define BOARD_WEACT_CAN485   1

#ifndef ACTIVE_BOARD
  #define ACTIVE_BOARD BOARD_WEACT_CAN485
#endif

// ==========================================
// PIN DEFINITIONS PER BOARD
// ==========================================
#if ACTIVE_BOARD == BOARD_WEACT_CAN485
  // --- 2.42" OLED Display (SSD1309 Hardware I2C) ---
  #define PIN_OLED_SDA     18 // WeAct FPC pin 16
  #define PIN_OLED_SCL     19 // WeAct FPC pin 14
  #define PIN_OLED_RST     -1

  // --- EC11 Rotary Encoder (3.3V Logic) ---
  #define PIN_ENC_A        32 // WeAct FPC pin 8
  #define PIN_ENC_B        33 // WeAct FPC pin 9
  #define PIN_ENC_BTN      25 // WeAct FPC pin 10

  // --- Quick-Step Switches (Input-only: requires external 10k pull-up to 3.3V) ---
  #define PIN_BTN_PLUS10   34 // WeAct FPC pin 6
  #define PIN_BTN_MINUS10  35 // WeAct FPC pin 7
  #define PIN_BTN_PLUS100  39 // WeAct FPC pin 5
  #define PIN_BTN_MINUS100 38 // WeAct FPC pin 4

  // --- Direction Jumpers (LOW / GND = Invert Direction) ---
  #define PIN_JMP_DIR      37 // WeAct FPC pin 3 (Input-only: requires external 10k pull-up to 3.3V)
  #define PIN_JMP_HM_DIR   13 // WeAct unused SD pin (Internal pull-up; leave SD slot empty)

  // --- Top Limit Switch ---
  #define PIN_LIMIT_TOP    23 // WeAct FPC pin 13

  // --- Motor Driver: RS485 (Onboard Transceiver) ---
  #define PIN_RS485_TX     22 // WeAct internal
  #define PIN_RS485_RX     21 // WeAct internal
  #define PIN_RS485_DE     17 // WeAct internal

  // --- External Pedal Button, Laser Trigger Relay & Onboard WS2812 ---
  #define PIN_PEDAL_BTN    5  // WeAct FPC pin 12
  #define PIN_LASER_RELAY  16 // WeAct FPC pin 15
  #define PIN_WS2812_LED   4  // WeAct internal

#elif ACTIVE_BOARD == BOARD_WROOM_DA
  // --- 2.42" OLED Display (SSD1309 Hardware I2C) ---
  #define PIN_OLED_SDA     21
  #define PIN_OLED_SCL     22
  #define PIN_OLED_RST     -1

  // --- EC11 Rotary Encoder ---
  #define PIN_ENC_A        32
  #define PIN_ENC_B        33
  #define PIN_ENC_BTN      25

  // --- Quick-Step Switches (Input-only: requires external 10k pull-up to 3.3V) ---
  #define PIN_BTN_PLUS10   34
  #define PIN_BTN_MINUS10  35
  #define PIN_BTN_PLUS100  36 // VP
  #define PIN_BTN_MINUS100 39 // VN

  // --- Direction Jumpers (Internal INPUT_PULLUP: Jumper to GND = Invert) ---
  #define PIN_JMP_DIR      23 // Invert motor move direction when jumpered to GND
  #define PIN_JMP_HM_DIR   19 // Invert homing direction when jumpered to GND

  // --- Top Limit Switch ---
  #define PIN_LIMIT_TOP    27

  // --- Motor Driver: RS485 ---
  #define PIN_RS485_TX     16
  #define PIN_RS485_RX     17

  // --- Motor Driver: ESD (Step / Dir / Enable) ---
  #define PIN_ESD_EN       14
  #define PIN_ESD_STEP     18 // Moved from GPIO 12 (boot strapping pin)
  #define PIN_ESD_DIR      13

  // --- External Pedal Button & Laser Trigger Relay ---
  #define PIN_PEDAL_BTN    4
  #define PIN_LASER_RELAY  26 // Moved from GPIO 15 (boot strapping pin)
#endif

#endif