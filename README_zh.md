# README.md

### 注意

支持的电机：GO-M8010-6 电机

不支持的电机：A1 电机、B1 电机（支持情况请查看 A1B1 分支）

gcc >= 5.4.0（用于 libUnitreeMotorSDK_M80106_Linux64.so）

gcc >= 8.3.0（用于 libUnitreeMotorSDK_M80106_Arm64.so）

运行 `gcc -v` 命令查看你的 gcc 版本

### 构建
```bash
mkdir build
cd build
cmake ..
make
```

### 运行
用 `sudo` 运行示例程序，例如
```bash
sudo ./motorctrl
```

### 电机模拟器（fake_motor）
`motor_tools/fake_motor/` 是一个伪 GO-M8010-6 电机模拟器，绑定到一个串口设备
（如 `/dev/ttyUSB0`），让电脑在 RS-485 总线上扮演一台电机。
它支持 `changeid`、`swboot`、`swmotor`、`cancelboot` 以及 17 字节控制/反馈协议
（不模拟固件升级 `unisp`）。

```bash
cd motor_tools/fake_motor
cmake -S . -B build
cmake --build build
sudo ./build/fake_motor /dev/ttyUSB0 --id 0 --baud 4000000
```

文档：
- 用法与行为：[fake_motor README](motor_tools/fake_motor/README.md)（英文）、[fake_motor README 中文](motor_tools/fake_motor/README_zh.md)
- 串口协议说明：[protocol_zh.md](motor_tools/protocol_zh.md)（中文）
- 本 README 英文版：[README.md](README.md)
