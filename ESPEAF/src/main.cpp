#include <Arduino.h>
#include <Preferences.h>

#include "buttons.h"
#include "focuser_config.h"
#include "oled_ui.h"
#include "protocol.h"
#include "stepper_motor.h"
#include "temp_sensor.h"

namespace {
constexpr char NVS_NAMESPACE[] = "myfp2";
constexpr char NVS_KEY_CFG[] = "cfg_hw1";

Preferences prefs;
FocuserRuntime runtime = {};

void populateDefaultConfig(FocuserConfig &cfg) {
  cfg.validdata = VALID_DATA_FLAG;
  cfg.fposition = DEFAULT_POSITION;
  cfg.maxstep = DEFAULT_MAX_STEP;
  cfg.stepsize = DEFAULT_STEP_SIZE;
  cfg.tempcoefficient = 20;
  cfg.stepmode = DEFAULT_STEP_MODE;
  cfg.reversedirection = 0;
  cfg.coilpower = DEFAULT_COIL_POWER;
  cfg.tempmode = DEFAULT_TEMP_MODE_CELSIUS;
  cfg.display_pagetime = DEFAULT_PAGE_TIME;
  cfg.stepsizeenabled = 1;
  cfg.display_updateonmove = 0;
  cfg.tempresolution = DEFAULT_TEMP_RESOLUTION;
  cfg.delayaftermove = 0;
  cfg.backlashsteps_in = 0;
  cfg.backlashsteps_out = 0;
  cfg.focuserdirection = MOVING_IN;
  cfg.backlash_in_enabled = 0;
  cfg.backlash_out_enabled = 0;
  cfg.tcdirection = MOVING_IN;
  cfg.motorspeed = DEFAULT_MOTOR_SPEED;
  cfg.display_enabled = 1;
  cfg.pbsteps = DEFAULT_PB_STEPS;
  cfg.display_option = 1;
  cfg.stepdelay = DEFAULT_STEP_DELAY;
}

void saveConfigToNvs(FocuserRuntime &rt) {
  rt.cfg.validdata = VALID_DATA_FLAG;
  rt.cfg.fposition = rt.currentPos;
  if (prefs.begin(NVS_NAMESPACE, false)) {
    prefs.putBytes(NVS_KEY_CFG, &rt.cfg, sizeof(rt.cfg));
    prefs.end();
  }
}

void resetDefaultsAndSave(FocuserRuntime &rt) {
  populateDefaultConfig(rt.cfg);
  rt.currentPos = rt.cfg.fposition;
  rt.targetPos = rt.cfg.fposition;
  rt.outputShaftSteps = rt.cfg.fposition;
  motorApplyStepMode(rt);
  motorSetPower(rt, rt.cfg.coilpower != 0);
  saveConfigToNvs(rt);
}

void loadConfigFromNvs(FocuserRuntime &rt) {
  bool loaded = false;
  if (prefs.begin(NVS_NAMESPACE, true)) {
    const size_t len = prefs.getBytesLength(NVS_KEY_CFG);
    if (len == sizeof(FocuserConfig)) {
      FocuserConfig tmp = {};
      if (prefs.getBytes(NVS_KEY_CFG, &tmp, sizeof(tmp)) == sizeof(tmp) &&
          tmp.validdata == VALID_DATA_FLAG) {
        rt.cfg = tmp;
        loaded = true;
      }
    }
    prefs.end();
  }

  if (!loaded) {
    populateDefaultConfig(rt.cfg);
    if (prefs.begin(NVS_NAMESPACE, false)) {
      prefs.putBytes(NVS_KEY_CFG, &rt.cfg, sizeof(rt.cfg));
      prefs.end();
    }
  }

  if (rt.cfg.maxstep < FOCUSER_LOWER_LIMIT || rt.cfg.maxstep > PROTOCOL_MAX_STEP_LIMIT) {
    rt.cfg.maxstep = (rt.cfg.maxstep > PROTOCOL_MAX_STEP_LIMIT)
                         ? PROTOCOL_MAX_STEP_LIMIT
                         : DEFAULT_MAX_STEP;
  }
  rt.cfg.fposition = constrain(rt.cfg.fposition, 0L, rt.cfg.maxstep);
  rt.cfg.stepmode = motorNormalizeStepMode(rt.cfg.stepmode);
  if (rt.cfg.stepdelay < 800 || rt.cfg.stepdelay > 12000) {
    rt.cfg.stepdelay = DEFAULT_STEP_DELAY;
  }
  if (rt.cfg.motorspeed > SPEED_FAST) {
    rt.cfg.motorspeed = SPEED_FAST;
  }
}
}  // namespace

void setup() {
#if (USER_CPU_FREQ_MHZ == 80) || (USER_CPU_FREQ_MHZ == 160)
  // 80 MHz keeps PLL & 80 MHz APB intact on ESP32-C3 so USB CDC & hw timer stay stable
  setCpuFrequencyMhz(CPU_FREQ_MHZ);
#endif
  Serial.begin(SERIAL_BAUD);

  loadConfigFromNvs(runtime);
  runtime.currentPos = runtime.cfg.fposition;
  runtime.targetPos = runtime.cfg.fposition;
  runtime.outputShaftSteps = runtime.cfg.fposition;
  runtime.writeNow = 0;
  runtime.jogging = 0;
  runtime.joggingDirection = 0;
  runtime.hpswActive = 0;
  runtime.manualMoveDir = 0;
  runtime.limitTripped = 0;
  const uint32_t nowMs = millis();
  runtime.lastMoveEndMillis = nowMs;
  runtime.lastActivityMillis = nowMs;

  // Initialize motor first so EN# stays HIGH during boot
  motorInit(runtime);
  buttonsInit();
  tempInit(runtime);
  protocolInit(runtime);

  if (oledInit()) {
    oledShowBootScreen();
    delay(300);
  }
}

void loop() {
  protocolPollSerial(runtime);
  protocolProcessQueue(runtime, saveConfigToNvs, resetDefaultsAndSave);
  buttonsUpdate(runtime);
  motorUpdate(runtime);
  tempUpdate(runtime);

  if (runtime.state != State_Idle) {
    runtime.lastActivityMillis = millis();
  }

  if (runtime.writeNow != 0 && runtime.state == State_Idle && !motorIsTimerRunning() &&
      static_cast<uint32_t>(millis() - runtime.lastMoveEndMillis) >= NVS_WRITE_INTERVAL_MS) {
    saveConfigToNvs(runtime);
    runtime.writeNow = 0;
  }

  oledUpdate(runtime);

  if (IDLE_SLEEP_MS > 0U && runtime.state == State_Idle && !motorIsTimerRunning() &&
      Serial.available() == 0) {
    delay(IDLE_SLEEP_MS);
  }
}
