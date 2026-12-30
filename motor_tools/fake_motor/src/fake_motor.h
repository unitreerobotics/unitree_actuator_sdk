/**
 * @file fake_motor.h
 * @brief Emulates a single Unitree motor on a serial bus
 */

#ifndef FAKE_MOTOR_FAKE_MOTOR_H
#define FAKE_MOTOR_FAKE_MOTOR_H

#include "serial_port.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace fake_motor
{

/**
 * @brief Emulates a single Unitree motor (motor mode / bootloader mode)
 */
class FakeMotor
{
 public:
  /**
   * @brief Constructor
   * @param id initial motor ID, 0-kMaxMotorId
   */
  explicit FakeMotor(uint8_t id);

  /**
   * @brief Feed received bytes into the frame parser and send replies
   * @param serial serial port used to transmit replies
   * @param data received bytes
   * @param len number of received bytes
   */
  void OnReceive(SerialPort &serial, const uint8_t *data, size_t len);

 private:
  // Motor working state, mirrored by the LED blink pattern on a real motor
  enum class Mode
  {
    kMotor,
    kBootloader
  };

  /**
   * @brief Handle a 4-byte MotorToolbox btcmd frame
   * @param serial serial port used to transmit the reply
   * @param frame buffered frame bytes, btcmd::kFrameSize bytes
   */
  void HandleBtcmdFrame(SerialPort &serial, const uint8_t *frame);

  /**
   * @brief Handle a 17-byte GO-M8010-6 control frame
   * @param serial serial port used to transmit the reply
   * @param frame buffered frame bytes, motor_frame::kControlFrameSize bytes
   */
  void HandleControlFrame(SerialPort &serial, const uint8_t *frame);

  /**
   * @brief Handle the 0x18181818 keep-bootloader stream from cancelboot
   * @param serial serial port used to transmit nothing, kept for symmetry
   */
  void HandleCancelBoot(SerialPort &serial);

  /**
   * @brief Build and send a 16-byte feedback frame with static values
   * @param serial serial port used to transmit the reply
   * @param mode working mode echoed from the control frame
   */
  void SendFeedback(SerialPort &serial, uint8_t mode);

  /**
   * @brief Switch to bootloader mode and report the ID as one byte (swboot)
   * @param serial serial port used to transmit the reply
   */
  void SendIdByte(SerialPort &serial);

  // Current motor ID
  uint8_t id_;
  // Current working state
  Mode mode_;
  // Stream parser receive buffer
  std::vector<uint8_t> rx_buffer_;
};

}  // namespace fake_motor

#endif  // FAKE_MOTOR_FAKE_MOTOR_H
