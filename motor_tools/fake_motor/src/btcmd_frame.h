/**
 * @file btcmd_frame.h
 * @brief 4-byte MotorToolbox btcmd frame (FB cmd data BB) encode/decode
 */

#ifndef FAKE_MOTOR_BTCMD_FRAME_H
#define FAKE_MOTOR_BTCMD_FRAME_H

#include <cstddef>
#include <cstdint>

namespace fake_motor
{
namespace btcmd
{

// Frame head byte
constexpr uint8_t kHead = 0xFB;
// Frame tail byte
constexpr uint8_t kTail = 0xBB;
// Frame size in bytes
constexpr size_t kFrameSize = 4;

/**
 * @brief btcmd command codes used by the MotorToolbox
 */
enum class Command : uint8_t
{
  // Enter bootloader mode and report the motor ID as one byte (swboot)
  kBootList = 0x00,
  // Modify motor ID, data = target_id << 4 | source_id (changeid)
  kModifyId = 0x01,
  // Verify firmware and boot into motor mode, data = motor ID (swmotor)
  kBootFirmware = 0x03,
  // Enter bootloader mode, data = motor ID (swmotor)
  kEnterBootloader = 0x04
};

/**
 * @brief Decoded btcmd frame
 */
struct Frame
{
  // Command code at frame offset 1
  uint8_t command;
  // Command data at frame offset 2
  uint8_t data;
};

/**
 * @brief Decode a 4-byte btcmd frame
 * @param raw buffered frame bytes, kFrameSize bytes, head and tail already checked
 * @return decoded command and data
 */
Frame Decode(const uint8_t *raw);

/**
 * @brief Encode a 4-byte btcmd frame
 * @param command command code
 * @param data command data
 * @param out output buffer, kFrameSize bytes
 */
void Encode(uint8_t command, uint8_t data, uint8_t *out);

}  // namespace btcmd
}  // namespace fake_motor

#endif  // FAKE_MOTOR_BTCMD_FRAME_H
