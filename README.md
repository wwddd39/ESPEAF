# ESPEAF — 低成本开源天文电调焦

这是一个开源的低成本电调焦项目，基于 **ESP32-C3 SuperMini + A4988 + 19:1 行星减速步进电机**，目前支持 **myFP2 (`myFocuserPro2`)**、**OnFocus**、**MoonLite** 三种协议。总体制作成本仅 **75–100 元**，理论扭矩 **2.4 Nm**，可以连接 **N.I.N.A.**、**天文盒子** 等大多数设备；**仅插 USB 即可供电工作**，且不运动时电机自动断电，**依然可以手动调焦**。

> 作为一个穷鬼学生，好不容易入了新主镜，一看电调焦都要几大百，遂自制一个。AI 时代搓个电调焦难度纯宝宝巴士，也就一句话的事情。
>
> 由于本人只有天虎 72ED，只画了对应的连接器，外壳也是随手画的，结构设计很简陋，各位佬请自行改装。



![OLED 运行状态](docs/images/oled_status.jpg)

![天虎 72ED 安装特写](docs/images/mounted_closeup.jpg)

![天虎 72ED 整镜安装效果](docs/images/mounted_telescope.jpg)

![自动对焦 V 曲线实测](docs/images/autofocus_vcurve.jpg)

---

## 仓库目录说明

| 路径 | 说明 |
| --- | --- |
| [`ESPEAF/`](ESPEAF/) | PlatformIO 固件源码工程（详细说明见 [`ESPEAF/README.md`](ESPEAF/README.md)） |
| [`ESPEAF/release/`](ESPEAF/release/) | 预编译单文件合并固件（`myFP2` / `OnFocus` / `MoonLite`，烧录地址统一填 `0x0`） |
| [`Gerber_PCB1_2026-12-22.zip`](Gerber_PCB1_2026-12-22.zip) | PCB 打样 Gerber 文件（可直接去嘉立创打样） |
| [`models/`](models/) | STEP 格式外壳与天虎 72ED 转接板模型（含 CNC 件与 3D 打印件） |
| [`物料.xlsx`](物料.xlsx) | 物料清单（BOM）、参考价格与购买链接 |
| [`制作说明.docx`](制作说明.docx) | 硬件焊接、电流限幅调节、装配与连接件说明（图文） |
| [`使用.docx`](使用.docx) | 天文盒子 / N.I.N.A. 连接与使用说明 |

---

## 快速开始（免编译直接烧录）

无需安装 VSCode 或 PlatformIO，直接使用浏览器烧录即可：

1. 用 **Chrome / Edge** 打开乐鑫官方网页烧录器：https://espressif.github.io/esptool-js/
2. 用 USB-C 数据线连接 ESP32-C3 SuperMini，点击 **Connect** 选择串口。
   - 若无法连接，请按住板子上的 **`BOOT`** 键不放 → 点按一下 **`RST`**（或重插 USB）→ 松开 **`BOOT`** 键再试。
3. 在 Flash Address 填写 **`0x0`**，选择 [`ESPEAF/release/`](ESPEAF/release/) 下对应协议的单文件固件：
   - **myFP2（推荐）**：`ESPEAF_ESP32C3_myFP2_merged.bin`
   - **OnFocus**：`ESPEAF_ESP32C3_OnFocus_merged.bin`
   - **MoonLite**：`ESPEAF_ESP32C3_MoonLite_merged.bin`
4. 点击 **Program**（Flash Mode 保持默认或选 `DIO`），烧录完成后**按一下 `RST` 或重新插拔一次 USB** 即可启动。

> **上位机驱动提示**：
> - **图谱天文盒子**等设备：直接选择 `myFocuserPro2`（推荐）或对应协议连接即可。
> - **N.I.N.A. / Windows**：若使用 `myFP2` 协议，请前往 [myFocuserPro2 官方 SourceForge 页面](https://sourceforge.net/projects/arduinoascomfocuserpro2diy/files/ASCOM%20DRIVERS/) 下载并安装最新的 ASCOM 驱动。

---

## 自行编译固件

如需修改默认协议、电机反向、细分、速度或裁剪外设，请打开 [`ESPEAF/include/user_config.h`](ESPEAF/include/user_config.h) 修改对应宏，然后用 **VSCode + PlatformIO** 打开 [`ESPEAF/`](ESPEAF/) 目录点击 **Build / Upload**（每次只编译并上传 `USER_PROTOCOL` 选中的单一协议固件，并自动在 `ESPEAF/release/` 下更新对应单文件镜像）。

详细的引脚接线表、按键功能、OLED 界面说明与串口测试指令请参阅 [`ESPEAF/README.md`](ESPEAF/README.md)。

---

## 开源协议与致谢

- 本项目硬件与 ESP32-C3 固件源码均为独立设计编写，采用 **GPL-3.0** 协议开源（见 [`LICENSE`](LICENSE)）。
- 固件串口通信层独立实现了对 `myFocuserPro2`、`OnFocus`、`MoonLite` 公开协议指令格式的兼容，以方便对接现有天文软件与天文盒子生态。
- 第三方依赖库：`Adafruit SSD1306`（BSD）、`Adafruit GFX Library`（BSD）、`OneWire`（Permissive）、`DallasTemperature`（LGPL-2.1）。
