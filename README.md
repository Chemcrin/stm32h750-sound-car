# STM32H750 声源追踪小车

用 12 颗数字麦克风估计主导声音的水平方向，让四轮小车转向声源。前后各一颗 VL53L0X 负责测量障碍物距离，任一侧过近或读数失效时撤销驱动输出。

**台架测试版** · STM32H750VBT6 · 嵌入式 C · [MIT](LICENSE)

已通过 ARM 交叉编译和合成音频测试，尚未实车验证。当前支持短时追声、前后点动、减速与停车。前后探头看不到侧面，固件不执行自动绕行，也无法根据激光距离判断是否到达声源。

```mermaid
flowchart LR
    A[12 路 I²S 麦克风] --> B[6 路 SAI + DMA]
    B --> C[FFT 与宽带波束扫描]
    C --> D[方向与置信度]
    E[前后 VL53L0X] --> F[距离与有效性]
    D --> G[运动控制]
    F --> G
    H[串口命令] --> G
    G --> I[双 TB6612 与四个 TT 电机]
```

## 快速开始

### 无硬件运行测试

安装 GCC，在仓库根目录执行以下命令。Windows 可将生成文件命名为 `test.exe`。

```sh
gcc -Wall -Wextra -Werror -O2 test.c control.c -lm -o test
./test
```

默认圆阵参数下，测试覆盖 36 个合成方位、静音、缺失通道、左右转向判断及距离保护。终端打印 `PASS` 表示断言通过。测试未模拟实际麦克风接线、混响或电机噪声。

### 在 Windows 构建固件

使用 PowerShell、Arm GNU Toolchain（含 newlib-nano）、STM32H7 器件包及 CMSIS Core。以下示例采用已验证的 Keil STM32H7xx_DFP 2.7.0 和 ARM CMSIS 5.2.0 目录结构。按安装位置调整路径，第三方工具链及器件包需自行安装。

```powershell
$env:ARM_GCC_BIN = 'C:\ArmGNU\bin' # 已加入 PATH 时可省略
$env:STM32H7_DEVICE = 'C:\Keil_v5\ARM\PACK\Keil\STM32H7xx_DFP\2.7.0\Drivers\CMSIS\Device\ST\STM32H7xx'
$env:CMSIS_CORE = 'C:\Keil_v5\ARM\PACK\ARM\CMSIS\5.2.0\CMSIS\Include'
./build.ps1
```

构建生成 `car.hex`（Flash 起始地址 0x08000000）和带调试符号的 `car.elf`。仓库仅包含源码。首次运行请先核对 [board.h](board.h) 中的阵列半径、通道表和电机极性。

## 台架测试

### 1　上电前
先断电插板。确认测距模块含适配电路，SDA、SCL、EN 有合适的外部上拉，EN 可低电平复位。不要把裸芯片当成带电平转换的模块。前后排针按图为 1 电源、2 地、3 SDA、4 SCL、5 GPIO、6 EN。第 5 脚未使用。首次先断电机电源，之后架空四轮，准备随时断开马达电源。停止命令使 TB6612 待机，车会滑行。

| 信号 | MCU 引脚 |
|---|---|
|前 SDA/SCL/EN | PA10 / PA9 / PE12 |
|后 SDA/SCL/EN | PA12 / PA11 / PC1 |
|DAT1…6、WS、SCK | PE6 PE3 PD11 PA0 PD1 PD9、PE4、PE5 |
|前 A/B 方向、PWM、STBY | PB2 PE7 / PE8 PE9、PD12 PD13、PD14 |
|后 A/B 方向、PWM、STBY | PA7 PC4 / PC5 PB0、PC7 PC8、PC9 |
|USART1 TX/RX | PB6 / PB7 |

### 2　下载与观察
用 ST-Link 连接 SWDIO、SWCLK、GND、目标参考电压，板子正常供电。STM32CubeProgrammer 连接 SWD，在 Erasing & Programming 选择 car.hex，勾选校验，下载后复位。通过板载 CH340 串口打开 115200、8N1、无流控，ASCII 模式，关闭周期发送。上电默认静止，每 250 ms 一行。

|字段|检查方法|
|---|---|
|init|前后初始化标志，应为 11。失败检查供电、上拉、EN 及接线，断电重试。|
|F / B|前后毫米值。分别在 500、800 mm 放浅色平板，再单侧靠近。-1 总线异常，-2 超过 120 ms 无更新，-100 至 -115 为无效测距，负值一律禁止运动。空旷处无回波也可能锁车。|
|age / rms|最近一次音频帧距今毫秒数、12 路去直流均方根，顺序 DAT1 左右至 DAT6 左右。age 持续增长检查 WS 约 16.13 kHz、SCK 约 1.032 MHz、SAI 同步和 DMA。逐颗用近场小音量声源核对通道。|
|deg / Q / valid|车头 0°，向右为正，正后方 -180°。Q 是主峰与远离主峰的次峰相差百分比，valid=1 才使用。静止时分别在前、右、后、左约 1 m 播放宽带噪声或音乐。角度乱跳先排查通道对应。|
|LR|左右带符号 PWM 百分比，非实测速度。|

### 3　联动
先保证两边都有稳定有效读数且均 ≥400 mm，建议各放一块距探头 700 mm 的板。架空轮子，单次发小写字符。f 前进、b 后退各最多 400 ms，t 追声最多 1.5 s，x 停止。再次发送会重新计时。先确认四轮方向，再在架空时用纸板将前或后距离减到 300 mm 内，检查输出归零。两侧都验证后才在清空场地短测，留足滑行距离。无侧向保护，不在桌边试跑。

- 任何一侧 ≤300 mm 或无效即取消动作。重新启动需两侧均 ≥400 mm 并重发命令。直行方向距离 <550 mm 时从 24% 降至 16%。
- t 使用 256 点 FFT、约 315–5922 Hz 的频域延时求和、10° 扫描。连续三帧方向稳定后，±10° 内直行，否则原地转向。方向失效立即撤销输出，当前时间窗内可重新捕获。电机自噪声、混响及窄带音可能造成误判。无自动绕行、声源距离估算或到达判定。
- board.h 中 RADIUS_MM 暂用 54 mm，SLOTS 按数据线左右顺序填入每颗麦对应的顺时针序号 0…11，OFFSET_DEG 是 0 号相对车头向右角度。POLARITY 顺序为前 A、前 B、后 A、后 B，反转项改为 -1。若左右端子不同还要调整 motor.c。MIN_RMS 和停车距离需实测。

## 源码导航

| 文件 | 主要职责 |
|---|---|
| [main.c](main.c) | 系统启动、串口命令、任务调度与输出超时 |
| [audio.c](audio.c) | SAI 同步采集、DMA 双缓冲与左右声道拆分 |
| [control.c](control.c) | 频域延时求和、有效性判断、转向与停车 |
| [tof.c](tof.c) · [tuning.inc](tuning.inc) | 双路软件 I²C、传感器初始化和连续测距 |
| [motor.c](motor.c) | TB6612 方向、PWM 与待机控制 |
| [board.h](board.h) | 阵列、轮向与测距阈值 |
| [test.c](test.c) | 主机回归测试 |

## 许可与致谢

项目采用 [MIT 许可](LICENSE)。VL53L0X 初始化和调参表参考 [Adafruit CircuitPython VL53L0X 3.6.19](https://pypi.org/project/adafruit-circuitpython-vl53l0x/3.6.19/)，保留其 [MIT 许可和版权声明](LICENSE-VL53.txt)。
