#pragma once

#include "focuser_config.h"

using SaveConfigCallback = void (*)(FocuserRuntime &rt);
using ResetDefaultsCallback = void (*)(FocuserRuntime &rt);

const char *protocolDisplayName();
void protocolInit(FocuserRuntime &rt);
void protocolPollSerial(FocuserRuntime &rt);
void protocolProcessQueue(FocuserRuntime &rt,
                          SaveConfigCallback saveConfigCb,
                          ResetDefaultsCallback resetDefaultsCb);

// Shared helpers for protocol implementations
void protocolSendRaw(FocuserRuntime &rt, const char *packet);
void protocolRecordCommand(FocuserRuntime &rt, const char *rawCmd, bool isPoll);

// Per-protocol command dispatchers (compiled conditionally)
void protocolHandleMfp2(FocuserRuntime &rt,
                        const char *rawCmd,
                        SaveConfigCallback saveConfigCb,
                        ResetDefaultsCallback resetDefaultsCb);
void protocolHandleOnFocus(FocuserRuntime &rt, const char *rawCmd);
void protocolMoonLiteReset(const FocuserRuntime &rt);
void protocolHandleMoonLite(FocuserRuntime &rt, const char *rawCmd);
