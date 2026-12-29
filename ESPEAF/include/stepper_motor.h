#pragma once

#include "focuser_config.h"

void motorInit(FocuserRuntime &rt);
int32_t motorNormalizeStepMode(int32_t mode);
void motorApplyStepMode(FocuserRuntime &rt);
void motorSetPower(FocuserRuntime &rt, bool on);
uint32_t motorGetStepIntervalUs(const FocuserRuntime &rt);
float motorGetOutputAngleDeg(const FocuserRuntime &rt);
bool motorIsTimerRunning();

void motorHalt(FocuserRuntime &rt);
void motorSyncPosition(FocuserRuntime &rt, int32_t pos);
void motorStartManualJog(FocuserRuntime &rt, MoveDirection dir);
void motorStopManualJog(FocuserRuntime &rt);
void motorUpdate(FocuserRuntime &rt);
