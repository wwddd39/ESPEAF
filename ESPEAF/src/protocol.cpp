#include "protocol.h"

#include <stdio.h>
#include <string.h>

namespace {
constexpr uint8_t CMD_QUEUE_SIZE = 8;
constexpr uint8_t MAX_CMD_LEN = 31;

struct CmdQueue {
  char items[CMD_QUEUE_SIZE][MAX_CMD_LEN + 1];
  uint8_t head;
  uint8_t tail;
  uint8_t count;
};

CmdQueue cmdQueue = {};
char rxBuffer[MAX_CMD_LEN + 1] = {};
uint8_t rxLen = 0;
bool inFrame = false;

bool queuePush(const char *cmd) {
  if (cmdQueue.count >= CMD_QUEUE_SIZE) {
    return false;
  }
  strncpy(cmdQueue.items[cmdQueue.tail], cmd, MAX_CMD_LEN);
  cmdQueue.items[cmdQueue.tail][MAX_CMD_LEN] = '\0';
  cmdQueue.tail = (cmdQueue.tail + 1) % CMD_QUEUE_SIZE;
  cmdQueue.count++;
  return true;
}

bool queuePop(char *out, size_t outSize) {
  if (cmdQueue.count == 0 || outSize == 0) {
    return false;
  }
  strncpy(out, cmdQueue.items[cmdQueue.head], outSize - 1);
  out[outSize - 1] = '\0';
  cmdQueue.head = (cmdQueue.head + 1) % CMD_QUEUE_SIZE;
  cmdQueue.count--;
  return true;
}

void copySanitized(char *dst, size_t dstSize, const char *src) {
  if (dstSize == 0) {
    return;
  }
  size_t i = 0;
  for (; i < dstSize - 1 && src[i] != '\0'; ++i) {
    const char c = src[i];
    dst[i] = (c == '\r' || c == '\n') ? ' ' : c;
  }
  dst[i] = '\0';
}
}  // namespace

const char *protocolDisplayName() {
#if defined(PROTOCOL_ONFOCUS)
  return "OnFocus";
#elif defined(PROTOCOL_MOONLITE)
  return "MoonLite";
#else
  return "myFP2";
#endif
}

void protocolSendRaw(FocuserRuntime &rt, const char *packet) {
  Serial.print(packet);
  copySanitized(rt.comm.lastReply, sizeof(rt.comm.lastReply), packet);
}

void protocolRecordCommand(FocuserRuntime &rt, const char *rawCmd, bool isPoll) {
  rt.comm.rxCmdCount++;
  rt.comm.lastRxMillis = millis();
  char framed[MAX_CMD_LEN + 3];
  snprintf(framed, sizeof(framed), ":%s#", rawCmd);
  copySanitized(rt.comm.lastCmd, sizeof(rt.comm.lastCmd), framed);
  if (!isPoll) {
    copySanitized(rt.comm.lastActionCmd, sizeof(rt.comm.lastActionCmd), framed);
    rt.lastActivityMillis = rt.comm.lastRxMillis;
  }
}

void protocolInit(FocuserRuntime &rt) {
  cmdQueue.head = 0;
  cmdQueue.tail = 0;
  cmdQueue.count = 0;
  rxLen = 0;
  inFrame = false;
  rt.comm.rxBytes = 0;
  rt.comm.rxCmdCount = 0;
  rt.comm.lastRxMillis = 0;
  strcpy(rt.comm.lastCmd, "-");
  strcpy(rt.comm.lastActionCmd, "-");
  strcpy(rt.comm.lastReply, "-");
#if defined(PROTOCOL_MOONLITE)
  protocolMoonLiteReset(rt);
#endif
}

void protocolPollSerial(FocuserRuntime &rt) {
  while (Serial.available() > 0) {
    const int raw = Serial.read();
    if (raw < 0) {
      break;
    }
    const char inChar = static_cast<char>(raw);
    rt.comm.rxBytes++;
    rt.comm.lastRxMillis = millis();

    if (inChar == ':') {
      rxLen = 0;
      rxBuffer[0] = '\0';
      inFrame = true;
    } else if (inChar == EOC) {
      if (inFrame) {
        rxBuffer[rxLen] = '\0';
        queuePush(rxBuffer);
        rxLen = 0;
        inFrame = false;
      }
    } else if (inFrame) {
      if (rxLen < MAX_CMD_LEN) {
        rxBuffer[rxLen++] = inChar;
        rxBuffer[rxLen] = '\0';
      }
    }
  }
}

void protocolProcessQueue(FocuserRuntime &rt,
                          SaveConfigCallback saveConfigCb,
                          ResetDefaultsCallback resetDefaultsCb) {
  char rawCmd[MAX_CMD_LEN + 1];
  while (queuePop(rawCmd, sizeof(rawCmd))) {
    if (rawCmd[0] == '\0') {
      continue;
    }
#if defined(PROTOCOL_ONFOCUS)
    (void)saveConfigCb;
    (void)resetDefaultsCb;
    protocolHandleOnFocus(rt, rawCmd);
#elif defined(PROTOCOL_MOONLITE)
    (void)saveConfigCb;
    (void)resetDefaultsCb;
    protocolHandleMoonLite(rt, rawCmd);
#else
    protocolHandleMfp2(rt, rawCmd, saveConfigCb, resetDefaultsCb);
#endif
  }
}
