/**
 * @file motor_frame.cpp
 * @brief GO-M8010-6 17-byte control frame and 16-byte feedback frame implementation
 */

#include "motor_frame.h"

#include "crc/crc_ccitt.h"

namespace fake_motor
{
namespace motor_frame
{

namespace
{

// Offset of feedback payload inside the 16-byte feedback frame
constexpr size_t kFeedbackOffset = 3;
// Offset of temperature inside the 11-byte feedback payload
constexpr size_t kTempOffsetInFeedback = 8;
// Simulated motor temperature in degree Celsius
constexpr uint8_t kFakeTempC = 25;

}  // namespace

uint16_t ComputeCrc(const uint8_t *data, size_t len)
{
  return crc_ccitt(0, data, len);
}

uint8_t ExtractId(uint8_t mode_byte)
{
  return (uint8_t)(mode_byte & 0x0F);
}

uint8_t ExtractMode(uint8_t mode_byte)
{
  return (uint8_t)((mode_byte >> 4) & 0x07);
}

bool IsValidControlFrame(const uint8_t *frame)
{
  uint16_t rx_crc = (uint16_t)(frame[kControlFrameSize - 2] |
                               (frame[kControlFrameSize - 1] << 8));
  return rx_crc == ComputeCrc(frame, kControlFrameSize - 2);
}

void BuildFeedbackFrame(uint8_t id, uint8_t mode, uint8_t *out)
{
  for (size_t i = 0; i < kFeedbackFrameSize; ++i)
  {
    out[i] = 0;
  }
  out[0] = kHead0;
  out[1] = kHead1;
  out[2] = (uint8_t)(id | (mode << 4));
  // torque, speed, pos stay zero
  out[kFeedbackOffset + kTempOffsetInFeedback] = kFakeTempC;
  // MError, force, none stay zero
  uint16_t crc = ComputeCrc(out, kFeedbackFrameSize - 2);
  out[kFeedbackFrameSize - 2] = (uint8_t)(crc & 0xFF);
  out[kFeedbackFrameSize - 1] = (uint8_t)(crc >> 8);
}

}  // namespace motor_frame
}  // namespace fake_motor
