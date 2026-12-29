#pragma once

#include "focuser_config.h"

bool oledInit();
void oledShowBootScreen();
void oledUpdate(const FocuserRuntime &rt);
