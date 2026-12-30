/**
 * @file btcmd_frame.cpp
 * @brief 4-byte MotorToolbox btcmd frame implementation
 */

#include "btcmd_frame.h"

namespace fake_motor
{
namespace btcmd
{

Frame Decode(const uint8_t *raw)
{
  Frame frame;
  frame.command = raw[1];
  frame.data = raw[2];
  return frame;
}

void Encode(uint8_t command, uint8_t data, uint8_t *out)
{
  out[0] = kHead;
  out[1] = command;
  out[2] = data;
  out[3] = kTail;
}

}  // namespace btcmd
}  // namespace fake_motor
