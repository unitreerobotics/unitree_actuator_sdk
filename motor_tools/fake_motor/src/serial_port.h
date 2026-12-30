/**
 * @file serial_port.h
 * @brief Serial port wrapper for the fake motor simulator
 */

#ifndef FAKE_MOTOR_SERIAL_PORT_H
#define FAKE_MOTOR_SERIAL_PORT_H

#include <cstddef>
#include <cstdint>
#include <termios.h>

namespace fake_motor
{

/**
 * @brief Minimal serial port wrapper around a tty device
 */
class SerialPort
{
 public:
  /**
   * @brief Open and configure the tty device as 8N1 raw at the given baud rate
   * @param device tty device path, e.g. /dev/ttyUSB0
   * @param baudrate baud rate in bit/s
   * @return true on success
   */
  bool Open(const char *device, int baudrate);

  /**
   * @brief Read up to len bytes, waiting at most timeout_ms for the first byte
   * @param buffer destination buffer
   * @param len maximum number of bytes to read
   * @param timeout_ms poll timeout in milliseconds
   * @return number of bytes read, 0 on timeout, -1 on error
   */
  int Read(uint8_t *buffer, size_t len, int timeout_ms);

  /**
   * @brief Write all bytes to the serial port
   * @param data bytes to write
   * @param len number of bytes
   * @return true on success
   */
  bool Write(const uint8_t *data, size_t len);

  // Close the tty device if opened
  void Close();

 private:
  // File descriptor of the opened tty device, -1 when closed
  int fd_ = -1;
};

}  // namespace fake_motor

#endif  // FAKE_MOTOR_SERIAL_PORT_H
