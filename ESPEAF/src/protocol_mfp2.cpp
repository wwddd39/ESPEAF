#include "protocol.h"

#if defined(PROTOCOL_MFP2)

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stepper_motor.h"
#include "temp_sensor.h"

namespace {
bool isPollingCommand(int cmdVal) {
  return cmdVal == 0 || cmdVal == 1 || cmdVal == 6 || cmdVal == 39 || cmdVal == 89;
}

void sendPacketStr(FocuserRuntime &rt, char token, const char *str) {
  char buff[40];
  snprintf(buff, sizeof(buff), "%c%s%c", token, str, EOC);
  protocolSendRaw(rt, buff);
}

void sendPacketInt(FocuserRuntime &rt, char token, int32_t val) {
  char buff[32];
  snprintf(buff, sizeof(buff), "%c%ld%c", token, static_cast<long>(val), EOC);
  protocolSendRaw(rt, buff);
}

void sendPacketDouble(FocuserRuntime &rt, char token, double val) {
  char num[16];
  snprintf(num, sizeof(num), "%.2f", val);
  sendPacketStr(rt, token, num);
}
}  // namespace

void protocolHandleMfp2(FocuserRuntime &rt,
                        const char *rawCmd,
                        SaveConfigCallback saveConfigCb,
                        ResetDefaultsCallback resetDefaultsCb) {
  const size_t len = strlen(rawCmd);
  if (len < 2 || !isdigit(static_cast<unsigned char>(rawCmd[0])) ||
      !isdigit(static_cast<unsigned char>(rawCmd[1]))) {
    return;
  }

  const int cmdVal = (rawCmd[0] - '0') * 10 + (rawCmd[1] - '0');
  const char *arg = rawCmd + 2;
  protocolRecordCommand(rt, rawCmd, isPollingCommand(cmdVal));

  switch (cmdVal) {
    case 0:  // Get current focuser position
      sendPacketInt(rt, 'P', rt.currentPos);
      break;

    case 1:  // Is motor moving (0/1)
      sendPacketInt(rt, 'I', rt.isMoving);
      break;

    case 2:  // Controller handshake
      sendPacketStr(rt, 'E', "OK");
      break;

    case 3:  // Get firmware version
      sendPacketStr(rt, 'F', FIRMWARE_VERSION);
      break;

    case 4: {  // Get firmware name and version
      char buff[36];
      snprintf(buff, sizeof(buff), "%s\r\n%s", FIRMWARE_NAME, FIRMWARE_VERSION);
      sendPacketStr(rt, 'F', buff);
      break;
    }

    case 5:  // Move to absolute position
      if (rt.isMoving == 0) {
        int32_t tmpPos = static_cast<int32_t>(atol(arg));
        tmpPos = constrain(tmpPos, 0L, rt.cfg.maxstep);
        if (tmpPos < rt.currentPos && rt.limitTripped != 0) {
          break;
        }
        rt.targetPos = tmpPos;
        rt.writeNow = 1;
        if (rt.targetPos != rt.currentPos) {
          rt.isMoving = 1;
        }
      }
      break;

    case 6:  // Get temperature (always Celsius per myFP2 protocol)
      sendPacketDouble(rt, 'Z', static_cast<double>(rt.temperature));
      break;

    case 7: {  // Set maxstep
      int32_t tmpMax = static_cast<int32_t>(atol(arg));
      if (tmpMax >= FOCUSER_UPPER_LIMIT) {
        tmpMax = FOCUSER_UPPER_LIMIT;
      }
      if (tmpMax < rt.currentPos) {
        tmpMax = rt.currentPos;
      }
      if (tmpMax < FOCUSER_LOWER_LIMIT) {
        tmpMax = FOCUSER_LOWER_LIMIT;
      }
      rt.cfg.maxstep = tmpMax;
      rt.writeNow = 1;
      break;
    }

    case 8:  // Get maxstep
      sendPacketInt(rt, 'M', rt.cfg.maxstep);
      break;

    case 10:  // Get maxIncrement
      sendPacketInt(rt, 'Y', rt.cfg.maxstep);
      break;

    case 11:  // Get coilpower setting
      sendPacketInt(rt, 'O', rt.cfg.coilpower);
      break;

    case 12:  // Set coilpower
      rt.cfg.coilpower = (arg[0] == '1') ? 1 : 0;
      if (rt.isMoving == 0) {
        motorSetPower(rt, rt.cfg.coilpower != 0);
      }
      rt.writeNow = 1;
      break;

    case 13:  // Get reverse direction
      sendPacketInt(rt, 'R', rt.cfg.reversedirection);
      break;

    case 14:  // Set reverse direction
      if (rt.isMoving == 0) {
        rt.cfg.reversedirection = (arg[0] == '1') ? 1 : 0;
        rt.writeNow = 1;
      }
      break;

    case 15: {  // Set motor speed (0=SLOW, 1=MED, 2=FAST)
      uint8_t spd = static_cast<uint8_t>(atoi(arg) & 0x03);
      if (spd > SPEED_FAST) {
        spd = SPEED_FAST;
      }
      rt.cfg.motorspeed = spd;
      rt.writeNow = 1;
      break;
    }

    case 16:  // Set display temperature mode Celsius
      rt.cfg.tempmode = 1;
      rt.writeNow = 1;
      break;

    case 17:  // Set display temperature mode Fahrenheit
      rt.cfg.tempmode = 0;
      rt.writeNow = 1;
      break;

    case 18:  // Set stepsize enabled
      rt.cfg.stepsizeenabled = (arg[0] == '1') ? 1 : 0;
      rt.writeNow = 1;
      break;

    case 19: {  // Set stepsize in microns
      double s = atof(arg);
      if (s < 0.0) {
        s = 0.0;
      }
      if (s > MAX_STEP_SIZE) {
        s = MAX_STEP_SIZE;
      }
      rt.cfg.stepsize = s;
      rt.writeNow = 1;
      break;
    }

    case 20:  // Set temperature probe resolution (9..12)
      tempSetResolution(rt, static_cast<uint8_t>(atoi(arg)));
      rt.writeNow = 1;
      break;

    case 21:  // Get temperature probe resolution
      sendPacketInt(rt, 'Q', rt.cfg.tempresolution);
      break;

    case 22: {  // Set temperature coefficient (0..1000)
      int32_t coeff = static_cast<int32_t>(atol(arg));
      coeff = constrain(coeff, 0L, 1000L);
      rt.cfg.tempcoefficient = coeff;
      rt.writeNow = 1;
      break;
    }

    case 23:  // Set temperature compensation state
      if (rt.tempProbeFound != 0) {
        rt.tempCompState = (arg[0] == '1') ? 1 : 0;
        rt.writeNow = 1;
      }
      break;

    case 24:  // Get temperature compensation state
      sendPacketInt(rt, '1', rt.tempCompState);
      break;

    case 25:  // Get temperature compensation availability
      sendPacketInt(rt, 'A', rt.tempCompAvailable);
      break;

    case 26:  // Get temperature coefficient
      sendPacketInt(rt, 'B', rt.cfg.tempcoefficient);
      break;

    case 27:  // Halt move immediately
      motorHalt(rt);
      break;

    case 28:  // Home motor to 0
      if (rt.isMoving == 0 && rt.limitTripped == 0) {
        rt.targetPos = 0;
        rt.writeNow = 1;
        if (rt.currentPos != 0) {
          rt.isMoving = 1;
        }
      }
      break;

    case 29:  // Get step mode
      sendPacketInt(rt, 'S', rt.cfg.stepmode);
      break;

    case 30:  // Set step mode (1, 2, 4, 8, 16)
      rt.cfg.stepmode = motorNormalizeStepMode(atoi(arg));
      motorApplyStepMode(rt);
      rt.writeNow = 1;
      break;

    case 31:  // Sync focuser position without moving
      if (rt.isMoving == 0) {
        int32_t tmpPos = static_cast<int32_t>(atol(arg));
        motorSyncPosition(rt, tmpPos);
        rt.writeNow = 1;
      }
      break;

    case 32:  // Get stepsize enabled
      sendPacketInt(rt, 'U', rt.cfg.stepsizeenabled);
      break;

    case 33:  // Get stepsize
      sendPacketDouble(rt, 'T', rt.cfg.stepsize);
      break;

    case 34:  // Get LCD page time in ms
      sendPacketInt(rt, 'X', static_cast<int32_t>(rt.cfg.display_pagetime) * 1000L);
      break;

    case 35: {  // Set LCD page time in seconds
      int pt = atoi(arg);
      pt = constrain(pt, DISPLAY_PAGETIME_MIN, DISPLAY_PAGETIME_MAX);
      rt.cfg.display_pagetime = static_cast<uint8_t>(pt);
      rt.writeNow = 1;
      break;
    }

    case 36:  // Enable/disable display
      rt.cfg.display_enabled = (arg[0] == '1') ? 1 : 0;
      rt.writeNow = 1;
      break;

    case 37:  // Get display status
      sendPacketInt(rt, 'D', rt.cfg.display_enabled);
      break;

    case 38:  // Get temperature mode
      sendPacketInt(rt, 'b', rt.cfg.tempmode);
      break;

    case 39:  // Get target position
      sendPacketInt(rt, 'N', rt.targetPos);
      break;

    case 40:  // Reboot controller
      motorHalt(rt);
      if (saveConfigCb != nullptr) {
        saveConfigCb(rt);
      }
      delay(50);
      ESP.restart();
      break;

    case 42:  // Reset defaults and reboot
      motorHalt(rt);
      if (resetDefaultsCb != nullptr) {
        resetDefaultsCb(rt);
      }
      delay(50);
      ESP.restart();
      break;

    case 43:  // Get motor speed
      sendPacketInt(rt, 'C', rt.cfg.motorspeed);
      break;

    case 48:  // Save settings to NVS immediately
      rt.cfg.validdata = VALID_DATA_FLAG;
      rt.cfg.fposition = rt.currentPos;
      if (saveConfigCb != nullptr) {
        saveConfigCb(rt);
      }
      rt.writeNow = 0;
      break;

    case 49:  // Model / signature reply
      sendPacketStr(rt, 'a', "b552efd");
      break;

    case 50:  // Get home position switch enabled in firmware
      sendPacketInt(rt, 'l', 1);
      break;

    case 53:  // Get number of display pages
      sendPacketInt(rt, '$', 1);
      break;

    case 55:  // Get stepdelay
      sendPacketInt(rt, '0', rt.cfg.stepdelay);
      break;

    case 56: {  // Set stepdelay
      int32_t d = static_cast<int32_t>(atol(arg));
      d = constrain(d, 800L, 12000L);
      rt.cfg.stepdelay = d;
      rt.writeNow = 1;
      break;
    }

    case 61:  // Set display update on move
      rt.cfg.display_updateonmove = (arg[0] == '1') ? 1 : 0;
      rt.writeNow = 1;
      break;

    case 62:  // Get display update on move
      sendPacketInt(rt, 'L', rt.cfg.display_updateonmove);
      break;

    case 63:  // Get home position switch status (1 = triggered, 0 = open)
      sendPacketInt(rt, 'H', rt.hpswActive);
      break;

    case 64:  // Relative move
      if (rt.isMoving == 0) {
        int32_t delta = static_cast<int32_t>(atol(arg));
        int32_t tmpPos = constrain(rt.currentPos + delta, 0L, rt.cfg.maxstep);
        if (tmpPos < rt.currentPos && rt.limitTripped != 0) {
          break;
        }
        rt.targetPos = tmpPos;
        rt.writeNow = 1;
        if (rt.targetPos != rt.currentPos) {
          rt.isMoving = 1;
        }
      }
      break;

    case 65:  // Set jogging enabled
      rt.jogging = (arg[0] == '1') ? 1 : 0;
      rt.writeNow = 1;
      break;

    case 66:  // Get jogging enabled
      sendPacketInt(rt, 'K', rt.jogging);
      break;

    case 67:  // Set jogging direction
      rt.joggingDirection = (arg[0] == '1') ? 1 : 0;
      rt.writeNow = 1;
      break;

    case 68:  // Get jogging direction
      sendPacketInt(rt, 'V', rt.joggingDirection);
      break;

    case 69:  // Get push button steps
      sendPacketInt(rt, '?', rt.cfg.pbsteps);
      break;

    case 70:  // Set push button steps
      rt.cfg.pbsteps = static_cast<uint8_t>(atoi(arg) & 0xFF);
      rt.writeNow = 1;
      break;

    case 71:  // Set delay after move (ms)
      rt.cfg.delayaftermove = static_cast<uint8_t>(atoi(arg) & 0xFF);
      rt.writeNow = 1;
      break;

    case 72:  // Get delay after move
      sendPacketInt(rt, '3', rt.cfg.delayaftermove);
      break;

    case 73:  // Set backlash IN enabled
      rt.cfg.backlash_in_enabled = (arg[0] == '1') ? 1 : 0;
      rt.writeNow = 1;
      break;

    case 74:  // Get backlash IN enabled
      sendPacketInt(rt, '4', rt.cfg.backlash_in_enabled);
      break;

    case 75:  // Set backlash OUT enabled
      rt.cfg.backlash_out_enabled = (arg[0] == '1') ? 1 : 0;
      rt.writeNow = 1;
      break;

    case 76:  // Get backlash OUT enabled
      sendPacketInt(rt, '5', rt.cfg.backlash_out_enabled);
      break;

    case 77:  // Set backlash IN steps
      rt.cfg.backlashsteps_in = static_cast<uint8_t>(atoi(arg) & 0xFF);
      rt.writeNow = 1;
      break;

    case 78:  // Get backlash IN steps
      sendPacketInt(rt, '6', rt.cfg.backlashsteps_in);
      break;

    case 79:  // Set backlash OUT steps
      rt.cfg.backlashsteps_out = static_cast<uint8_t>(atoi(arg) & 0xFF);
      rt.writeNow = 1;
      break;

    case 80:  // Get backlash OUT steps
      sendPacketInt(rt, '7', rt.cfg.backlashsteps_out);
      break;

    case 81:  // Get TMC stall value (unused on A4988)
      sendPacketInt(rt, '8', 0);
      break;

    case 83:  // Get temperature probe presence
      sendPacketInt(rt, 'c', rt.tempProbeFound);
      break;

    case 87:  // Get TC direction
      sendPacketInt(rt, 'k', rt.cfg.tcdirection);
      break;

    case 88:  // Set TC direction
      rt.cfg.tcdirection = (arg[0] == '1') ? 1 : 0;
      rt.writeNow = 1;
      break;

    case 89:  // Get stepper power (12V boost / DC always ready)
      sendPacketInt(rt, '9', 1);
      break;

    case 92:  // Set display page option (no-op for single status screen)
      rt.writeNow = 1;
      break;

    case 93:  // Get display page option
      sendPacketStr(rt, 'l', "0");
      break;

    case 95:  // Get delayed display update (deprecated)
      sendPacketInt(rt, 'n', 0);
      break;

    default:
      break;
  }
}

#endif  // PROTOCOL_MFP2
