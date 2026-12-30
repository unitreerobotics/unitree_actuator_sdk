/**
 * @file motor_frame.h
 * @brief GO-M8010-6 17-byte control frame and 16-byte feedback frame encode/decode
 */

#ifndef FAKE_MOTOR_MOTOR_FRAME_H
#define FAKE_MOTOR_MOTOR_FRAME_H

#include <cstddef>
#include <cstdint>

namespace fake_motor
{
namespace motor_frame
{

// Frame header bytes shared by control and feedback frames
constexpr uint8_t kHead0 = 0xFE;
constexpr uint8_t kHead1 = 0xEE;
// 17-byte control frame size (host -> motor)
constexpr size_t kControlFrameSize = 17;
// 16-byte feedback frame size (motor -> host)
constexpr size_t kFeedbackFrameSize = 16;
// Maximum valid motor ID, 15 is the broadcast ID
constexpr uint8_t kMaxMotorId = 14;
// Broadcast motor ID, motors must not reply to it
constexpr uint8_t kBroadcastId = 15;
// Maximum working mode value carried in the mode byte
constexpr uint8_t kMaxMode = 3;

/**
 * @brief Compute the CRC16 of a motor frame
 * @param data frame bytes excluding the trailing CRC16
 * @param len number of bytes in data
 * @return CRC16 value, to be stored little endian
 */
uint16_t ComputeCrc(const uint8_t *data, size_t len);

/**
 * @brief Extract the motor ID from a frame mode byte
 * @param mode_byte mode byte at frame offset 2
 * @return motor ID in the range 0-15
 */
uint8_t ExtractId(uint8_t mode_byte);

/**
 * @brief Extract the working mode from a frame mode byte
 * @param mode_byte mode byte at frame offset 2
 * @return working mode in the range 0-7
 */
uint8_t ExtractMode(uint8_t mode_byte);

/**
 * @brief Check whether a 17-byte control frame has a valid CRC
 * @param frame buffered frame bytes, kControlFrameSize bytes
 * @return true when the trailing CRC16 matches
 */
bool IsValidControlFrame(const uint8_t *frame);

/**
 * @brief Build a 16-byte feedback frame with static values
 * @param id motor ID
 * @param mode working mode echoed from the control frame
 * @param out output buffer, kFeedbackFrameSize bytes
 */
void BuildFeedbackFrame(uint8_t id, uint8_t mode, uint8_t *out);

}  // namespace motor_frame
}  // namespace fake_motor

#endif  // FAKE_MOTOR_MOTOR_FRAME_H
