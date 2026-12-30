#include "temp_sensor.h"

#if USER_DS18B20_ENABLED

#include <DallasTemperature.h>
#include <OneWire.h>
#include <math.h>

namespace {
constexpr uint32_t TEMP_CONV_WAIT_MS = 1000;  // Safe margin over 12-bit 750ms conversion
constexpr uint32_t TEMP_IDLE_WAIT_MS = 8000;  // Duty-cycle rest to cut probe self-heating

OneWire oneWire(PIN_DS18B20_DQ);
DallasTemperature sensors(&oneWire);
DeviceAddress probeAddr = {};

bool hasRequested = false;
bool firstValidRead = false;
uint32_t lastSampleMs = 0;
uint8_t prevCompState = 0;
float startTemp = 20.0f;
}  // namespace

void tempInit(FocuserRuntime &rt) {
  sensors.begin();
  sensors.setWaitForConversion(false);

  rt.temperature = 20.0f;
  rt.tempCompState = 0;
  prevCompState = 0;
  firstValidRead = false;
  hasRequested = false;
  lastSampleMs = millis();

  if (sensors.getAddress(probeAddr, 0)) {
    rt.tempProbeFound = 1;
    rt.tempCompAvailable = 1;
    uint8_t res = rt.cfg.tempresolution;
    if (res < 9) {
      res = 9;
    } else if (res > 12) {
      res = 12;
    }
    rt.cfg.tempresolution = res;
    sensors.setResolution(probeAddr, res);
    sensors.requestTemperatures();
    hasRequested = true;
  } else {
    rt.tempProbeFound = 0;
    rt.tempCompAvailable = 0;
  }
}

void tempSetResolution(FocuserRuntime &rt, uint8_t res) {
  if (res < 9) {
    res = 9;
  } else if (res > 12) {
    res = 12;
  }
  rt.cfg.tempresolution = res;
  if (rt.tempProbeFound != 0) {
    sensors.setResolution(probeAddr, res);
  }
}

void tempUpdate(FocuserRuntime &rt) {
  if (rt.tempProbeFound == 0 || rt.state != State_Idle) {
    return;
  }

  const uint32_t nowMs = millis();
  const uint32_t waitMs = hasRequested ? TEMP_CONV_WAIT_MS : TEMP_IDLE_WAIT_MS;
  if (static_cast<uint32_t>(nowMs - lastSampleMs) < waitMs) {
    return;
  }
  lastSampleMs = nowMs;

  if (!hasRequested) {
    sensors.requestTemperatures();
    hasRequested = true;
    return;
  }

  const float rawTemp = sensors.getTempC(probeAddr);
  hasRequested = false;

  if (rawTemp == DEVICE_DISCONNECTED_C || rawTemp <= -40.0f || rawTemp >= 85.0f) {
    return;
  }

  const float tempVal = rawTemp + TEMP_OFFSET_C;
  rt.temperature = tempVal;
  if (!firstValidRead) {
    firstValidRead = true;
    startTemp = tempVal;
  }

  if (prevCompState != rt.tempCompState) {
    prevCompState = rt.tempCompState;
    if (rt.tempCompState == 1) {
      startTemp = tempVal;
    }
  }

  if (rt.tempCompState == 1 && fabsf(tempVal - startTemp) >= 1.0f) {
    const bool tempFell = (tempVal < startTemp);
    int32_t newPos = rt.targetPos;
    if (rt.cfg.tcdirection == MOVING_IN) {
      newPos = tempFell ? (rt.targetPos - rt.cfg.tempcoefficient)
                        : (rt.targetPos + rt.cfg.tempcoefficient);
    } else {
      newPos = tempFell ? (rt.targetPos + rt.cfg.tempcoefficient)
                        : (rt.targetPos - rt.cfg.tempcoefficient);
    }
    rt.targetPos = constrain(newPos, 0L, rt.cfg.maxstep);
    startTemp = tempVal;
    rt.writeNow = 1;
  }
}

#else

void tempInit(FocuserRuntime &rt) {
  rt.temperature = 20.0f;
  rt.tempProbeFound = 0;
  rt.tempCompState = 0;
  rt.tempCompAvailable = 0;
}

void tempSetResolution(FocuserRuntime &rt, uint8_t res) {
  if (res < 9) {
    res = 9;
  } else if (res > 12) {
    res = 12;
  }
  rt.cfg.tempresolution = res;
}

void tempUpdate(FocuserRuntime &rt) {
  (void)rt;
}

#endif  // USER_DS18B20_ENABLED
