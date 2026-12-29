#pragma once

#include "focuser_config.h"

void tempInit(FocuserRuntime &rt);
void tempSetResolution(FocuserRuntime &rt, uint8_t res);
void tempUpdate(FocuserRuntime &rt);
