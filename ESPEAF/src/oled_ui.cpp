#include "oled_ui.h"

#if USER_OLED_ENABLED

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "protocol.h"
#include "stepper_motor.h"

namespace {
constexpr int16_t DIAL_CX = 103;
constexpr int16_t DIAL_CY = 30;
constexpr int16_t DIAL_R = 16;
constexpr int16_t POINTER_LEN = 13;
constexpr float DEG_TO_RAD_F = 0.0174532925f;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
bool displayReady = false;
bool lastDisplayEnabled = true;
uint32_t lastRefreshMs = 0;

const char *stateToLabel(const FocuserRuntime &rt) {
  if (rt.limitTripped != 0) {
    return "LIM!";
  }
  if (rt.manualMoveDir == 1) {
    return "MAN<";
  }
  if (rt.manualMoveDir == 2) {
    return "MAN>";
  }
  switch (rt.state) {
    case State_Idle:
      return (rt.jogging != 0) ? "JOG" : "IDLE";
    case State_InitMove:
    case State_Moving:
      return (rt.moveDirection == MOVING_IN) ? "IN" : "OUT";
    case State_ApplyBacklash:
      return "BKL";
    case State_MoveEnded:
    case State_DelayAfterMove:
    case State_FinishedMove:
      return "WAIT";
    default:
      return "IDLE";
  }
}

char speedToChar(uint8_t spd) {
  switch (spd) {
    case SPEED_SLOW:
      return 'S';
    case SPEED_MED:
      return 'M';
    case SPEED_FAST:
    default:
      return 'F';
  }
}

void printTrimmedField(int16_t x, int16_t y, const char *prefix, const char *value,
                       size_t maxValChars) {
  char line[24];
  char clipped[16];
  size_t len = strlen(value);
  if (len > maxValChars) {
    len = maxValChars;
  }
  memcpy(clipped, value, len);
  clipped[len] = '\0';
  snprintf(line, sizeof(line), "%s%s", prefix, clipped);
  display.setCursor(x, y);
  display.print(line);
}

void drawOutputShaftDial(float angleDeg) {
  display.drawCircle(DIAL_CX, DIAL_CY, DIAL_R, SSD1306_WHITE);

  // Cardinal ticks: 0 deg at top, clockwise
  display.drawFastVLine(DIAL_CX, DIAL_CY - DIAL_R, 3, SSD1306_WHITE);
  display.drawFastVLine(DIAL_CX, DIAL_CY + DIAL_R - 2, 3, SSD1306_WHITE);
  display.drawFastHLine(DIAL_CX - DIAL_R, DIAL_CY, 3, SSD1306_WHITE);
  display.drawFastHLine(DIAL_CX + DIAL_R - 2, DIAL_CY, 3, SSD1306_WHITE);

  const float rad = angleDeg * DEG_TO_RAD_F;
  const int16_t tipX = DIAL_CX + static_cast<int16_t>(lroundf(sinf(rad) * POINTER_LEN));
  const int16_t tipY = DIAL_CY - static_cast<int16_t>(lroundf(cosf(rad) * POINTER_LEN));
  display.drawLine(DIAL_CX, DIAL_CY, tipX, tipY, SSD1306_WHITE);
  display.fillCircle(DIAL_CX, DIAL_CY, 2, SSD1306_WHITE);

  char angleText[12];
  snprintf(angleText, sizeof(angleText), "%.1f", angleDeg);
  const int16_t textLen = static_cast<int16_t>(strlen(angleText));
  const int16_t textW = textLen * 6;
  const int16_t startX = DIAL_CX - ((textW + 4) / 2);
  display.setCursor(startX, 53);
  display.print(angleText);
  display.drawCircle(startX + textW + 2, 54, 1, SSD1306_WHITE);
}
}  // namespace

bool oledInit() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(400000);
  Wire.setTimeOut(50);

  // Probe OLED first so an unpopulated display never stalls I2C or boot
  Wire.beginTransmission(OLED_ADDRESS);
  if (Wire.endTransmission() != 0) {
    Wire.end();
    displayReady = false;
    return false;
  }

  displayReady = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  if (displayReady) {
    lastDisplayEnabled = true;
    display.setRotation(OLED_ROTATE_180 ? 2 : 0);
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextWrap(false);
    display.display();
  }
  return displayReady;
}

void oledShowBootScreen() {
  if (!displayReady) {
    return;
  }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 8);
  display.print("ESPEAF [");
  display.print(protocolDisplayName());
  display.println("]");
  display.setCursor(0, 22);
  display.println("ESP32-C3 SuperMini");
  display.setCursor(0, 36);
  display.println("USB CDC @ 9600 bps");
  display.setCursor(0, 50);
  display.println("Ready...");
  display.display();
}

void oledUpdate(const FocuserRuntime &rt) {
  if (!displayReady) {
    return;
  }

  const uint32_t nowMs = millis();
  if (static_cast<uint32_t>(nowMs - lastRefreshMs) < OLED_REFRESH_INTERVAL_MS) {
    return;
  }
  lastRefreshMs = nowMs;

  const bool enabled = (rt.cfg.display_enabled != 0);
  if (!enabled) {
    if (lastDisplayEnabled) {
      display.clearDisplay();
      display.display();
      display.ssd1306_command(SSD1306_DISPLAYOFF);
      lastDisplayEnabled = false;
    }
    return;
  }
  if (!lastDisplayEnabled) {
    display.ssd1306_command(SSD1306_DISPLAYON);
    lastDisplayEnabled = true;
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);

  // Top status bar
  display.setCursor(0, 0);
  display.print(stateToLabel(rt));

  display.setCursor(29, 0);
  if (rt.comm.rxCmdCount > 0) {
    display.print("OK");
  } else if (rt.comm.rxBytes > 0) {
    display.print("RAW");
  } else {
    display.print("--");
  }

  char rightTopBuf[16];
  if (rt.comm.rxCmdCount == 0 && rt.comm.rxBytes > 0) {
    snprintf(rightTopBuf, sizeof(rightTopBuf), "B:%lu",
             static_cast<unsigned long>(rt.comm.rxBytes));
  } else if (rt.tempProbeFound != 0) {
    const float dispTemp = (rt.cfg.tempmode == 0)
                               ? (rt.temperature * 1.8f + 32.0f)
                               : rt.temperature;
    const char unit = (rt.cfg.tempmode == 0) ? 'F' : 'C';
    snprintf(rightTopBuf, sizeof(rightTopBuf), "%.1f%c", dispTemp, unit);
  } else {
    snprintf(rightTopBuf, sizeof(rightTopBuf), "NoTmp");
  }
  display.setCursor(54, 0);
  display.print(rightTopBuf);

  display.drawFastHLine(0, 9, SCREEN_WIDTH, SSD1306_WHITE);
  display.drawFastVLine(77, 10, SCREEN_HEIGHT - 10, SSD1306_WHITE);

  // Left telemetry panel (fits 12 chars per row)
  char buf[20];
  snprintf(buf, sizeof(buf), "%ld", static_cast<long>(rt.currentPos));
  printTrimmedField(0, 12, "P:", buf, 10);

  snprintf(buf, sizeof(buf), "%ld", static_cast<long>(rt.targetPos));
  printTrimmedField(0, 22, "T:", buf, 10);

  snprintf(buf, sizeof(buf), "1/%-2ld %c %s",
           static_cast<long>(rt.cfg.stepmode),
           speedToChar(rt.cfg.motorspeed),
           (rt.coilActive != 0) ? "ON" : "--");
  printTrimmedField(0, 32, "", buf, 12);

  printTrimmedField(0, 42, "R:", rt.comm.lastCmd, 10);
  printTrimmedField(0, 52, "A:", rt.comm.lastActionCmd, 10);

  // Right output-shaft (focuser knob) dial & angle
  drawOutputShaftDial(motorGetOutputAngleDeg(rt));

  display.display();
}

#else

bool oledInit() {
  return false;
}

void oledShowBootScreen() {}

void oledUpdate(const FocuserRuntime &rt) {
  (void)rt;
}

#endif  // USER_OLED_ENABLED
