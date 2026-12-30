# fake_motor

A fake Unitree motor simulator that binds to a real serial device (e.g. `/dev/ttyUSB0`),
so the computer acts as a motor on the RS-485 bus.

It emulates one GO-M8010-6 motor and answers the MotorToolbox tools `changeid`, `swboot`,
`swmotor` and `cancelboot`, as well as the 17-byte GO-M8010-6 control/feedback protocol.
Firmware upgrade (`unisp`) is not emulated.

## Build

```bash
cd motor_tools/fake_motor
cmake -S . -B build
cmake --build build
```

## Usage

```bash
sudo ./build/fake_motor <tty device> [--id N] [--baud RATE]
```

| Argument | Description |
| ---- | ---- |
| `<tty device>` | Serial device to bind, e.g. `/dev/ttyUSB0` or `/dev/ttyACM0` |
| `-i, --id N` | Initial motor ID, in the range 0-14 (default `0`) |
| `-b, --baud R` | Serial baud rate in bit/s (default `4000000`) |
| `-h, --help` | Show help |

Examples:

```bash
# Simulate motor ID 0 on /dev/ttyUSB0 at 4 Mbaud
sudo ./build/fake_motor /dev/ttyUSB0 --id 0

# Simulate motor ID 3 on /dev/ttyACM0
sudo ./build/fake_motor /dev/ttyACM0 --id 3
```

The tool prints RX/TX frames in hex to stderr and stops cleanly on Ctrl+C.
Root is only needed if the tty device permissions require it; otherwise `sudo chmod 777 /dev/ttyUSB0` is enough.

Note: the simulated motor ID is stateful. After a successful `changeid 0 2`,
the simulator's ID is 2 and the next command has to use 2 as the current ID
(e.g. `changeid ... 2 0`), or restart the simulator with `--id 0`.

## Serial configuration

Opened as raw 8N1, no flow control, baud rate from `--baud` (default 4000000, same as the Unitree motors and the MotorToolbox).

## Module layout

| File | Responsibility |
| ---- | ---- |
| `main.cpp` | Command line parsing, signal handling and the receive loop |
| `src/serial_port.h/.cpp` | Open/configure the tty device and read/write helpers |
| `src/motor_frame.h/.cpp` | 17-byte control frame / 16-byte feedback frame and CRC16 |
| `src/btcmd_frame.h/.cpp` | 4-byte MotorToolbox btcmd frame (`FB cmd data BB`) |
| `src/fake_motor.h/.cpp` | Stream parser, motor state machine and command handling |
| `src/log.h` | Logging helpers |

## Behavior

The simulator keeps one internal motor ID (starts at `--id`) and a working state
(`motor` or `bootloader`). Incoming bytes are parsed as a stream; unknown bytes are
dropped and the parser resyncs on frame headers. Software distinguishes frames by the
first byte: `0xFE` starts a 17-byte control frame, `0xFB` starts a 4-byte btcmd frame,
`0x18` starts the 4-byte `0x18181818` stream of `cancelboot`.

### 1. 17-byte control frame (GO-M8010-6 protocol)

```
FE EE mode comd[12] CRC16(2, little endian)
```

- `mode` byte: bit0-3 motor ID, bit4-6 working mode (0-3).
- CRC16: CRC-CCITT (reflected, polynomial 0x8408, init 0) over the first 15 bytes.
- In `motor` state, a valid frame addressed to the simulated ID with mode 0-3 is answered
  with a 16-byte feedback frame `FE EE mode fbk[11] CRC16(2)` (torque/speed/position 0,
  temperature 25, error 0). Broadcast ID 15 (including the probe frame sent by `changeid`
  and `swboot`) and other IDs get no reply. Frames with bad CRC are dropped.
- In `bootloader` state control frames are ignored.

### 2. 4-byte btcmd frame (`FB cmd data BB`)

| cmd | Sender | Meaning | Fake motor behavior |
| ---- | ---- | ---- | ---- |
| `00` | `swboot` | Enter bootloader and list motors | Switch to `bootloader`, reply 1 byte = motor ID |
| `01` | `changeid` | Modify ID, `data = target_id << 4 \| source_id` | If `source_id == ID` and `target_id <= 14`: change ID, reply `FB 01 (source_id << 4 \| target_id) BB` |
| `03` | `swmotor` | Boot firmware, `data = motor ID` | If `data == ID`: switch to `motor`, reply `FB 03 (status << 4 \| ID) BB` with status 0 (ok) |
| `04` | `swmotor` | Enter bootloader, `data = motor ID` | If `data == ID`: switch to `bootloader`, reply `FB 04 (ID) BB` (reply is ignored by swmotor) |

Works in both `motor` and `bootloader` state. Frames addressed to another motor or with
an unsupported command (e.g. firmware upgrade commands) are silently ignored.

### 3. `cancelboot` stream (`18 18 18 18`)

`cancelboot` continuously writes `18 18 18 18` (every 2 ms). On the first received
stream the simulator switches to `bootloader` and logs once; nothing is replied.

### 4. Tool flows

- `changeid /dev/ttyUSB0 0 2`: sends the 17-byte probe, then `FB 01 20 BB`; replies
  `FB 01 02 BB`, ID becomes 2. On success `changeid` prints nothing and exits 0.
- `swboot /dev/ttyUSB0`: sends the probe, then `FB 00 00 BB`; every motor replies its ID
  as one byte, the tool prints `N.Motor ID X` until 3 consecutive read timeouts, then
  prints `Total N motors`.
- `swmotor /dev/ttyUSB0`: loops over IDs 0-14, sending `FB 04 <id> BB` then `FB 03 <id> BB`
  (100 ms timeout each). For the matching ID the simulator switches to bootloader and back
  to motor mode with status 0, so no error is printed.
- `cancelboot /dev/ttyUSB0`: keeps the motor in bootloader; run until Ctrl+C.

## Limitations

- Only one motor per process.
- Firmware upgrade (`unisp`) and bootloader flash commands are not emulated.
- Feedback values are static (no dynamics simulation).
- The device must support the `TIOCGSERIAL` ioctl that `changeid` uses, so a real
  USB-serial device (`/dev/ttyUSB*`) is required for end-to-end tests with `changeid`;
  a pty (`/dev/pts/*`) cannot be used with `changeid`.
