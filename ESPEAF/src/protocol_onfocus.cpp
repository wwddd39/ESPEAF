#include "protocol.h"

#if defined(PROTOCOL_ONFOCUS)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stepper_motor.h"

void protocolHandleOnFocus(FocuserRuntime &rt, const char *rawCmd) {
  const size_t len = strlen(rawCmd);
  if (len < 2) {
    return;
  }

  const bool isPoll =
      (strcmp(rawCmd, "GP") == 0) ||
      (strcmp(rawCmd, "IS") == 0) ||
      (strcmp(rawCmd, "GM") == 0) ||
      (strcmp(rawCmd, "GT") == 0);
  protocolRecordCommand(rt, rawCmd, isPoll);

  // Handshake: :IP# -> On-Focus# (exact 9 bytes expected by INDI onfocus driver)
  if (strcmp(rawCmd, "IP") == 0) {
    protocolSendRaw(rt, "On-Focus#");
    return;
  }

  // Get current position: :GP# -> <pos>#
  if (strcmp(rawCmd, "GP") == 0) {
    char buff[24];
    snprintf(buff, sizeof(buff), "%ld#", static_cast<long>(rt.currentPos));
    protocolSendRaw(rt, buff);
    return;
  }

  // Get max position: :GM# -> <maxPos>#
  if (strcmp(rawCmd, "GM") == 0) {
    char buff[24];
    snprintf(buff, sizeof(buff), "%ld#", static_cast<long>(rt.cfg.maxstep));
    protocolSendRaw(rt, buff);
    return;
  }

  // Is moving: :IS# -> M# or S#
  if (strcmp(rawCmd, "IS") == 0) {
    protocolSendRaw(rt, (rt.isMoving != 0) ? "M#" : "S#");
    return;
  }

  // Optional temperature read: :GT# -> <temp>#
  if (strcmp(rawCmd, "GT") == 0) {
    char buff[24];
    snprintf(buff, sizeof(buff), "%.2f#", static_cast<double>(rt.temperature));
    protocolSendRaw(rt, buff);
    return;
  }

  // Move absolute: :MA<pos>#
  if (rawCmd[0] == 'M' && rawCmd[1] == 'A') {
    int32_t tmpPos = static_cast<int32_t>(atol(rawCmd + 2));
    tmpPos = constrain(tmpPos, 0L, rt.cfg.maxstep);
    if (tmpPos < rt.currentPos && rt.limitTripped != 0) {
      return;
    }
    rt.targetPos = tmpPos;
    rt.writeNow = 1;
    if (rt.targetPos != rt.currentPos) {
      rt.isMoving = 1;
    }
    return;
  }

  // Halt: :MH#
  if (strcmp(rawCmd, "MH") == 0) {
    motorHalt(rt);
    return;
  }

  // Set zero position: :SZ#
  if (strcmp(rawCmd, "SZ") == 0) {
    motorHalt(rt);
    motorSyncPosition(rt, 0);
    rt.writeNow = 1;
    return;
  }

  // Set max position: :SM<maxPos>#
  if (rawCmd[0] == 'S' && rawCmd[1] == 'M') {
    int32_t tmpMax = static_cast<int32_t>(atol(rawCmd + 2));
    if (tmpMax > FOCUSER_UPPER_LIMIT) {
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
    return;
  }

  // Optional sync position: :SP<pos>#
  if (rawCmd[0] == 'S' && rawCmd[1] == 'P') {
    if (rt.isMoving == 0) {
      int32_t tmpPos = static_cast<int32_t>(atol(rawCmd + 2));
      motorSyncPosition(rt, tmpPos);
      rt.writeNow = 1;
    }
    return;
  }
}

#endif  // PROTOCOL_ONFOCUS
