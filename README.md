# FingerCounter · CH32V307 手指计数

对着电脑摄像头伸出一到五根手指，开发板数出手指，并在七针 OLED 上显示数字。电脑窗口同步显示数字，并用绿圈标出板卡识别到的指尖。

> 已烧录的板卡从[接线](#2-接线)开始。第一次从 GitHub 下载，从[装环境](#3-下载代码与安装环境)开始。如果要写入一块新板，再看[编译和烧录](#5-编译和烧录固件)。

## 1. 先认识设备和数据流

| 设备 | 在项目中做什么 |
| --- | --- |
| 电脑内置摄像头或 USB 摄像头 | 拍摄手势。Windows 软件显示实时画面，截取中央区域，缩小并发送像素。外置摄像头同样接电脑。 |
| CH32V307V-EVT-R1 评估板 | 主控是 CH32V307VCT6，负责接收像素、识别手形、数指尖和驱动 OLED。芯片最高 144 MHz，本固件配置为 96 MHz。 |
| 板载 WCH-LinkE | 连接电脑与主控。烧录时用于调试和写 Flash，运行时把电脑 USB 转成主控 USART1。 |
| 七针 SPI OLED | 显示已经稳定的数字 1–5。屏幕通过 PA4–PA8 接收主控发出的显示数据。 |

~~~text
摄像头 → Windows 软件取图、裁剪 → USB → WCH-LinkE → USART1 → CH32V307
                                                               ├→ SPI OLED 显示数字
                                                               └→ 串口返回指尖和数字 → Windows 软件
~~~

展品运行的是 **FingerCount4**。板卡在 64×64 的小图上用 C 做轮廓和指尖计数。比赛报告还记录了早期在板上运行预训练模型的实验，最终演示使用轮廓计数，下载本仓库即可学习当前实现。

## 2. 接线

### 2.1 找到电脑要接的 USB

在 CH32V307V-EVT-R1 上找丝印 **P9**。它位于板载 WCH-LinkE 一侧。用支持数据传输的 USB 线把 P9 接到电脑，将板上电源开关拨到 ON。**P6/P7 对应主控的 USB 接口，P2 是网口**，本项目使用 P9。

板内 USART1 使用 PA9（TX）和 PA10（RX）。WCH-LinkE 已负责这一路串口连接，按原板连接使用即可。板卡方向、接口位置和丝印可对照[入门教程的板卡图](教学/手指计数-零基础上手教程.pdf)。其他硬件版本以[沁恒评估板资料](https://www.wch.cn/downloads/CH32V307EVT_ZIP.html)为准。

### 2.2 断电接七针 OLED

先拔掉板卡 USB，按 OLED 和评估板的**丝印**逐根接线。看见相同的 PA 引脚名称再接，避免因板卡摆放方向不同而接反。

| 屏幕引脚 | 评估板引脚 | 为什么这样接 |
| --- | --- | --- |
| GND | GND | 屏幕与 MCU 使用同一电压基准。 |
| VCC | **3V3** | 本项目已验证的屏幕电源为 3.3 V。 |
| D0 | PA5 | 时钟线 SCLK，每个时钟让屏幕读入一位。 |
| D1 | PA7 | 数据线 MOSI，主控经此发送命令和像素。 |
| RES | PA6 | 复位线，屏幕初始化时用于复位控制器。 |
| DC | PA8 | 区分当前发送的是命令还是显示数据。 |
| CS | PA4 | 片选线，主控在传输时选中这块屏幕。 |

接好后再插 P9。驱动按 128×64 像素布局工作，当前选择 SSD1306 兼容配置。接不同的七针屏时，应先核对模块资料、引脚和驱动配置。

## 3. 下载代码与安装环境

下列命令均在**项目根目录**的 PowerShell 中执行。根目录里能看到本 README 和「源码」目录。在资源管理器打开该文件夹，在地址栏输入 `powershell` 并回车，也可打开对应位置的终端。

### 3.1 下载项目

在 GitHub 点 **Code → Download ZIP**，然后右键压缩包选择「全部解压」。也可用已安装的 [Git for Windows](https://git-scm.com/download/win) 克隆：

~~~powershell
git clone https://github.com/jiahaozheng406/finger-counter-ch32v307.git
cd finger-counter-ch32v307
~~~

如果已经拿到打包好的 Windows 程序，把 `手指识别.exe` 与 `程序依赖` 放在同一层后双击 exe，然后跳到[运行](#4-第一次运行)。GitHub 的 **Download ZIP** 下载的是源码，从源码可以直接运行或自行打包。

### 3.2 核对 Windows 驱动

1. 用 P9 接板并上电。在 Windows 开始菜单搜索「设备管理器」，打开「端口（COM 和 LPT）」。
2. 如果看到 `WCH-Link SERIAL (COMx)`，记录这个编号。旧电脑曾分配 `COM7`，新电脑以这一步显示的编号为准。
3. 如果拔插 P9 后没有新增串口设备，先换一根确定能传数据的线。识别到设备但缺串口驱动时，安装沁恒的 [CH343CDC.EXE](https://www.wch.cn/downloads/CH343CDC.EXE.html)，完成后拔插板卡再检查。
4. 烧录时还会用到调试设备 `WCH-LinkRV`。若调试设备显示黄色感叹号或 **Code 28**，安装 MounRiver 自带的 WCH-Link 驱动。安装后仍缺驱动时，在 MounRiver 安装目录下找 `LinkDrv\WCHLink\SETUP.EXE`。串口出现代表运行通信入口可用，WCH-LinkRV 正常代表调试设备可用。详见[沁恒 WCH-Link 使用说明](https://www.wch.cn/uploads/file/20250124/1737704462135866.pdf)。

### 3.3 安装 Python 并安装项目依赖

1. 在 [Python 官网 Windows 下载页](https://www.python.org/downloads/windows/) 找 **Python 3.13 的 64 位安装包**。打开安装包，保留 Python Launcher 选项，完成后重新打开 PowerShell。
2. 在项目根目录执行：

~~~powershell
py -3.13 --version
py -3.13 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r .\源码\requirements.txt
.\.venv\Scripts\python.exe -m serial.tools.list_ports
~~~

`.venv` 是给这个项目单独使用的 Python 环境。依赖表里 OpenCV 用于取图，PySide6 用于窗口，NumPy 用于整理像素，pySerial 用于通信，PyInstaller 用于打包。最后一条命令应列出实际串口。如果 `py` 无法执行，在新终端检查安装器提供的启动命令，或用安装好的 `python.exe` 的完整路径创建 `.venv`。

### 3.4 安装 MounRiver Studio（编译或烧录时）

1. 打开 [MounRiver Studio 官方下载页](https://www.mounriver.com/download/)，选择 **Windows → MRS V3.0.0 → 社区版**。本项目使用其中的 **WCH RISC-V GCC 12** 和 **WCH OpenOCD**。
2. 解压安装包并运行官方安装程序，选择自己电脑的安装目录，保留 WCH-Link 驱动安装。装完后，打开 MounRiver 的工程和编译功能即可做后续操作。
3. 如果要查原理图或做官方例程实验，下载和解压 [CH32V307EVT](https://www.wch.cn/downloads/CH32V307EVT_ZIP.html)。板卡说明与原理图在 `EVT/PUB`。本项目当前用到的外设源码已随项目放置，普通编译无需安装整个 EVT 示例包。

## 4. 第一次运行

1. 连接已烧录 `FingerCount4` 的板卡和 OLED。关掉占用串口的串口助手或其他手指计数窗口。
2. 双击已打包的 exe，或在项目根目录用源码启动：

~~~powershell
.\.venv\Scripts\python.exe .\源码\scripts\launch.py
~~~

3. 等左上角显示「已连接」，选「摄像头 0」，点「开始」。如果编号 0 没画面，可试 1 或 2，并检查 [Windows 相机权限](https://support.microsoft.com/en-us/windows/privacy/windows-camera-microphone-and-privacy)。
4. 把一只手完整放进中央绿框，手腕靠框边，脸与手分开。依次稳定伸出 1–5 根手指，观察窗口数字、绿圈和 OLED。移开手，确认结果清除。
5. 点击「暂停」可以停止摄像头并清屏。界面「⋯ → 重新连接板卡」可以重新握手。日志位置是程序目录下的 `数据/运行日志.log`。

| 看到的情况 | 下一步 |
| --- | --- |
| 设备管理器没有 WCH 串口 | 检查 P9、板卡电源、数据线和 CDC 驱动。 |
| 有 COM 但日志提示板卡未回应 | 关闭占用串口的程序，从「⋯」重新连接。仍超时时核对板上固件是否为 FingerCount4，再按下文判断是否需要刷写。 |
| 已连接，点击开始后无画面 | 检查摄像头编号、相机权限以及其他软件是否正在使用摄像头。 |
| 窗口能计数而 OLED 不显示 | 断电后复核 3V3、GND 和五根信号线，按丝印检查屏幕的 SPI 引脚。 |
| 数字偶尔跳变或五指漏识别 | 先让整只手进入框内，指间留空，拇指展开，手与脸或相近颜色物体保持间距。 |

## 5. 编译和烧录固件

### 5.1 找到本机工具路径

在 PowerShell 把第一行改成自己实际的 **MounRiver 安装目录**。可以用以下命令列出工具副本：

~~~powershell
$mrs = 'D:\Tools\MounRiver_Studio3'
Get-ChildItem -LiteralPath $mrs -Recurse -Filter riscv-wch-elf-gcc.exe
Get-ChildItem -LiteralPath $mrs -Recurse -Filter openocd.exe
~~~

从结果里选位于 **RISC-V Embedded GCC12** 的 `riscv-wch-elf-gcc.exe`，把父级 `bin` 目录记作 `$gccBin`。再选 MounRiver 自带的 WCH 版 `openocd.exe`，确认它同目录有 `wch-riscv.cfg`，把 **exe 完整路径**记作 `$openOcd`。

### 5.2 编译

按本机搜索结果设置路径，然后检查 GCC 版本并运行编译脚本。

~~~powershell
$gccBin = Join-Path $mrs 'resources\app\resources\win32\components\WCH\Toolchain\RISC-V Embedded GCC12\bin'
$openOcd = Join-Path $mrs 'resources\app\resources\win32\components\WCH\OpenOCD\OpenOCD\bin\openocd.exe'
& (Join-Path $gccBin 'riscv-wch-elf-gcc.exe') --version
powershell -NoProfile -ExecutionPolicy Bypass -File .\源码\build_firmware.ps1 -Toolchain $gccBin
Get-ChildItem .\源码\firmware\build\FingerCount.*
~~~

编译会产生 ELF、HEX、BIN 和 MAP，板上现有程序仍可继续运行。ELF 带链接地址和调试信息，是项目烧录脚本读取的文件。参考构建的 BIN 为 **17,048 B**。原实板内存分区为 **288 KiB Flash / 32 KiB SRAM**，脚本按该布局链接，替换板型或分区时先核对容量和链接脚本。

### 5.3 烧录与复验

使用一块已烧录的演示板时可跳过这一步。需要写板时，确认目标板和接线，关闭手指计数窗口、串口助手和其他调试会话，接好 P9 后执行：

~~~powershell
$image = (Resolve-Path -LiteralPath '.\源码\firmware\build\FingerCount.elf').Path
powershell -NoProfile -ExecutionPolicy Bypass -File .\源码\flash_firmware.ps1 -OpenOcd $openOcd -Image $image
~~~

脚本先备份原 Flash，再写入、校验和复位。看到脚本成功后，重新打开上位机，确认「已连接」，再做 1–5 和移手清屏检查。编译、烧录和实际运行是三项独立的验证。

### 5.4 生成独立 Windows 程序

已按第 3.3 步配置 `.venv` 后，关闭正在运行的窗口，再执行：

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\源码\build_app.ps1
~~~

成功后根目录会生成 `手指识别.exe` 和 `程序依赖`。两项一起拷贝到另一台 Windows x64 电脑即可。工具有其他安装位置时可以用 `-Python`、`-Toolchain`、`-OpenOcd` 指定本机路径。更多见[迁移说明](迁移说明.md)。

## 6. 从 C 语言理解程序

| 从哪读 | 重点看什么 |
| --- | --- |
| [`BSP/bsp.c`](源码/firmware/BSP/bsp.c) | USART1 接收中断把一个个字节放进环形缓冲，主循环随时读取。结合数组和读写下标理解队列。 |
| [`Gesture/count_oled.c`](源码/firmware/Gesture/count_oled.c) | `main` 初始化后循环读字节。完整数据包到齐后检查 CRC，展开像素、调用计数、判断何时更新显示。 |
| [`Gesture/finger_count.c`](源码/firmware/Gesture/finger_count.c) | 从 64×64 图像分离手部区域，寻找掌心和向外突出的指尖，返回数量及坐标。 |
| [`Display/oled_spi.c`](源码/firmware/Display/oled_spi.c) | 用 GPIO 逐位输出 SPI，数组里的数字字模放大后写成 OLED 像素。 |
| [`counter_window.py`](源码/scripts/counter_window.py) 与 [`digit_link.py`](源码/scripts/digit_link.py) | 上位机把 64×64 图像转成 RGB565，一帧 8192 字节，以 460800 baud、8N1 发给板卡。相机预览持续刷新，板端应答再更新数字和绿圈。 |

第一次出现数字需要两帧一致，切换数字需要连续三帧。可以先在 `count_oled.c` 里找到 `stabilize`，用「伸出 3 根 → 短暂看成 4 根 → 回到 3 根」逐步推演变量变化，理解程序怎样减少误跳。

<details>
<summary>扩展练习：用官方片内温度例程学习 ADC</summary>

这块 MCU 还有片内温度采样、ADC 等功能。FingerCounter 只用摄像头、主控和 OLED 完成手势流程，温度例程是另一项独立练习。续用演示板前先准备好第 5 节的恢复步骤，或在另一块同款板上做练习。

1. 解压官方 EVT 包，在 MounRiver 左侧点 **Open MounRiver Project**，打开 `EVT\EXAM\ADC\Internal_Temperature\Internal_Temperature.wvproj`。
2. 点 **Build** 验证工具链。如果决定把温度程序写到板上，再点 **Download**，它会覆盖当前板上程序。
3. 将下面的 `COMx` 换成设备管理器显示的号码，用 **115200、8N1、无流控** 读串口：

~~~powershell
.\.venv\Scripts\python.exe -m serial.tools.miniterm COMx 115200
~~~

4. `ADC-Val` 和 `mv-T` 持续更新是这个练习的实机通过标准。此前环境配置中已验证该官方例程可以编译。做完后退出串口工具，按第 5 节恢复 FingerCount4。

</details>

## 7. 教程与报告

| 材料 | 用途 |
| --- | --- |
| [零基础上手教程 PDF](教学/手指计数-零基础上手教程.pdf) | 跟着窗口、板卡和 C 代码图解一步一步操作。 |
| [创意赛技术报告 PDF](技术报告/手指计数-创意赛技术报告.pdf) | 查看系统设计、接口图、模型部署实验和演示验证。 |
| [技术汇报 Beamer PDF](技术报告/手指计数-Beamer技术汇报.pdf) | 用于项目讲解和答辩。 |

PDF 对应的 LaTeX 源文件与配图分别放在「教学」和「技术报告」。编辑后从各自目录用 XeLaTeX 编译，保留 `figs/` 结构。

板级资料和厂商源码见 [WCH CH32V307](https://github.com/openwch/ch32v307)。仓库内保留厂商源码原有声明。
