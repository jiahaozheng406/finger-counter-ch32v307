# FingerCounter · CH32V307 手指计数

伸出一只手，比划 1–5。Windows 程序取摄像头画面、裁剪并传输像素，CH32V307 在板端提取手部轮廓、定位指尖并计数。结果显示在电脑窗口和七针 SPI OLED 上。

## 硬件

- CH32V307V-EVT-R1 开发板，通过 WCH-LinkE USB 串口与电脑通信。
- Windows 电脑的内置或外置 USB 摄像头。
- 七针 SPI OLED，按下表连接。

| OLED | GND | VCC | D0 | D1 | RES | DC | CS |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 开发板 | GND | 3V3 | PA5 | PA7 | PA6 | PA8 | PA4 |

## 运行

已经烧录 `FingerCount4` 的板卡可直接使用。如果手头已有 Windows 程序，把 `手指识别.exe` 和 `程序依赖` 放在同一目录后双击 exe。等界面显示「已连接」，选择摄像头、点「开始」，把单手放在画面中央绿框。

从源码运行时，先安装 [Python 3.10 64 位](https://www.python.org/downloads/release/python-31011/)，再在仓库根目录打开 PowerShell：

```powershell
py -3.10 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r .\源码\requirements.txt
.\.venv\Scripts\python.exe .\源码\scripts\launch.py
```

Windows 没识别出 WCH 串口时，见[沁恒 CDC 串口驱动](https://www.wch.cn/downloads/CH343CDC.EXE.html)。如果串口已出现但程序提示未连接，可以在「⋯」菜单重新连接，并查看 `数据/运行日志.log`。

## 编译与代码入口

- `源码/scripts/launch.py` 启动软件，`counter_window.py` 负责取画面、界面绘制，`board_worker.py` 和 `digit_link.py` 负责串口协议。
- `源码/firmware/Gesture/count_oled.c` 是固件入口，`finger_count.c` 实现轮廓与指尖计数，`Display/oled_spi.c` 控制屏幕。
- 使用 [MounRiver Studio](https://www.mounriver.com/download/) 的 WCH RISC-V GCC 12 和 WCH OpenOCD。编译脚本接受 `-Toolchain`，烧录脚本接受 `-OpenOcd`。命令和新电脑适配步骤见[迁移说明](迁移说明.md)。
- 工程使用 [WCH CH32V307 官方 SDK](https://github.com/openwch/ch32v307) 的相关源码，随文件保留厂商声明。

Windows 程序及运行库可通过 `源码/build_app.ps1` 重新生成。Git 版本记录当前源代码和运行说明。
