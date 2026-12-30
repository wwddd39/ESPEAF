#pragma once

// ============================================================================
// ESPEAF 用户快捷配置文件
// 修改本文件中的宏后重新编译烧录即可生效。
// 每次编译/上传仅生成并烧录 USER_PROTOCOL 指定的单一协议固件，
// 合并后的单文件烧录镜像自动输出到 release/ 目录。
// ============================================================================

// ----------------------------------------------------------------------------
// 0. 通信协议选择（三选一）
// ----------------------------------------------------------------------------
#define PROTOCOL_ID_MFP2     1  // myFocuserPro2（推荐，功能最全，上限 400000 步）
#define PROTOCOL_ID_ONFOCUS  2  // OnFocus（INDI indi_onfocus_focus，上限 400000 步）
#define PROTOCOL_ID_MOONLITE 3  // MoonLite（通用协议，16 位上限 65535 步）

#define USER_PROTOCOL PROTOCOL_ID_MFP2

// ----------------------------------------------------------------------------
// 1. 电机方向与机械参数
// ----------------------------------------------------------------------------
// 默认反向开关（硬件驱动层直接翻转，立即生效，不受 NVS 或上位机反向指令覆盖）
// true  = 翻转电机物理转向（换不同盒子/电脑无需每次在软件里勾反向）
// false = 保持默认物理转向
#define USER_INVERT_MOTOR_DIR true

// 步进电机与减速机参数
#define USER_MOTOR_FULL_STEPS 200  // 1.8° 步进电机每圈整步数
#define USER_GEARBOX_RATIO 19      // 行星减速机减速比 (19:1)

// ----------------------------------------------------------------------------
// 2. 默认运行参数
// 注意：
// - NVS 中已保存过参数时，如果修改了本节的默认值并希望烧录后立即覆盖旧 NVS，
//   请把 USER_CONFIG_REVISION 数值加 1 后再编译烧录。
// - MoonLite 标准协议位置上限为 65535 步（16 位十六进制）。如果使用长行程调焦座
//   并计划烧录 MoonLite 固件，建议将 USER_DEFAULT_STEP_MODE 改为 2（7600 步/圈）。
// ----------------------------------------------------------------------------
#define USER_CONFIG_REVISION 1           // 参数版本号（当前对应 VALID_DATA_FLAG = 101）
#define USER_DEFAULT_STEP_MODE 4         // 默认细分：A4988 支持 1 / 2 / 4 / 8 / 16
#define USER_DEFAULT_STEP_DELAY_US 2500  // 基础步间延时 (us)，范围 800..12000，越小越快
#define USER_DEFAULT_MOTOR_SPEED 2       // 默认速度挡位：0=SLOW, 1=MED, 2=FAST
#define USER_DEFAULT_MAX_STEP 50000L     // 默认最大行程步数（MoonLite 自动限制为 <= 65535）
#define USER_DEFAULT_POSITION 25000L     // 首次初始化默认当前位置
#define USER_DEFAULT_STEP_SIZE_UM 1.0    // 默认步距 (微米)
#define USER_DEFAULT_COIL_POWER 0        // 0=静止自动断电防发热，1=保持线圈通电锁定
#define USER_RAMP_STEPS 32               // 软启停加减速步数（设为 0 可关闭加减速）

// ----------------------------------------------------------------------------
// 3. 按键与交互参数
// ----------------------------------------------------------------------------
#define USER_BTN_SHORT_PRESS_STEPS 1 // 短按单次移动步数 (1..255)
#define USER_BTN_HOLD_MS 200         // 长按进入连续移动的判定时间 (ms)
#define USER_BTN_ZERO_HOLD_MS 2000   // 双键同时长按清零的判定时间 (ms)
#define USER_SWAP_BUTTONS false      // true = 互换 SW1 与 SW2 的进/出方向功能

// ----------------------------------------------------------------------------
// 4. 可选外设（OLED 屏幕 & DS18B20 温度探头）
// 说明：即使设为 true，启动时也会自动探测外设是否存在；未焊接/未连接时
// 不会卡死，也不影响电机、按键和串口协议的正常工作。
// 设为 false 可在编译期彻底裁剪掉对应外设驱动代码。
// ----------------------------------------------------------------------------
#define USER_OLED_ENABLED true       // 是否启用 OLED 屏幕支持
#define USER_OLED_ROTATE_180 false   // true = 屏幕旋转 180°（方便外壳倒装）
#define USER_OLED_ADDRESS 0x3C       // OLED I2C 地址
#define USER_OLED_REFRESH_MS 150     // OLED 刷新周期 (ms)

#define USER_DS18B20_ENABLED true    // 是否启用 DS18B20 温度探头支持
#define USER_TEMP_UNIT_CELSIUS true  // true = 屏幕显示摄氏度(C)，false = 华氏度(F)
#define USER_TEMP_OFFSET_C 0.0f      // DS18B20 温度偏置校准 (°C)，例如偏高 1.5°C 可填 -1.5f

// ----------------------------------------------------------------------------
// 4.5 低功耗与降温设置（以稳定性优先）
// ----------------------------------------------------------------------------
// CPU 主频：仅建议 80 或 160 MHz。ESP32-C3 降到 80 MHz 仍保留 PLL 与 80 MHz APB，
// 原生 USB 串口与 100 us 步进硬件定时器完全不受影响（切勿降至 40 MHz 及以下）。
#define USER_CPU_FREQ_MHZ 80
// 空闲时 loop() 休眠毫秒数，让 CPU 进入 WFI 降低动态发热（设为 0 可关闭）
#define USER_IDLE_SLEEP_MS 5
// OLED 亮度对比度 (0x00..0xFF)，默认降低亮度以减少 3.3V LDO 发热及夜间漏光
#define USER_OLED_CONTRAST 0x28
// OLED 空闲自动息屏时间 (秒)，0 为常亮；按按键或收到移动/设置指令立即唤醒
#define USER_OLED_AUTO_OFF_SEC 60

// ----------------------------------------------------------------------------
// 5. 硬件引脚定义（ESP32-C3 SuperMini，与当前 PCB 原理图一致）
// ----------------------------------------------------------------------------
#define USER_PIN_I2C_SDA 8
#define USER_PIN_I2C_SCL 9

#define USER_PIN_A4988_STEP 4
#define USER_PIN_A4988_DIR 5
#define USER_PIN_A4988_EN 6
#define USER_PIN_A4988_MS1 7
#define USER_PIN_A4988_MS2 10
#define USER_PIN_A4988_MS3 21

#define USER_PIN_DS18B20_DQ 2

#define USER_PIN_BTN_IN 1
#define USER_PIN_BTN_OUT 3
#define USER_PIN_HPSW 20
