#include "buttons.h"

#include "stepper_motor.h"

namespace {
constexpr uint32_t BTN_DEBOUNCE_MS = 30;
constexpr uint32_t HPSW_DEBOUNCE_MS = 15;
constexpr uint32_t JOG_HOLD_MS = BTN_HOLD_MS;
constexpr uint32_t ZERO_HOLD_MS = BTN_ZERO_HOLD_MS;

struct DebouncedInput {
  uint8_t pin;
  uint32_t debounceMs;
  bool rawState;
  bool stableState;
  uint32_t lastChangeMs;

  void init(uint8_t p, uint32_t dbMs) {
    pin = p;
    debounceMs = dbMs;
    pinMode(pin, INPUT_PULLUP);
    const bool active = (digitalRead(pin) == LOW);
    rawState = active;
    stableState = active;
    lastChangeMs = millis();
  }

  bool update(uint32_t nowMs) {
    const bool reading = (digitalRead(pin) == LOW);
    if (reading != rawState) {
      rawState = reading;
      lastChangeMs = nowMs;
    }
    if (static_cast<uint32_t>(nowMs - lastChangeMs) >= debounceMs) {
      stableState = rawState;
    }
    return stableState;
  }
};

DebouncedInput btnIn;
DebouncedInput btnOut;
DebouncedInput hpsw;

bool prevInPressed = false;
bool prevOutPressed = false;
bool waitReleaseAfterStop = false;
bool zeroedThisHold = false;
bool continuousJogActive = false;
uint32_t singlePressStartMs = 0;
uint32_t bothPressStartMs = 0;
}  // namespace

void buttonsInit() {
  btnIn.init(PIN_BTN_IN, BTN_DEBOUNCE_MS);
  btnOut.init(PIN_BTN_OUT, BTN_DEBOUNCE_MS);
  hpsw.init(PIN_HPSW, HPSW_DEBOUNCE_MS);
  prevInPressed = false;
  prevOutPressed = false;
  waitReleaseAfterStop = false;
  zeroedThisHold = false;
  continuousJogActive = false;
  singlePressStartMs = 0;
  bothPressStartMs = 0;
}

void buttonsUpdate(FocuserRuntime &rt) {
  const uint32_t nowMs = millis();

  const bool limitActive = hpsw.update(nowMs);
  rt.hpswActive = limitActive ? 1 : 0;
  if (limitActive) {
    if (rt.isMoving != 0 && rt.moveDirection == MOVING_IN) {
      motorHalt(rt);
      continuousJogActive = false;
      rt.limitTripped = 1;
    }
  } else {
    rt.limitTripped = 0;
  }

  const bool inPressed = btnIn.update(nowMs);
  const bool outPressed = btnOut.update(nowMs);
  if (inPressed || outPressed) {
    rt.lastActivityMillis = nowMs;
  }
  const bool inEdge = inPressed && !prevInPressed;
  const bool outEdge = outPressed && !prevOutPressed;

  // Pressing either button on a rising edge during a host-commanded move acts as an immediate stop
  if ((inEdge || outEdge) && rt.isMoving != 0 && rt.manualMoveDir == 0) {
    motorHalt(rt);
    continuousJogActive = false;
    waitReleaseAfterStop = true;
    prevInPressed = inPressed;
    prevOutPressed = outPressed;
    return;
  }

  if (waitReleaseAfterStop) {
    if (!inPressed && !outPressed) {
      waitReleaseAfterStop = false;
      zeroedThisHold = false;
      continuousJogActive = false;
    }
    prevInPressed = inPressed;
    prevOutPressed = outPressed;
    return;
  }

  // Both buttons held for >= 2s zeros focuser position
  if (inPressed && outPressed) {
    if (!(prevInPressed && prevOutPressed)) {
      bothPressStartMs = nowMs;
      zeroedThisHold = false;
      if (rt.manualMoveDir != 0) {
        motorStopManualJog(rt);
      }
      continuousJogActive = false;
    } else if (!zeroedThisHold &&
               static_cast<uint32_t>(nowMs - bothPressStartMs) >= ZERO_HOLD_MS) {
      if (rt.manualMoveDir != 0) {
        motorStopManualJog(rt);
      }
      continuousJogActive = false;
      motorSyncPosition(rt, 0);
      rt.writeNow = 1;
      zeroedThisHold = true;
      waitReleaseAfterStop = true;
    }
    prevInPressed = inPressed;
    prevOutPressed = outPressed;
    return;
  }

  // Handle release of continuous manual jog
  if (prevInPressed && !inPressed) {
    if (continuousJogActive && rt.manualMoveDir == 1) {
      motorStopManualJog(rt);
    }
    continuousJogActive = false;
  }
  if (prevOutPressed && !outPressed) {
    if (continuousJogActive && rt.manualMoveDir == 2) {
      motorStopManualJog(rt);
    }
    continuousJogActive = false;
  }

  // Single IN button
  if (inPressed && !outPressed) {
    if (inEdge) {
      singlePressStartMs = nowMs;
      continuousJogActive = false;
      if (rt.state == State_Idle && rt.limitTripped == 0 && rt.currentPos > 0) {
        const int32_t step = (rt.cfg.pbsteps > 0) ? rt.cfg.pbsteps : 1;
        rt.targetPos = constrain(rt.currentPos - step, 0L, rt.cfg.maxstep);
        rt.manualMoveDir = 1;
        rt.isMoving = 1;
        rt.writeNow = 1;
      }
    } else if (!continuousJogActive &&
               static_cast<uint32_t>(nowMs - singlePressStartMs) >= JOG_HOLD_MS) {
      continuousJogActive = true;
      motorStartManualJog(rt, MOVING_IN);
    }
  }

  // Single OUT button
  if (outPressed && !inPressed) {
    if (outEdge) {
      singlePressStartMs = nowMs;
      continuousJogActive = false;
      if (rt.state == State_Idle && rt.currentPos < rt.cfg.maxstep) {
        const int32_t step = (rt.cfg.pbsteps > 0) ? rt.cfg.pbsteps : 1;
        rt.targetPos = constrain(rt.currentPos + step, 0L, rt.cfg.maxstep);
        rt.manualMoveDir = 2;
        rt.isMoving = 1;
        rt.writeNow = 1;
      }
    } else if (!continuousJogActive &&
               static_cast<uint32_t>(nowMs - singlePressStartMs) >= JOG_HOLD_MS) {
      continuousJogActive = true;
      motorStartManualJog(rt, MOVING_OUT);
    }
  }

  prevInPressed = inPressed;
  prevOutPressed = outPressed;
}
