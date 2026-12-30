# README.md

### Notice

support motor: GO-M8010-6 motor

not support motor: A1 motor、 B1 motor (Check A1B1 branch for support)

gcc >= 5.4.0 (for libUnitreeMotorSDK_M80106_Linux64.so)

gcc >= 8.3.0 (for libUnitreeMotorSDK_M80106_Arm64.so) 

run gcc -v  command to check your gcc version

### Build
```bash
mkdir build
cd build
cmake ..
make
```

### Run
Run examples with 'sudo',e.g.
```bash
sudo ./motorctrl
```

### Motor simulator (fake_motor)
`motor_tools/fake_motor/` is a fake GO-M8010-6 motor simulator that binds to a serial
device (e.g. `/dev/ttyUSB0`), so the computer can act as a motor on the RS-485 bus.
It supports `changeid`, `swboot`, `swmotor`, `cancelboot` and the 17-byte control/feedback
protocol (firmware upgrade `unisp` is not emulated).

```bash
cd motor_tools/fake_motor
cmake -S . -B build
cmake --build build
sudo ./build/fake_motor /dev/ttyUSB0 --id 0 --baud 4000000
```

Docs:
- Usage and behavior: [fake_motor README](motor_tools/fake_motor/README.md) (English), [fake_motor README 中文](motor_tools/fake_motor/README_zh.md)
- Serial protocol notes: [protocol_zh.md](motor_tools/protocol_zh.md) (中文)
- Chinese version of this README: [README_zh.md](README_zh.md)