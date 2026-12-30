# fake_motor

伪电机模拟器：绑定到一个真实串口设备（如 `/dev/ttyUSB0`），让电脑在 RS-485 总线上扮演一台电机。

模拟一台 GO-M8010-6 电机，支持 MotorToolbox 工具 `changeid`、`swboot`、`swmotor`、`cancelboot`
的交互，以及 17 字节 GO-M8010-6 控制/反馈协议。不模拟固件升级（`unisp`）。

## 构建

```bash
cd motor_tools/fake_motor
cmake -S . -B build
cmake --build build
```

## 用法

```bash
sudo ./build/fake_motor <串口设备> [--id N] [--baud RATE]
```

| 参数 | 说明 |
| ---- | ---- |
| `<串口设备>` | 绑定的串口设备，如 `/dev/ttyUSB0` 或 `/dev/ttyACM0` |
| `-i, --id N` | 初始电机 ID，范围 0-14（默认 `0`） |
| `-b, --baud R` | 串口波特率，单位 bit/s（默认 `4000000`） |
| `-h, --help` | 显示帮助 |

示例：

```bash
# 在 /dev/ttyUSB0 上模拟 ID 0 的电机，4 Mbaud
sudo ./build/fake_motor /dev/ttyUSB0 --id 0

# 在 /dev/ttyACM0 上模拟 ID 3 的电机
sudo ./build/fake_motor /dev/ttyACM0 --id 3
```

RX/TX 帧的十六进制日志输出到 stderr，按 Ctrl+C 正常退出。
只有串口设备权限不足时才需要 root，否则 `sudo chmod 777 /dev/ttyUSB0` 即可。

注意：伪电机的 ID 是有状态的。一次成功的 `changeid 0 2` 之后，伪电机的 ID 变为 2，
下一条命令必须用 2 作为当前 ID（如 `changeid ... 2 0`），或者用 `--id 0` 重启伪电机。

## 串口配置

raw 8N1、无流控，波特率由 `--baud` 指定（默认 4000000，与 Unitree 电机和 MotorToolbox 一致）。

## 模块结构

| 文件 | 职责 |
| ---- | ---- |
| `main.cpp` | 命令行解析、信号处理、收发主循环 |
| `src/serial_port.h/.cpp` | 打开/配置 tty 设备以及读写封装 |
| `src/motor_frame.h/.cpp` | 17 字节控制帧 / 16 字节反馈帧以及 CRC16 |
| `src/btcmd_frame.h/.cpp` | 4 字节 MotorToolbox btcmd 帧（`FB cmd data BB`） |
| `src/fake_motor.h/.cpp` | 流解析、电机状态机和命令处理 |
| `src/log.h` | 日志工具 |

## 行为

模拟器维护一个内部电机 ID（初始为 `--id`）和一个工作状态（`motor` 或 `bootloader`）。
收到的字节按流解析，未知字节被丢弃并在帧头处重新同步。软件按首字节区分帧类型：
`0xFE` 开头为 17 字节控制帧，`0xFB` 开头为 4 字节 btcmd 帧，`0x18` 开头为
`cancelboot` 的 4 字节 `0x18181818` 连续流。

### 1. 17 字节控制帧（GO-M8010-6 协议）

```
FE EE mode comd[12] CRC16(2, 小端)
```

- `mode` 字节：bit0-3 电机 ID，bit4-6 工作模式（0-3）。
- CRC16：CRC-CCITT（反射型，多项式 0x8408，初值 0），覆盖前 15 字节。
- 在 `motor` 状态下，CRC 正确、发往本机 ID、模式 0-3 的帧会回复 16 字节反馈帧
  `FE EE mode fbk[11] CRC16(2)`（扭矩/速度/位置为 0，温度 25，无错误）。
  广播 ID 15（包括 `changeid` 和 `swboot` 发出的探测帧）以及其它 ID 不回复；CRC 错误的帧丢弃。
- 在 `bootloader` 状态下不响应控制帧。

### 2. 4 字节 btcmd 帧（`FB cmd data BB`）

| cmd | 发送者 | 含义 | 伪电机行为 |
| ---- | ---- | ---- | ---- |
| `00` | `swboot` | 进入 bootloader 并列出电机 | 切到 `bootloader`，回复 1 字节 = 电机 ID |
| `01` | `changeid` | 改 ID，`data = target_id << 4 \| source_id` | 若 `source_id == ID` 且 `target_id <= 14`：改 ID，回复 `FB 01 (source_id << 4 \| target_id) BB` |
| `03` | `swmotor` | 启动固件，`data = 电机 ID` | 若 `data == ID`：切到 `motor`，回复 `FB 03 (status << 4 \| ID) BB`，status 为 0（成功） |
| `04` | `swmotor` | 进入 bootloader，`data = 电机 ID` | 若 `data == ID`：切到 `bootloader`，回复 `FB 04 (ID) BB`（swmotor 会丢弃该回复） |

在 `motor` 和 `bootloader` 两种状态下都有效。发往其它电机的帧以及不支持的命令
（如固件升级命令）会被静默忽略。

### 3. `cancelboot` 连续流（`18 18 18 18`）

`cancelboot` 每 2 ms 连续发送 `18 18 18 18`。伪电机收到第一组流后切到 `bootloader`
状态并只打印一次日志，不回复任何内容。

### 4. 工具交互流程

- `changeid /dev/ttyUSB0 0 2`：先发 17 字节探测帧，再发 `FB 01 20 BB`；
  伪电机回复 `FB 01 02 BB`，ID 变为 2。成功时 `changeid` 无输出，退出码 0。
- `swboot /dev/ttyUSB0`：先发探测帧，再发 `FB 00 00 BB`；每台电机回复 1 字节 ID，
  工具逐个打印 `N.Motor ID X`，直到连续 3 次读超时，最后打印 `Total N motors`。
- `swmotor /dev/ttyUSB0`：遍历 ID 0-14，每个 ID 依次发送 `FB 04 <id> BB` 和 `FB 03 <id> BB`
  （每条超时 100 ms）。匹配的 ID 会先切到 bootloader 再切回 motor 模式并返回 status 0，
  因此不打印任何错误。
- `cancelboot /dev/ttyUSB0`：让电机保持在 bootloader，一直运行直到 Ctrl+C。

## 限制

- 每个进程只模拟一台电机。
- 不模拟固件升级（`unisp`）和 bootloader 写 flash 命令。
- 反馈值为静态数据（不做动力学仿真）。
- `changeid` 会调用 `TIOCGSERIAL` ioctl，终端 pty（`/dev/pts/*`）不支持该 ioctl，
  因此用 `changeid` 做端到端测试需要真实的 USB 串口设备（`/dev/ttyUSB*`）。
