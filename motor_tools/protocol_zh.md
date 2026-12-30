# Unitree MotorToolbox 与 GO-M8010-6 串口协议说明

本文档整理自对 `Unitree_MotorTools_v0.2.0_x86_64_Linux` 中 `changeid`、`swboot`、`swmotor`、
`cancelboot` 二进制的反汇编分析（二进制未 strip，包含 `Modify_btcmd_data`、`Extract_btcmd_data`、
`send_recv` 等符号），并结合仓库中的 `include/unitreeMotor/include/motor_msg.h`、
`include/crc/crc_ccitt.h`，以及 `motor_tools/fake_motor/` 伪电机实测验证。
`unisp`（固件升级）未分析。用于自行编写与该工具箱 / 电机通信的程序。

## 1. 串口参数

| 项目 | 值 |
| ---- | ---- |
| 波特率 | 4000000 (B4000000) |
| 数据位/校验/停止位 | 8N1，无校验，无流控 |
| 终端模式 | raw（关闭 ICANON/ECHO/ISIG/OPOST/IXON/IXOFF 等） |
| 打开方式 | `open(dev, O_RDWR \| O_NOCTTY)`，设置 `CLOCAL \| CREAD \| CS8` |
| 串口初始化 | 配置后 `tcflush(fd, TCIOFLUSH)` |
| 应答超时 | changeid/swboot 每条命令等待 1 s，swmotor 每条命令等待 100 ms |

补充：

- `changeid` 在打开串口后还会调用 `ioctl(fd, TIOCGSERIAL, ...)` / `TIOCSSERIAL`。
  pty（`/dev/pts/*`）不支持这两个 ioctl，因此 `changeid` 无法直接对接 pty，需要真实的 ttyUSB/ttyACM 设备。
- `changeid` 的参数检查：`[id]`（当前 ID）允许 0-15（15 表示广播），
  `[target_id]`（目标 ID）只允许 0-14。

## 2. 总线上出现的帧类型

MotorToolbox 在 RS-485 总线上混用以下格式，按首字节区分：

| 首字节 | 帧长 | 格式 | 来源 |
| ---- | ---- | ---- | ---- |
| `FE` | 17 / 16 | GO-M8010-6 控制帧 / 反馈帧 | 正常电机协议 |
| `FB` | 4 | btcmd 配置帧 `FB cmd data BB` | 工具箱配置类操作 |
| `18` | 4 | `18 18 18 18` 连续流 | cancelboot 专用 |

## 3. 17 字节控制帧（主机 -> 电机）

帧格式（`ControlData_t`，小端）：

```
FE EE mode comd[12] CRC16(2)
```

| 偏移 | 长度 | 字段 | 说明 |
| ---- | ---- | ---- | ---- |
| 0 | 2 | head | 固定 `FE EE` |
| 2 | 1 | mode | bit0-3: 电机 ID（0-14，15 为广播）；bit4-6: 工作模式 0-3；bit7: 保留 |
| 3 | 12 | comd | 期望数据，结构见下表 |
| 15 | 2 | CRC16 | CRC-CCITT，小端，覆盖前 15 字节 |

`comd` 12 字节（`RIS_Comd_t`）：

| 偏移 | 类型 | 字段 | 单位/定标 |
| ---- | ---- | ---- | ---- |
| 0 | int16 | tor_des | 期望扭矩，N.m，q8 |
| 2 | int16 | spd_des | 期望速度，rad/s，q8 |
| 4 | int32 | pos_des | 期望位置，rad，q15 |
| 8 | uint16 | k_pos | 位置刚度，0-1，q15 |
| 10 | uint16 | k_spd | 速度阻尼，0-1，q15 |

CRC16 算法：

- CRC-CCITT 反射型（CRC-16/X-25 数据位反射，poly `0x8408`），初值 0，不做最终取反；
- 等价于仓库 `crc_ccitt(0, data, 15)`（`include/crc/crc_ccitt.h`）；
- 计算结果按小端放在帧尾两个字节。

示例（`changeid` / `swboot` 使用的广播探测帧，17 字节）：

```
FE EE 7F 00 00 00 00 00 00 00 00 00 00 00 00 6F 9A
```

其中 mode 字节 `0x7F`（id=15 广播，status=7），comd 全 0，CRC16 = `0x9A6F`。
该帧有合法 CRC，收发双方都不要求回复（广播 ID 无返回）。

## 4. 16 字节反馈帧（电机 -> 主机）

帧格式（`MotorData_t`，小端）：

```
FE EE mode fbk[11] CRC16(2)
```

| 偏移 | 长度 | 字段 | 说明 |
| ---- | ---- | ---- | ---- |
| 0 | 2 | head | 固定 `FE EE` |
| 2 | 1 | mode | 回显 ID 与工作模式 |
| 3 | 11 | fbk | 反馈数据，结构见下表 |
| 14 | 2 | CRC16 | CRC-CCITT，小端，覆盖前 14 字节 |

`fbk` 11 字节（`RIS_Fbk_t`）：

| 偏移 | 类型 | 字段 | 单位/定标 |
| ---- | ---- | ---- | ---- |
| 0 | int16 | torque | 实际扭矩，N.m，q8 |
| 2 | int16 | speed | 实际速度，rad/s，q8 |
| 4 | int32 | pos | 实际位置，q15 |
| 8 | int8 | temp | 温度，℃，-50~127 |
| 9 | 2 字节位域 | MError:3 / force:12 / none:1 | 错误码 0 正常 1 过热 2 过流 3 过压 4 编码器故障；足端气压 12bit |

## 5. 4 字节 btcmd 配置帧

帧格式：

```
FB cmd data BB
```

| 偏移 | 长度 | 字段 | 说明 |
| ---- | ---- | ---- | ---- |
| 0 | 1 | head | 固定 `FB` |
| 1 | 1 | cmd | 命令字 |
| 2 | 1 | data | 命令数据（按 cmd 含义组装） |
| 3 | 1 | tail | 固定 `BB` |

反汇编中 `Modify_btcmd_data` 的 `data` 组装规则（结构体字段 `cmd[0..7]`）：

| cmd | data 组装方式 | 语义 | 使用者 |
| ---- | ---- | ---- | ---- |
| 0 | 固定 0 | 进入 bootloader 并上报 ID | swboot |
| 1 | `(cmd[1] << 4) \| cmd[0]` | 修改电机 ID：高半字节 = 目标 ID，低半字节 = 当前 ID | changeid |
| 3 | `cmd[0]` | 校验固件并启动进入电机模式，`cmd[0]` = 电机 ID | swmotor |
| 4 | `cmd[0]` | 进入 bootloader，`cmd[0]` = 电机 ID | swmotor |
| 6 | 2 字节：`cmd[7]`, `cmd[6]` | 升级/数据类命令 | unisp（未分析） |

### 5.1 修改 ID（cmd = 01，changeid）

主机发送：

```
FB 01 (target_id << 4 | source_id) BB
```

- `source_id`：当前 ID，电机只有在自己的 ID 等于它时才处理该命令并回复；
- `target_id`：新 ID，范围 0-14。

电机回复：

```
FB 01 (source_id << 4 | target_id) BB
```

即新 ID 在 data 字节的低半字节。`changeid` 对回复的校验（`Extract_btcmd_data` + main）：

1. 必须恰好收到 4 字节（1 s 超时内）；
2. `reply[1] == 0x01`；
3. `reply[3] == 0xBB`（或 `reply[0] == 0xFC` 的兼容分支，同样要求 `reply[1] == 0x01`）；
4. `reply[2] & 0x0F == target_id`。

满足则**不打印任何内容**，退出码 0。

### 5.2 进入 bootloader 并列出电机（cmd = 00，swboot）

主机广播 `FB 00 00 BB`（先发 17 字节探测帧，等 1 s，再发此帧）。

- 所有电机（无论当前处于电机模式还是 bootloader 模式）收到后进入 bootloader 模式；
- 每个电机**回复 1 字节 = 自己的电机 ID**（注意不是 4 字节帧）；
- `swboot` 以 1 字节为单位、1 s 超时循环读取：每读到 1 字节打印 `%d.Motor ID %d\n`
  （序号从 1 开始，ID 为该字节值）；连续 3 次超时后打印分隔线和 `Total %d motors` 退出。

### 5.3 进入/退出 bootloader 与启动固件（cmd = 04 / 03，swmotor）

`swmotor` 对 ID 0-14 逐个执行（每条命令超时 100 ms）：

1. 发送 `FB 04 <id> BB`：电机若 `data == 自己的 ID`，进入 bootloader 模式并回复
   `FB 04 <id> BB`（`swmotor` 丢弃此回复）；
2. 发送 `FB 03 <id> BB`：电机若 `data == 自己的 ID`，校验固件并启动进入电机模式，
   回复 `FB 03 (status << 4 | id) BB`。`swmotor` 解析回复（`Extract_btcmd_data`）后检查
   data 字节的高半字节 status：

| status | swmotor 输出 |
| ---- | ---- |
| `0xC` | `Motor %d firmware crc check error.` |
| `0xE` | `Motor %d did not find firmware.` |
| 其它 | 不输出（成功） |

回复不是 4 字节（超时/无回复）时直接跳过该 ID。全部 ID 扫描完约 3 s，结束无输出、退出码 0。

### 5.4 cancelboot 连续流

`cancelboot` 打开串口后**只写不读**：每 2 ms 写 4 字节 `18 18 18 18`，直到进程被杀掉。
作用是在电机上电/升级失败后阻止 bootloader 启动固件（把电机保持在 bootloader 模式），
无应答。使用时需按工具提示持续运行并给电机重新上电，直到 LED 快闪 3 次。

## 6. 各工具交互流程汇总

| 工具 | 发送序列 | 接收 | 成功表现 |
| ---- | ---- | ---- | ---- |
| changeid | 17B 探测帧 →（1 s 超时）→ `FB 01 (target<<4\|cur) BB` | 4 字节回复，按 5.1 校验 | 无输出，退出码 0 |
| swboot | 17B 探测帧 → sleep 1 s → `FB 00 00 BB` | 持续读 1 字节 ID，连续 3 次 1 s 超时结束 | 打印 `N.Motor ID X` 与 `Total N motors` |
| swmotor | 对 id=0..14：`FB 04 <id> BB` → `FB 03 <id> BB` | 只看 `FB 03` 的 4 字节回复 | 无输出（或打印固件错误），退出码 0 |
| cancelboot | 每 2 ms 写 `18 18 18 18`，无限循环 | 无 | 配合手动重新上电进入 bootloader |

错误信息与含义（changeid）：

| 输出 | 触发条件 |
| ---- | ---- |
| `[ERROR] Modify id %d to %d failure, No motor be found.` | 1 s 内没收到回复（总线上没有该 `source_id` 的电机），或收到的回复 ID 不等于 `target_id` |
| `[ERROR] Error message, don't connect multiple motors at the 485 cable.` | 收到的回复字节数不等于 4 |
| `[ERROR] Serial communication: epoll set error: %d` | epoll 注册失败 |
| `Ioctl error on getting serial configure...` | 设备不支持 `TIOCGSERIAL` 等 ioctl（如 pty） |
| `Motor id must be in the range 0-15.` | `[id]` 超出 0-15 |
| `Target motor id must be in the range 0-14.` | `[target_id]` 超出 0-14 范围或为 15 |

常见误区：**成功时 changeid 无任何输出**。改完 ID 后再用旧 ID 执行同样的命令会报
`No motor be found`，因为此时总线上已没有旧 ID 的电机（伪电机 ID 有状态，同理）。
重新改回需用新 ID：`./changeid /dev/ttyACM0 2 0`，或重启伪电机。

## 7. 实测结果

在 WCH USB Quad Serial（cdc_acm，`/dev/ttyACM0` 与 `/dev/ttyACM1` 485 对接）上，
`fake_motor /dev/ttyACM1 --id 0` 对接各工具：

- `changeid /dev/ttyACM0 0 2`：成功（无输出，退出码 0），ID 变为 2；
  `0→2` 与 `2→0` 交替循环 10 轮共 20 次全部成功；
- `swboot /dev/ttyACM0`：输出 `1.Motor ID 2`、`Total 1 motors`，退出码 0；
- `swmotor /dev/ttyACM0`：约 2.8 s 后静默退出，退出码 0；
- `cancelboot /dev/ttyACM0`：持续流被伪电机识别并保持 bootloader 状态，之后 `changeid` 仍可用；
- 反向复现：`fake_motor --id 2` 时执行 `changeid 0 2` 得到 `No motor be found`。

## 8. 参考实现

`motor_tools/fake_motor/` 是该协议（17 字节控制/反馈 + 4 字节 btcmd 的 cmd 00/01/03/04 +
cancelboot 流）的 C++17 参考实现，按模块拆分（串口、17 字节帧、btcmd 帧、状态机），
可作为编写主机侧或设备侧程序的对照。`unisp` 固件升级未实现。
