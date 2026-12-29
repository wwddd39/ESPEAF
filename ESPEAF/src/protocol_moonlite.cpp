#include "protocol.h"

#if defined(PROTOCOL_MOONLITE)

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stepper_motor.h"

namespace {
int32_t pendingTargetPos = 0;
uint8_t stepDelayByte = 0x02;
int8_t tempCoeffRaw = 0;
float tempCalOffsetC = 0.0f;

int32_t clampMoonLitePos(int32_t pos, const FocuserRuntime &rt) {
  int32_t upper = rt.cfg.maxstep;
  if (upper > PROTOCOL_MAX_STEP_LIMIT) {
    upper = PROTOCOL_MAX_STEP_LIMIT;
  }
  return constrain(pos, 0L, upper);
}
}  // namespace

void protocolMoonLiteReset(const FocuserRuntime &rt) {
  pendingTargetPos = clampMoonLitePos(rt.targetPos, rt);
  stepDelayByte = (rt.cfg.motorspeed == SPEED_SLOW)
                      ? 0x10
                      : ((rt.cfg.motorspeed == SPEED_MED) ? 0x08 : 0x02);
  tempCoeffRaw = 0;
  tempCalOffsetC = 0.0f;
}

void protocolHandleMoonLite(FocuserRuntime &rt, const char *rawCmd) {
  const size_t len = strlen(rawCmd);
  if (len < 1) {
    return;
  }

  const bool isPoll =
      (strcmp(rawCmd, "GP") == 0) ||
      (strcmp(rawCmd, "GN") == 0) ||
      (strcmp(rawCmd, "GI") == 0) ||
      (strcmp(rawCmd, "GT") == 0) ||
      (strcmp(rawCmd, "C") == 0);
  protocolRecordCommand(rt, rawCmd, isPoll);

  // Single-character commands: :C#, :+#, :-#
  if (len == 1) {
    switch (rawCmd[0]) {
      case 'C':  // Trigger temperature conversion (async loop runs continuously)
        break;
      case '+':  // Enable temperature compensation
        if (rt.tempProbeFound != 0) {
          rt.tempCompState = 1;
          rt.writeNow = 1;
        }
        break;
      case '-':  // Disable temperature compensation
        rt.tempCompState = 0;
        rt.writeNow = 1;
        break;
      default:
        break;
    }
    return;
  }

  // Get firmware version: :GV# -> 10#
  if (strcmp(rawCmd, "GV") == 0) {
    protocolSendRaw(rt, "10#");
    return;
  }

  // Get current position: :GP# -> %04X#
  if (strcmp(rawCmd, "GP") == 0) {
    char buff[12];
    const uint16_t pos16 = static_cast<uint16_t>(clampMoonLitePos(rt.currentPos, rt));
    snprintf(buff, sizeof(buff), "%04X#", pos16);
    protocolSendRaw(rt, buff);
    return;
  }

  // Get target position: :GN# -> %04X#
  if (strcmp(rawCmd, "GN") == 0) {
    char buff[12];
    const uint16_t pos16 = static_cast<uint16_t>(clampMoonLitePos(pendingTargetPos, rt));
    snprintf(buff, sizeof(buff), "%04X#", pos16);
    protocolSendRaw(rt, buff);
    return;
  }

  // Set new target position (does not start moving until :FG#): :SNXXXX#
  if (rawCmd[0] == 'S' && rawCmd[1] == 'N') {
    const int32_t tmpPos = static_cast<int32_t>(strtol(rawCmd + 2, nullptr, 16));
    pendingTargetPos = clampMoonLitePos(tmpPos, rt);
    return;
  }

  // Focus Go: :FG#
  if (strcmp(rawCmd, "FG") == 0) {
    const int32_t target = clampMoonLitePos(pendingTargetPos, rt);
    if (target < rt.currentPos && rt.limitTripped != 0) {
      return;
    }
    rt.targetPos = target;
    rt.writeNow = 1;
    if (rt.targetPos != rt.currentPos) {
      rt.isMoving = 1;
    }
    return;
  }

  // Focus Quit / Halt: :FQ#
  if (strcmp(rawCmd, "FQ") == 0) {
    motorHalt(rt);
    pendingTargetPos = clampMoonLitePos(rt.currentPos, rt);
    return;
  }

  // Sync current position: :SPXXXX#
  if (rawCmd[0] == 'S' && rawCmd[1] == 'P') {
    if (rt.isMoving == 0) {
      const int32_t tmpPos = clampMoonLitePos(
          static_cast<int32_t>(strtol(rawCmd + 2, nullptr, 16)), rt);
      motorSyncPosition(rt, tmpPos);
      pendingTargetPos = rt.currentPos;
      rt.writeNow = 1;
    }
    return;
  }

  // Is moving: :GI# -> 01# or 00#
  if (strcmp(rawCmd, "GI") == 0) {
    protocolSendRaw(rt, (rt.isMoving != 0) ? "01#" : "00#");
    return;
  }

  // Get temperature (0.5 deg C units, signed 16-bit hex): :GT# -> %04X#
  if (strcmp(rawCmd, "GT") == 0) {
    char buff[12];
    const int16_t tempHalf =
        static_cast<int16_t>(lroundf((rt.temperature + tempCalOffsetC) * 2.0f));
    snprintf(buff, sizeof(buff), "%04X#", static_cast<uint16_t>(tempHalf));
    protocolSendRaw(rt, buff);
    return;
  }

  // Get temperature coefficient (signed 8-bit hex, 0.5 step/C): :GC# -> %02X#
  if (strcmp(rawCmd, "GC") == 0) {
    char buff[12];
    snprintf(buff, sizeof(buff), "%02X#", static_cast<uint8_t>(tempCoeffRaw));
    protocolSendRaw(rt, buff);
    return;
  }

  // Set temperature coefficient: :SCXX#
  if (rawCmd[0] == 'S' && rawCmd[1] == 'C') {
    tempCoeffRaw = static_cast<int8_t>(strtol(rawCmd + 2, nullptr, 16) & 0xFF);
    const int32_t absHalf = (tempCoeffRaw < 0) ? -tempCoeffRaw : tempCoeffRaw;
    rt.cfg.tempcoefficient = (absHalf + 1) / 2;
    rt.cfg.tcdirection = (tempCoeffRaw < 0) ? MOVING_IN : MOVING_OUT;
    rt.writeNow = 1;
    return;
  }

  // Set temperature calibration offset (0.5 deg C units, signed 8-bit hex): :POXX#
  if (rawCmd[0] == 'P' && rawCmd[1] == 'O') {
    const int8_t offsetHalf =
        static_cast<int8_t>(strtol(rawCmd + 2, nullptr, 16) & 0xFF);
    tempCalOffsetC = static_cast<float>(offsetHalf) * 0.5f;
    return;
  }

  // Get half-step mode status: :GH# -> FF# (micro/half step) or 00# (full step)
  if (strcmp(rawCmd, "GH") == 0) {
    protocolSendRaw(rt, (rt.cfg.stepmode > 1) ? "FF#" : "00#");
    return;
  }

  // Set full-step mode: :SF#
  if (strcmp(rawCmd, "SF") == 0) {
    if (rt.isMoving == 0) {
      rt.cfg.stepmode = 1;
      motorApplyStepMode(rt);
      rt.writeNow = 1;
    }
    return;
  }

  // Set half/micro-step mode: :SH#
  if (strcmp(rawCmd, "SH") == 0) {
    if (rt.isMoving == 0) {
      rt.cfg.stepmode = (DEFAULT_STEP_MODE > 1)
                            ? motorNormalizeStepMode(DEFAULT_STEP_MODE)
                            : 2;
      motorApplyStepMode(rt);
      rt.writeNow = 1;
    }
    return;
  }

  // Get step delay / speed: :GD# -> %02X#
  if (strcmp(rawCmd, "GD") == 0) {
    char buff[12];
    snprintf(buff, sizeof(buff), "%02X#", stepDelayByte);
    protocolSendRaw(rt, buff);
    return;
  }

  // Set step delay / speed: :SDXX#
  if (rawCmd[0] == 'S' && rawCmd[1] == 'D') {
    const uint8_t val = static_cast<uint8_t>(strtol(rawCmd + 2, nullptr, 16) & 0xFF);
    stepDelayByte = (val == 0) ? 0x02 : val;
    if (stepDelayByte <= 0x04) {
      rt.cfg.motorspeed = SPEED_FAST;
    } else if (stepDelayByte <= 0x08) {
      rt.cfg.motorspeed = SPEED_MED;
    } else {
      rt.cfg.motorspeed = SPEED_SLOW;
    }
    rt.writeNow = 1;
    return;
  }

  // Get LCD backlight value: :GB# -> 00#
  if (strcmp(rawCmd, "GB") == 0) {
    protocolSendRaw(rt, "00#");
    return;
  }
}

#endif  // PROTOCOL_MOONLITE
