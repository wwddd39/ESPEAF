# ESPEAF

基于 **ESP32-C3 SuperMini + A4988** 的开源天文电调焦固件（PlatformIO 工程）。

- **原生 USB-C 免驱直连**（`9600 bps`），支持直接连接图谱天文盒子、INDI、ASCOM 等常见天文软件。
- **三协议可选**：在 [include/user_config.h](include/user_config.h) 中通过 `USER_PROTOCOL` 选择 `myFP2`、`OnFocus` 或 `MoonLite`，每次编译/上传仅生成单一协议固件及对应的单文件合并烧录镜像（`release/ESPEAF_ESP32C3_<协议名>_merged.bin`）。
- **独立驱动实现**：ESP32-C3 100 µs 硬件定时器中断发脉冲 + 32 步线性软启停加减速 + NVS 掉电自动保存位置（静止 10 秒后写入）。
- **外设按需选装**：**OLED 屏幕** 和 **DS18B20 温度探头** 均支持启动自动探测，不焊接/不连接也不会卡死，不影响电调焦核心功能；也可在配置中编译期彻底裁剪。
- **集中式快捷配置**：方向反转、细分、速度、行程、按键功能、OLED 旋转 180° 等全部集中在 [include/user_config.h](include/user_config.h)。

---

## 一、三个协议固件怎么选？

| 固件文件（`release/`） | 兼容协议 | 位置上限 | 温度 / 温补 | 适用场景 |
| --- | --- | --- | --- | --- |
| `ESPEAF_ESP32C3_myFP2_merged.bin` | **myFocuserPro2**（v338 指令集） | `400,000` | 支持（`:06#` 等） | **首选推荐**；功能最全，支持回差、细分、速度、线圈保持等参数 |
| `ESPEAF_ESP32C3_OnFocus_merged.bin` | **OnFocus**（INDI `indi_onfocus_focus`） | `400,000` | 可选 `:GT#` | 适用于仅选 OnFocus 驱动的环境 |
| `ESPEAF_ESP32C3_MoonLite_merged.bin` | **MoonLite**（16 位十六进制） | `65,535` | 支持（`:GT#`、`+`/`-`） | 兼容最广的天文通用协议（ASIAIR / N.I.N.A. / INDI / ASCOM） |

> **长行程提示**：标准 MoonLite 协议上限为 `65,535` 步。若使用 `1.8° + 19:1` 减速机且调焦行程超过 4 圈，使用 MoonLite 固件时建议将 `USER_DEFAULT_STEP_MODE` 改为 `2`（`7,600 步/圈`，与商品 EAF 接近）。

---

## 二、硬件接线（ESP32-C3 SuperMini）

| 外设 / 模块 | 模块引脚 | ESP32-C3 引脚 | 备注 |
| --- | --- | --- | --- |
| **A4988** | `STEP` / `DIR` / `EN#` | `GPIO4` / `GPIO5` / `GPIO6` | `EN#` 建议 `10kΩ` 上拉至 `3V3`；`RST#` 与 `SLP#` 短接 |
| **A4988** | `MS1` / `MS2` / `MS3` | `GPIO7` / `GPIO10` / `GPIO21` | `VDD` 接 `3V3`，`VMOT` 并联 `100µF/25V+` 电解电容 |
| **OLED (可选)** | `SDA` / `SCL` | `GPIO8` / `GPIO9` | SSD1306 128×64 I2C (`0x3C`)，`VCC` 接 `3V3` |
| **DS18B20 (可选)** | `DQ` | `GPIO2` | 必须加 `4.7kΩ` 上拉至 `3V3`；`VDD` 接 `3V3` |
| **手动按键** | `SW1` (IN) / `SW2` (OUT) | `GPIO1` / `GPIO3` | 低有效接 `GND`（内部上拉） |
| **零位限位 (可选)** | `HPSW` | `GPIO20` | 低有效接 `GND`（内部上拉），不装不影响使用 |

> 若同时设计了 USB 5V 升压与外部 12V 输入，请务必用双肖特基二极管（如 SS34）隔离防反灌，并将升压端限流调低（如 `Vref ≈ 0.25–0.35V`）以免拉垮 USB 5V。

---

## 三、零编译环境烧录指南

所有合并后的单文件镜像均位于 `release/` 目录，**烧录地址统一为 `0x0`**（无需手动拆分 4 个文件）。

### 方式 A：乐鑫官方网页烧录器（免装软件）
1. 用 **Chrome / Edge** 打开：https://espressif.github.io/esptool-js/
2. 用 USB-C 数据线连接 ESP32-C3 SuperMini，点击 **Connect** 选择对应串口。
3. 在 Flash Address 填写 **`0x0`**，选择对应的 `ESPEAF_ESP32C3_xxx_merged.bin`。
4. 点击 **Program**，等待进度完成并重启板子。

### 方式 B：乐鑫官方 Flash Download Tool（Windows 离线）
1. 打开 Flash Download Tool，芯片选 `ESP32-C3`，WorkMode 选 `USB`。
2. 仅勾选第 1 行：选择对应的 `*_merged.bin`，右侧地址填写 **`0x0`**。
3. 选择 COM 口，点击 **START**。

> **无法连接 / 进不去烧录模式时**：按住板子上的 **`BOOT`** 键不放 → 点按一下 **`RST`**（或重新插拔 USB）→ 松开 **`BOOT`** 键，再点击烧录。

---

## 四、使用说明

### 1. 手动按键
- **短按 `SW1` / `SW2`**：向内 / 向外移动 `pbsteps` 步（默认 `1` 步）。
- **长按 `≥ 200 ms`**：连续平滑进 / 退，松手即停。
- **上位机运动中按任意键**：立即急停。
- **双键同时长按 `≥ 2 s`**：当前位置与输出轴角度清零。
- **`HPSW` 限位开关**：向内触发时立即急停并禁止继续向内移动，屏幕顶部显示 `LIM!`。

### 2. OLED 状态屏（选装）
- **顶部栏**：运行状态（`IDLE` / `IN` / `OUT` / `BKL` / `WAIT` / `MAN<` / `MAN>` / `LIM!`）、串口状态（`--` / `RAW` / `OK`）、实时温度（未接探头显示 `NoTmp`）。
- **左侧栏**：`P:` 当前位置、`T:` 目标位置、细分/速度/线圈使能（如 `1/4 F ON`）、`R:` 最新指令、`A:` 最新非轮询动作指令。
- **右侧栏**：按电机整步数 × 减速比 × 细分换算的输出轴角度表盘。

### 3. 串口自测指令（`9600 bps`，无回车换行）
- **myFP2**：`:02#` → `EOK#`；`:00#` → `P<步数>#`；`:056000#` → 移动到 6000；`:27#` → 急停
- **OnFocus**：`:IP#` → `On-Focus#`；`:GP#` → `<步数>#`；`:MA6000#` → 移动到 6000；`:MH#` → 急停
- **MoonLite**：`:GV#` → `10#`；`:GP#` → `<4位十六进制>#`；`:SN1770#:FG#` → 移动到 6000；`:FQ#` → 急停

---

## 五、自行编译与快捷配置

安装 [PlatformIO](https://platformio.org/) 后，先在 [include/user_config.h](include/user_config.h) 顶部设置 **`USER_PROTOCOL`** 选择要生成的单一协议：

```cpp
#define USER_PROTOCOL PROTOCOL_ID_MFP2      // 生成 myFP2 固件
// #define USER_PROTOCOL PROTOCOL_ID_ONFOCUS   // 生成 OnFocus 固件
// #define USER_PROTOCOL PROTOCOL_ID_MOONLITE  // 生成 MoonLite 固件
```

然后在 VSCode 中直接点击 PlatformIO 的 **Build / Upload**，或在项目根目录执行：

```bash
pio run
```

工程仅包含单一编译环境 `esp32-c3-devkitm-1`，只会编译/烧录当前选中的那一个协议固件，并在 `release/` 下自动生成对应的单文件合并镜像：
- `ESPEAF_ESP32C3_myFP2_merged.bin`
- `ESPEAF_ESP32C3_OnFocus_merged.bin`
- `ESPEAF_ESP32C3_MoonLite_merged.bin`

常用参数全部在 [include/user_config.h](include/user_config.h) 中修改：
- `USER_INVERT_MOTOR_DIR`：硬件反向（烧录即生效，不受 NVS / 上位机反向指令覆盖）。
- `USER_DEFAULT_STEP_MODE` / `USER_DEFAULT_STEP_DELAY_US` / `USER_DEFAULT_MAX_STEP`：默认细分、速度、最大行程。修改默认参数后，将 **`USER_CONFIG_REVISION` 加 1** 再烧录即可覆盖旧 NVS 存档。
- `USER_OLED_ENABLED` / `USER_DS18B20_ENABLED`：设为 `false` 可在编译期彻底裁剪对应外设代码。
- `USER_OLED_ROTATE_180` / `USER_SWAP_BUTTONS`：一键旋转屏幕 180° 或互换按键方向。
- `USER_CPU_FREQ_MHZ` / `USER_IDLE_SLEEP_MS` / `USER_OLED_CONTRAST` / `USER_OLED_AUTO_OFF_SEC` / `USER_TEMP_OFFSET_C`：稳定优先的降功耗设置（默认 `80 MHz` + 空闲 `5 ms` WFI 休眠 + OLED 降亮 & 60 秒自动息屏，按按键或收到移动指令即唤醒）与可选软件温度偏置校准。

---

## 六、开源协议与说明

- 本项目硬件与 ESP32-C3 固件源码均为从零独立设计编写，采用 **GPL-3.0** 协议开源（见 [LICENSE](LICENSE)）。
- 为实现与现有天文软件和天文盒子的互操作性，串口通信层独立实现了对 **myFocuserPro2**、**OnFocus** 与 **MoonLite** 公开协议指令格式的兼容。
- 第三方依赖库：`Adafruit SSD1306`（BSD）、`Adafruit GFX Library`（BSD）、`OneWire`（Permissive）、`DallasTemperature`（LGPL-2.1）。
