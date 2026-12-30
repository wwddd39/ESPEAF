#pragma once

#include <Arduino.h>
#include <stdint.h>

#include "user_config.h"

// Map USER_PROTOCOL from user_config.h to protocol compile macro
#if !defined(PROTOCOL_MFP2) && !defined(PROTOCOL_ONFOCUS) && !defined(PROTOCOL_MOONLITE)
#if USER_PROTOCOL == PROTOCOL_ID_MFP2
#define PROTOCOL_MFP2 1
#elif USER_PROTOCOL == PROTOCOL_ID_ONFOCUS
#define PROTOCOL_ONFOCUS 1
#elif USER_PROTOCOL == PROTOCOL_ID_MOONLITE
#define PROTOCOL_MOONLITE 1
#else
#error "Invalid USER_PROTOCOL in include/user_config.h. Choose PROTOCOL_ID_MFP2, PROTOCOL_ID_ONFOCUS, or PROTOCOL_ID_MOONLITE."
#endif
#endif

// Ensure exactly one protocol is selected
#if (defined(PROTOCOL_MFP2) + defined(PROTOCOL_ONFOCUS) + defined(PROTOCOL_MOONLITE)) != 1
#error "Exactly one of PROTOCOL_MFP2, PROTOCOL_ONFOCUS, PROTOCOL_MOONLITE must be defined."
#endif

// Optional peripheral compile-time switches
constexpr bool OLED_ENABLED = (USER_OLED_ENABLED != 0);
constexpr bool OLED_ROTATE_180 = (USER_OLED_ROTATE_180 != 0);
constexpr uint32_t OLED_REFRESH_INTERVAL_MS = USER_OLED_REFRESH_MS;
constexpr bool DS18B20_ENABLED = (USER_DS18B20_ENABLED != 0);
constexpr float TEMP_OFFSET_C = USER_TEMP_OFFSET_C;

// Low-power / thermal management settings
constexpr uint32_t CPU_FREQ_MHZ = USER_CPU_FREQ_MHZ;
constexpr uint32_t IDLE_SLEEP_MS = USER_IDLE_SLEEP_MS;
constexpr uint8_t OLED_CONTRAST = USER_OLED_CONTRAST;
constexpr uint32_t OLED_AUTO_OFF_MS =
    static_cast<uint32_t>(USER_OLED_AUTO_OFF_SEC) * 1000UL;

// OLED hardware pins
constexpr uint8_t PIN_I2C_SDA = USER_PIN_I2C_SDA;
constexpr uint8_t PIN_I2C_SCL = USER_PIN_I2C_SCL;
constexpr uint8_t OLED_ADDRESS = USER_OLED_ADDRESS;
constexpr uint8_t SCREEN_WIDTH = 128;
constexpr uint8_t SCREEN_HEIGHT = 64;

// A4988 stepper driver pins
constexpr uint8_t PIN_A4988_STEP = USER_PIN_A4988_STEP;
constexpr uint8_t PIN_A4988_DIR = USER_PIN_A4988_DIR;
constexpr uint8_t PIN_A4988_EN = USER_PIN_A4988_EN;
constexpr uint8_t PIN_A4988_MS1 = USER_PIN_A4988_MS1;
constexpr uint8_t PIN_A4988_MS2 = USER_PIN_A4988_MS2;
constexpr uint8_t PIN_A4988_MS3 = USER_PIN_A4988_MS3;

// Peripherals: DS18B20, manual buttons, and home limit switch
constexpr uint8_t PIN_DS18B20_DQ = USER_PIN_DS18B20_DQ;
#if USER_SWAP_BUTTONS
constexpr uint8_t PIN_BTN_IN = USER_PIN_BTN_OUT;
constexpr uint8_t PIN_BTN_OUT = USER_PIN_BTN_IN;
#else
constexpr uint8_t PIN_BTN_IN = USER_PIN_BTN_IN;
constexpr uint8_t PIN_BTN_OUT = USER_PIN_BTN_OUT;
#endif
constexpr uint8_t PIN_HPSW = USER_PIN_HPSW;

// Button timings
constexpr uint32_t BTN_HOLD_MS = USER_BTN_HOLD_MS;
constexpr uint32_t BTN_ZERO_HOLD_MS = USER_BTN_ZERO_HOLD_MS;

// Firmware identity and serial protocol parameters
constexpr char FIRMWARE_VERSION[] = "338";
constexpr char FIRMWARE_NAME[] = "ESPEAF_A4988_C3";
constexpr uint32_t SERIAL_BAUD = 9600;
constexpr char EOC = '#';

// Mechanical setup & motor direction
constexpr bool MOTOR_INVERT_DIRECTION = (USER_INVERT_MOTOR_DIR != 0);
constexpr int32_t MOTOR_FULL_STEPS_PER_REV = USER_MOTOR_FULL_STEPS;
constexpr int32_t GEARBOX_RATIO = USER_GEARBOX_RATIO;
constexpr int32_t OUTPUT_FULL_STEPS_PER_REV = MOTOR_FULL_STEPS_PER_REV * GEARBOX_RATIO;
constexpr uint32_t MOTOR_RAMP_STEPS = USER_RAMP_STEPS;

// Focuser limits and defaults
constexpr int32_t FOCUSER_UPPER_LIMIT = 400000L;
constexpr int32_t FOCUSER_LOWER_LIMIT = 1024L;
#if defined(PROTOCOL_MOONLITE)
constexpr int32_t PROTOCOL_MAX_STEP_LIMIT = 65535L;
#else
constexpr int32_t PROTOCOL_MAX_STEP_LIMIT = FOCUSER_UPPER_LIMIT;
#endif

constexpr int32_t DEFAULT_MAX_STEP =
    (USER_DEFAULT_MAX_STEP > PROTOCOL_MAX_STEP_LIMIT)
        ? PROTOCOL_MAX_STEP_LIMIT
        : USER_DEFAULT_MAX_STEP;
constexpr int32_t DEFAULT_POSITION =
    (USER_DEFAULT_POSITION > DEFAULT_MAX_STEP)
        ? (DEFAULT_MAX_STEP / 2)
        : USER_DEFAULT_POSITION;
constexpr int32_t DEFAULT_STEP_MODE = USER_DEFAULT_STEP_MODE;
constexpr int32_t MAX_STEP_MODE = 16;  // A4988 supports 1, 2, 4, 8, 16
constexpr double DEFAULT_STEP_SIZE = USER_DEFAULT_STEP_SIZE_UM;
constexpr double MAX_STEP_SIZE = 100.0;
constexpr int32_t DEFAULT_STEP_DELAY = USER_DEFAULT_STEP_DELAY_US;
constexpr uint8_t DEFAULT_MOTOR_SPEED = USER_DEFAULT_MOTOR_SPEED;
constexpr uint8_t DEFAULT_COIL_POWER = USER_DEFAULT_COIL_POWER;
constexpr uint8_t DEFAULT_TEMP_MODE_CELSIUS = USER_TEMP_UNIT_CELSIUS ? 1 : 0;
constexpr uint8_t DEFAULT_PB_STEPS = USER_BTN_SHORT_PRESS_STEPS;
constexpr uint8_t DEFAULT_TEMP_RESOLUTION = 10;
constexpr uint8_t DEFAULT_PAGE_TIME = 5;
constexpr uint8_t DISPLAY_PAGETIME_MIN = 2;
constexpr uint8_t DISPLAY_PAGETIME_MAX = 7;
constexpr int32_t VALID_DATA_FLAG = 100 + USER_CONFIG_REVISION;
constexpr uint32_t NVS_WRITE_INTERVAL_MS = 10000UL;

enum MotorSpeed : uint8_t {
  SPEED_SLOW = 0,
  SPEED_MED = 1,
  SPEED_FAST = 2
};

enum MoveDirection : uint8_t {
  MOVING_IN = 0,
  MOVING_OUT = 1
};

enum FocuserState : uint8_t {
  State_Idle = 0,
  State_InitMove,
  State_ApplyBacklash,
  State_Moving,
  State_MoveEnded,
  State_DelayAfterMove,
  State_FinishedMove
};

struct FocuserConfig {
  int32_t validdata;
  int32_t fposition;
  int32_t maxstep;
  double stepsize;
  int32_t tempcoefficient;
  int32_t stepmode;
  uint8_t reversedirection;
  uint8_t coilpower;
  uint8_t tempmode;  // 1 = Celsius, 0 = Fahrenheit
  uint8_t display_pagetime;
  uint8_t stepsizeenabled;
  uint8_t display_updateonmove;
  uint8_t tempresolution;
  uint8_t delayaftermove;
  uint8_t backlashsteps_in;
  uint8_t backlashsteps_out;
  uint8_t focuserdirection;
  uint8_t backlash_in_enabled;
  uint8_t backlash_out_enabled;
  uint8_t tcdirection;
  uint8_t motorspeed;
  uint8_t display_enabled;
  uint8_t pbsteps;
  uint8_t display_option;
  int32_t stepdelay;
};

struct CommTelemetry {
  uint32_t rxBytes;
  uint32_t rxCmdCount;
  uint32_t lastRxMillis;
  char lastCmd[20];
  char lastActionCmd[20];
  char lastReply[20];
};

struct FocuserRuntime {
  FocuserConfig cfg;
  FocuserState state;
  int32_t currentPos;
  int32_t targetPos;
  int64_t outputShaftSteps;
  uint8_t isMoving;
  uint8_t moveDirection;
  uint8_t jogging;
  uint8_t joggingDirection;
  uint8_t coilActive;
  uint8_t writeNow;
  uint32_t lastMoveEndMillis;
  uint32_t lastActivityMillis;
  float temperature;
  uint8_t tempProbeFound;
  uint8_t tempCompState;
  uint8_t tempCompAvailable;
  uint8_t hpswActive;
  uint8_t manualMoveDir;  // 0 = none, 1 = IN, 2 = OUT
  uint8_t limitTripped;
  CommTelemetry comm;
};
