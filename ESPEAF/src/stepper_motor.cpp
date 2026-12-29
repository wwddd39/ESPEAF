#include "stepper_motor.h"

#include <stdlib.h>

namespace {
constexpr uint32_t TIMER_TICK_US = 100;
constexpr uint32_t STEP_PULSE_US = 3;

enum IsrPhase : uint8_t {
  PHASE_MOVE = 0,
  PHASE_BACKLASH = 1
};

hw_timer_t *stepTimer = nullptr;
portMUX_TYPE motorMux = portMUX_INITIALIZER_UNLOCKED;

volatile bool isrActive = false;
volatile bool isrMoveDone = false;
volatile uint8_t isrPhase = PHASE_MOVE;
volatile uint8_t isrMoveDir = MOVING_IN;
volatile uint8_t isrReverseDir = 0;
volatile int32_t isrCurrentPos = 0;
volatile int32_t isrTargetPos = 0;
volatile int64_t isrShaftSteps = 0;
volatile uint8_t isrBacklashRemaining = 0;
volatile uint32_t isrCruiseTicks = 6;
volatile uint32_t isrStartTicks = 18;
volatile uint32_t isrWaitTicks = 1;
volatile uint32_t isrRampStepsTaken = 0;

bool timerEnabled = false;
uint32_t delayAfterMoveStartMs = 0;
uint32_t lastJogMs = 0;

void IRAM_ATTR onStepTimer() {
  portENTER_CRITICAL_ISR(&motorMux);
  if (!isrActive) {
    portEXIT_CRITICAL_ISR(&motorMux);
    return;
  }

  if (isrWaitTicks > 1) {
    isrWaitTicks--;
    portEXIT_CRITICAL_ISR(&motorMux);
    return;
  }

  if (isrPhase == PHASE_BACKLASH && isrBacklashRemaining == 0) {
    if (isrCurrentPos == isrTargetPos) {
      isrActive = false;
      isrMoveDone = true;
      portEXIT_CRITICAL_ISR(&motorMux);
      return;
    }
    isrPhase = PHASE_MOVE;
    isrRampStepsTaken = 0;
  }

  if (isrPhase == PHASE_MOVE && isrCurrentPos == isrTargetPos) {
    isrActive = false;
    isrMoveDone = true;
    portEXIT_CRITICAL_ISR(&motorMux);
    return;
  }

  const bool outDir = (isrMoveDir == MOVING_OUT);
  const bool invert = (isrReverseDir != 0) != MOTOR_INVERT_DIRECTION;
  const uint8_t dirLevel = (outDir != invert) ? HIGH : LOW;
  digitalWrite(PIN_A4988_DIR, dirLevel);
  digitalWrite(PIN_A4988_STEP, HIGH);
  delayMicroseconds(STEP_PULSE_US);
  digitalWrite(PIN_A4988_STEP, LOW);

  if (dirLevel == HIGH) {
    isrShaftSteps++;
  } else {
    isrShaftSteps--;
  }

  if (isrPhase == PHASE_BACKLASH) {
    if (isrBacklashRemaining > 0) {
      isrBacklashRemaining--;
    }
    if (isrBacklashRemaining == 0) {
      if (isrCurrentPos == isrTargetPos) {
        isrActive = false;
        isrMoveDone = true;
        portEXIT_CRITICAL_ISR(&motorMux);
        return;
      }
      isrPhase = PHASE_MOVE;
      isrRampStepsTaken = 0;
    }
  } else {
    if (isrMoveDir == MOVING_IN) {
      isrCurrentPos--;
    } else {
      isrCurrentPos++;
    }
    if (isrCurrentPos == isrTargetPos) {
      isrActive = false;
      isrMoveDone = true;
      portEXIT_CRITICAL_ISR(&motorMux);
      return;
    }
  }

  isrRampStepsTaken++;
  uint32_t rem = 0;
  if (isrPhase == PHASE_BACKLASH) {
    rem = static_cast<uint32_t>(isrBacklashRemaining);
  } else {
    const int32_t diff = isrTargetPos - isrCurrentPos;
    rem = static_cast<uint32_t>(diff >= 0 ? diff : -diff);
  }

  const uint32_t rampIdx = (isrRampStepsTaken < rem) ? isrRampStepsTaken : rem;
  if (MOTOR_RAMP_STEPS > 0U && rampIdx < MOTOR_RAMP_STEPS) {
    const uint32_t span = (isrStartTicks > isrCruiseTicks)
                              ? (isrStartTicks - isrCruiseTicks)
                              : 0U;
    isrWaitTicks = isrStartTicks - ((span * rampIdx) / MOTOR_RAMP_STEPS);
  } else {
    isrWaitTicks = isrCruiseTicks;
  }
  if (isrWaitTicks < 2U) {
    isrWaitTicks = 2U;
  }

  portEXIT_CRITICAL_ISR(&motorMux);
}

void disableHardwareTimer() {
  if (stepTimer != nullptr && timerEnabled) {
    timerAlarmDisable(stepTimer);
    timerStop(stepTimer);
    timerEnabled = false;
  }
}

void enableHardwareTimer() {
  if (stepTimer != nullptr && !timerEnabled) {
    timerWrite(stepTimer, 0);
    timerAlarmWrite(stepTimer, TIMER_TICK_US, true);
    timerAlarmEnable(stepTimer);
    timerStart(stepTimer);
    timerEnabled = true;
  }
}

void syncFromIsr(FocuserRuntime &rt) {
  portENTER_CRITICAL(&motorMux);
  rt.currentPos = isrCurrentPos;
  rt.outputShaftSteps = isrShaftSteps;
  portEXIT_CRITICAL(&motorMux);
}
}  // namespace

void motorInit(FocuserRuntime &rt) {
  // Drive EN# HIGH first so A4988 stays disabled during boot
  digitalWrite(PIN_A4988_EN, HIGH);
  pinMode(PIN_A4988_EN, OUTPUT);
  digitalWrite(PIN_A4988_EN, HIGH);

  digitalWrite(PIN_A4988_STEP, LOW);
  pinMode(PIN_A4988_STEP, OUTPUT);
  digitalWrite(PIN_A4988_DIR, LOW);
  pinMode(PIN_A4988_DIR, OUTPUT);
  digitalWrite(PIN_A4988_MS1, LOW);
  pinMode(PIN_A4988_MS1, OUTPUT);
  digitalWrite(PIN_A4988_MS2, LOW);
  pinMode(PIN_A4988_MS2, OUTPUT);
  digitalWrite(PIN_A4988_MS3, LOW);
  pinMode(PIN_A4988_MS3, OUTPUT);

  rt.cfg.stepmode = motorNormalizeStepMode(rt.cfg.stepmode);
  motorApplyStepMode(rt);

  rt.state = State_Idle;
  rt.isMoving = 0;
  rt.moveDirection = rt.cfg.focuserdirection;
  rt.manualMoveDir = 0;
  rt.coilActive = 0;
  if (rt.cfg.coilpower != 0) {
    motorSetPower(rt, true);
  }

  portENTER_CRITICAL(&motorMux);
  isrActive = false;
  isrMoveDone = false;
  isrCurrentPos = rt.currentPos;
  isrTargetPos = rt.targetPos;
  isrShaftSteps = rt.outputShaftSteps;
  portEXIT_CRITICAL(&motorMux);

  if (stepTimer == nullptr) {
    stepTimer = timerBegin(0, 80, true);  // 1 MHz (1 us tick)
    timerAttachInterrupt(stepTimer, &onStepTimer, false);
    timerAlarmWrite(stepTimer, TIMER_TICK_US, true);
    timerAlarmDisable(stepTimer);
    timerStop(stepTimer);
    timerWrite(stepTimer, 0);
    timerEnabled = false;
  }

  delayAfterMoveStartMs = millis();
  lastJogMs = millis();
}

int32_t motorNormalizeStepMode(int32_t mode) {
  if (mode <= 1) {
    return 1;
  }
  if (mode <= 2) {
    return 2;
  }
  if (mode <= 4) {
    return 4;
  }
  if (mode <= 8) {
    return 8;
  }
  return 16;
}

void motorApplyStepMode(FocuserRuntime &rt) {
  rt.cfg.stepmode = motorNormalizeStepMode(rt.cfg.stepmode);
  // Allegro A4988 datasheet truth table
  switch (rt.cfg.stepmode) {
    case 1:
      digitalWrite(PIN_A4988_MS1, LOW);
      digitalWrite(PIN_A4988_MS2, LOW);
      digitalWrite(PIN_A4988_MS3, LOW);
      break;
    case 2:
      digitalWrite(PIN_A4988_MS1, HIGH);
      digitalWrite(PIN_A4988_MS2, LOW);
      digitalWrite(PIN_A4988_MS3, LOW);
      break;
    case 4:
      digitalWrite(PIN_A4988_MS1, LOW);
      digitalWrite(PIN_A4988_MS2, HIGH);
      digitalWrite(PIN_A4988_MS3, LOW);
      break;
    case 8:
      digitalWrite(PIN_A4988_MS1, HIGH);
      digitalWrite(PIN_A4988_MS2, HIGH);
      digitalWrite(PIN_A4988_MS3, LOW);
      break;
    case 16:
    default:
      digitalWrite(PIN_A4988_MS1, HIGH);
      digitalWrite(PIN_A4988_MS2, HIGH);
      digitalWrite(PIN_A4988_MS3, HIGH);
      break;
  }
}

void motorSetPower(FocuserRuntime &rt, bool on) {
  if (on) {
    const bool wasOff = (rt.coilActive == 0);
    digitalWrite(PIN_A4988_EN, LOW);
    rt.coilActive = 1;
    if (wasOff) {
      delay(2);  // Allow A4988 charge pump / wake-up before stepping
    }
  } else {
    digitalWrite(PIN_A4988_EN, HIGH);
    rt.coilActive = 0;
  }
}

uint32_t motorGetStepIntervalUs(const FocuserRuntime &rt) {
  int32_t sdelay = rt.cfg.stepdelay;
  switch (rt.cfg.motorspeed) {
    case SPEED_SLOW:
      sdelay = sdelay * 3;
      break;
    case SPEED_MED:
      sdelay = sdelay * 2;
      break;
    case SPEED_FAST:
    default:
      break;
  }

  const int32_t stepMode = motorNormalizeStepMode(rt.cfg.stepmode);
  int32_t interval = sdelay / stepMode;
  if (interval < 200) {
    interval = 200;
  }
  if (interval > 50000) {
    interval = 50000;
  }
  return static_cast<uint32_t>(interval);
}

float motorGetOutputAngleDeg(const FocuserRuntime &rt) {
  const int32_t stepMode = motorNormalizeStepMode(rt.cfg.stepmode);
  const int64_t stepsPerRev =
      static_cast<int64_t>(OUTPUT_FULL_STEPS_PER_REV) * static_cast<int64_t>(stepMode);
  int64_t modSteps = rt.outputShaftSteps % stepsPerRev;
  if (modSteps < 0) {
    modSteps += stepsPerRev;
  }
  return (static_cast<float>(modSteps) * 360.0f) / static_cast<float>(stepsPerRev);
}

bool motorIsTimerRunning() {
  return timerEnabled;
}

void motorHalt(FocuserRuntime &rt) {
  portENTER_CRITICAL(&motorMux);
  isrActive = false;
  isrMoveDone = false;
  rt.currentPos = isrCurrentPos;
  rt.outputShaftSteps = isrShaftSteps;
  isrTargetPos = isrCurrentPos;
  portEXIT_CRITICAL(&motorMux);

  disableHardwareTimer();
  rt.targetPos = rt.currentPos;
  rt.jogging = 0;
  rt.manualMoveDir = 0;
  rt.isMoving = 0;
  if (rt.cfg.coilpower == 0) {
    motorSetPower(rt, false);
  }
  rt.writeNow = 1;
  rt.lastMoveEndMillis = millis();
  rt.state = State_Idle;
}

void motorSyncPosition(FocuserRuntime &rt, int32_t pos) {
  const int32_t clamped = constrain(pos, 0L, rt.cfg.maxstep);
  portENTER_CRITICAL(&motorMux);
  isrCurrentPos = clamped;
  isrTargetPos = clamped;
  isrShaftSteps = clamped;
  portEXIT_CRITICAL(&motorMux);

  rt.currentPos = clamped;
  rt.targetPos = clamped;
  rt.outputShaftSteps = clamped;
  rt.cfg.fposition = clamped;
}

void motorStartManualJog(FocuserRuntime &rt, MoveDirection dir) {
  if (dir == MOVING_IN) {
    if (rt.limitTripped != 0 || rt.currentPos <= 0) {
      return;
    }
    rt.targetPos = 0;
    rt.manualMoveDir = 1;
  } else {
    if (rt.currentPos >= rt.cfg.maxstep) {
      return;
    }
    rt.targetPos = rt.cfg.maxstep;
    rt.manualMoveDir = 2;
  }
  rt.isMoving = 1;
  rt.writeNow = 1;
}

void motorStopManualJog(FocuserRuntime &rt) {
  if (rt.manualMoveDir != 0) {
    motorHalt(rt);
  }
}

void motorUpdate(FocuserRuntime &rt) {
  const uint32_t nowMs = millis();

  if (timerEnabled) {
    syncFromIsr(rt);
  }

  switch (rt.state) {
    case State_Idle:
      if (rt.currentPos != rt.targetPos) {
        if (rt.targetPos < rt.currentPos && rt.limitTripped != 0) {
          rt.targetPos = rt.currentPos;
          rt.isMoving = 0;
          rt.manualMoveDir = 0;
          break;
        }
        rt.isMoving = 1;
        motorSetPower(rt, true);
        rt.state = State_InitMove;
      } else {
        rt.isMoving = 0;
        if (rt.jogging == 1 && (nowMs - lastJogMs >= 50U)) {
          lastJogMs = nowMs;
          if (rt.joggingDirection == 0) {
            if (rt.limitTripped == 0 && rt.targetPos > 0) {
              rt.targetPos--;
            }
          } else if (rt.targetPos < rt.cfg.maxstep) {
            rt.targetPos++;
          }
          rt.writeNow = 1;
        }
      }
      break;

    case State_InitMove: {
      if (rt.currentPos == rt.targetPos) {
        rt.state = State_MoveEnded;
        break;
      }

      rt.isMoving = 1;
      uint8_t backlashCount = 0;
      uint8_t backlashEnabled = 0;
      if (rt.targetPos < rt.currentPos) {
        rt.moveDirection = MOVING_IN;
        backlashCount = rt.cfg.backlashsteps_in;
        backlashEnabled = rt.cfg.backlash_in_enabled;
      } else {
        rt.moveDirection = MOVING_OUT;
        backlashCount = rt.cfg.backlashsteps_out;
        backlashEnabled = rt.cfg.backlash_out_enabled;
        rt.limitTripped = 0;
      }

      const bool applyBacklash =
          (rt.moveDirection != rt.cfg.focuserdirection) &&
          (backlashEnabled == 1) &&
          (backlashCount > 0);
      rt.cfg.focuserdirection = rt.moveDirection;

      const uint32_t intervalUs = motorGetStepIntervalUs(rt);
      uint32_t cruiseTicks = intervalUs / TIMER_TICK_US;
      if (cruiseTicks < 2U) {
        cruiseTicks = 2U;
      }
      uint32_t startTicks = cruiseTicks * 3U;
      if (startTicks > cruiseTicks + 30U) {
        startTicks = cruiseTicks + 30U;
      }

      motorApplyStepMode(rt);
      motorSetPower(rt, true);

      portENTER_CRITICAL(&motorMux);
      isrCurrentPos = rt.currentPos;
      isrTargetPos = rt.targetPos;
      isrShaftSteps = rt.outputShaftSteps;
      isrMoveDir = rt.moveDirection;
      isrReverseDir = rt.cfg.reversedirection;
      isrCruiseTicks = cruiseTicks;
      isrStartTicks = startTicks;
      isrWaitTicks = 1;
      isrRampStepsTaken = 0;
      isrBacklashRemaining = applyBacklash ? backlashCount : 0;
      isrPhase = applyBacklash ? PHASE_BACKLASH : PHASE_MOVE;
      isrMoveDone = false;
      isrActive = true;
      portEXIT_CRITICAL(&motorMux);

      rt.state = applyBacklash ? State_ApplyBacklash : State_Moving;
      enableHardwareTimer();
      break;
    }

    case State_ApplyBacklash:
    case State_Moving: {
      bool done = false;
      uint8_t phase = PHASE_MOVE;
      portENTER_CRITICAL(&motorMux);
      done = isrMoveDone;
      phase = isrPhase;
      // Allow live target updates (e.g., if target changed)
      if (!done && isrActive && rt.targetPos != isrTargetPos) {
        if ((rt.moveDirection == MOVING_IN && rt.targetPos <= isrCurrentPos) ||
            (rt.moveDirection == MOVING_OUT && rt.targetPos >= isrCurrentPos)) {
          isrTargetPos = rt.targetPos;
        }
      }
      portEXIT_CRITICAL(&motorMux);

      if (done) {
        disableHardwareTimer();
        syncFromIsr(rt);
        rt.state = State_MoveEnded;
      } else {
        rt.state = (phase == PHASE_BACKLASH) ? State_ApplyBacklash : State_Moving;
      }
      break;
    }

    case State_MoveEnded:
      disableHardwareTimer();
      syncFromIsr(rt);
      delayAfterMoveStartMs = nowMs;
      rt.state = State_DelayAfterMove;
      break;

    case State_DelayAfterMove:
      if (static_cast<uint32_t>(nowMs - delayAfterMoveStartMs) >= rt.cfg.delayaftermove) {
        rt.state = State_FinishedMove;
      }
      break;

    case State_FinishedMove:
      if (rt.cfg.coilpower == 0) {
        motorSetPower(rt, false);
      }
      rt.isMoving = 0;
      rt.manualMoveDir = 0;
      rt.writeNow = 1;
      rt.lastMoveEndMillis = nowMs;
      rt.state = State_Idle;
      break;

    default:
      disableHardwareTimer();
      rt.state = State_Idle;
      break;
  }
}
