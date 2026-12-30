/**
 * @file main.cpp
 * @brief Fake Unitree motor simulator bound to a real serial device
 *
 * Emulates one GO-M8010-6 motor on the RS-485 bus for the Unitree MotorToolbox:
 *   - changeid / cmd 0x01: modify motor ID
 *   - swboot   / cmd 0x00: switch to bootloader and report the ID
 *   - swmotor  / cmd 0x04, 0x03: switch to bootloader, then boot firmware
 *   - cancelboot / 0x18181818 stream: keep the motor in bootloader
 *   - 17-byte GO-M8010-6 control frame -> 16-byte feedback frame in motor mode
 * Firmware upgrade (unisp) is not emulated.
 */

#include "src/fake_motor.h"
#include "src/log.h"
#include "src/motor_frame.h"
#include "src/serial_port.h"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <getopt.h>

namespace
{

// Default serial baud rate used by Unitree motors and toolbox
constexpr int kDefaultBaudRate = 4000000;

// Set by signal handler to stop the main loop gracefully
volatile sig_atomic_t g_stop = 0;

/**
 * @brief Signal handler, requests the main loop to stop
 * @param sig received signal number
 */
void HandleSignal(int sig)
{
  (void)sig;
  g_stop = 1;
}

/**
 * @brief Print command line usage
 * @param program program name from argv[0]
 */
void PrintUsage(const char *program)
{
  std::printf("Fake Unitree motor simulator over a serial device.\n"
              "usage: %s <tty device> [--id N] [--baud RATE]\n"
              "  <tty device>   serial device to bind, e.g. /dev/ttyUSB0\n"
              "  -i, --id N     initial motor ID, 0-%d (default 0)\n"
              "  -b, --baud R   serial baud rate (default %d)\n"
              "  -h, --help     show this help\n",
              program, fake_motor::motor_frame::kMaxMotorId, kDefaultBaudRate);
}

}  // namespace

/**
 * @brief Program entry, parse arguments and run the emulation loop
 * @param argc argument count
 * @param argv argument array
 * @return 0 on normal exit, non-zero on error
 */
int main(int argc, char **argv)
{
  int motor_id = 0;
  int baudrate = kDefaultBaudRate;

  static const struct option long_options[] = {
    {"id", required_argument, nullptr, 'i'},
    {"baud", required_argument, nullptr, 'b'},
    {"help", no_argument, nullptr, 'h'},
    {nullptr, 0, nullptr, 0}
  };

  int opt = 0;
  while ((opt = ::getopt_long(argc, argv, "i:b:h", long_options, nullptr)) != -1)
  {
    switch (opt)
    {
      case 'i':
        motor_id = (int)std::strtol(optarg, nullptr, 10);
        break;
      case 'b':
        baudrate = (int)std::strtol(optarg, nullptr, 10);
        break;
      case 'h':
        PrintUsage(argv[0]);
        return 0;
      default:
        PrintUsage(argv[0]);
        return 1;
    }
  }

  if (optind >= argc)
  {
    PrintUsage(argv[0]);
    return 1;
  }
  if (motor_id < 0 || motor_id > fake_motor::motor_frame::kMaxMotorId)
  {
    fake_motor::Log("motor id must be in the range 0-%u",
                    fake_motor::motor_frame::kMaxMotorId);
    return 1;
  }

  const char *device = argv[optind];
  fake_motor::SerialPort serial;
  if (!serial.Open(device, baudrate))
  {
    return 1;
  }

  std::signal(SIGINT, HandleSignal);
  std::signal(SIGTERM, HandleSignal);

  fake_motor::FakeMotor motor((uint8_t)motor_id);
  fake_motor::Log("simulating motor id %d on %s at %d baud", motor_id, device, baudrate);

  uint8_t buffer[256];
  while (g_stop == 0)
  {
    int n = serial.Read(buffer, sizeof(buffer), 100);
    if (n < 0)
    {
      fake_motor::Log("serial read failed: %s", std::strerror(errno));
      break;
    }
    if (n == 0)
    {
      continue;
    }
    motor.OnReceive(serial, buffer, (size_t)n);
  }

  serial.Close();
  fake_motor::Log("stopped");
  return 0;
}
