/**
 * @file fake_motor.cpp
 * @brief Emulates a single Unitree motor on a serial bus
 */

#include "fake_motor.h"

#include "btcmd_frame.h"
#include "log.h"
#include "motor_frame.h"

namespace fake_motor
{

namespace
{

// cancelboot keeps sending 0x18 0x18 0x18 0x18 to stop the bootloader from booting firmware
constexpr uint8_t kCancelBootByte = 0x18;
// cancelboot frame size in bytes
constexpr size_t kCancelBootSize = 4;
// Command data high nibble in the cmd 03 reply: firmware verified and booted
constexpr uint8_t kBootStatusOk = 0x00;

}  // namespace

FakeMotor::FakeMotor(uint8_t id) : id_(id), mode_(Mode::kMotor)
{
}

void FakeMotor::OnReceive(SerialPort &serial, const uint8_t *data, size_t len)
{
  rx_buffer_.insert(rx_buffer_.end(), data, data + len);
  while (!rx_buffer_.empty())
  {
    uint8_t head = rx_buffer_[0];
    if (head == motor_frame::kHead0)
    {
      // 17-byte control frame, need two bytes to confirm the header
      if (rx_buffer_.size() < 2)
      {
        break;
      }
      if (rx_buffer_[1] != motor_frame::kHead1)
      {
        rx_buffer_.erase(rx_buffer_.begin());
        continue;
      }
      if (rx_buffer_.size() < motor_frame::kControlFrameSize)
      {
        break;
      }
      HandleControlFrame(serial, rx_buffer_.data());
      rx_buffer_.erase(rx_buffer_.begin(),
                       rx_buffer_.begin() + motor_frame::kControlFrameSize);
    }
    else if (head == btcmd::kHead)
    {
      // 4-byte MotorToolbox btcmd frame
      if (rx_buffer_.size() < btcmd::kFrameSize)
      {
        break;
      }
      HandleBtcmdFrame(serial, rx_buffer_.data());
      rx_buffer_.erase(rx_buffer_.begin(), rx_buffer_.begin() + btcmd::kFrameSize);
    }
    else if (head == kCancelBootByte)
    {
      // 4-byte 0x18181818 stream from cancelboot
      if (rx_buffer_.size() < kCancelBootSize)
      {
        break;
      }
      bool all_cancel = true;
      for (size_t i = 1; i < kCancelBootSize; ++i)
      {
        if (rx_buffer_[i] != kCancelBootByte)
        {
          all_cancel = false;
          break;
        }
      }
      if (!all_cancel)
      {
        rx_buffer_.erase(rx_buffer_.begin());
        continue;
      }
      HandleCancelBoot(serial);
      rx_buffer_.erase(rx_buffer_.begin(), rx_buffer_.begin() + kCancelBootSize);
    }
    else
    {
      // Unknown byte, drop it and resync
      rx_buffer_.erase(rx_buffer_.begin());
    }
  }
}

void FakeMotor::HandleBtcmdFrame(SerialPort &serial, const uint8_t *frame)
{
  LogHex("RX btcmd:", frame, btcmd::kFrameSize);
  if (frame[btcmd::kFrameSize - 1] != btcmd::kTail)
  {
    Log("drop btcmd frame, bad tail 0x%02X", frame[btcmd::kFrameSize - 1]);
    return;
  }
  btcmd::Frame cmd = btcmd::Decode(frame);
  uint8_t reply[btcmd::kFrameSize] = {0};

  switch (cmd.command)
  {
    case (uint8_t)btcmd::Command::kBootList:
    {
      // swboot broadcast: enter bootloader and report the ID as one byte
      Log("boot list request, switching %s -> bootloader",
          mode_ == Mode::kMotor ? "motor" : "bootloader");
      mode_ = Mode::kBootloader;
      SendIdByte(serial);
      break;
    }
    case (uint8_t)btcmd::Command::kModifyId:
    {
      // changeid: data = target_id << 4 | source_id
      uint8_t target_id = (uint8_t)(cmd.data >> 4);
      uint8_t source_id = (uint8_t)(cmd.data & 0x0F);
      if (source_id != id_)
      {
        // Command is addressed to another motor
        break;
      }
      if (target_id > motor_frame::kMaxMotorId)
      {
        Log("ignore invalid target id %u", target_id);
        break;
      }
      id_ = target_id;
      Log("motor id changed %u -> %u", source_id, target_id);
      // Reply reports the new id in the low nibble, which changeid checks
      btcmd::Encode(cmd.command, (uint8_t)((source_id << 4) | target_id), reply);
      LogHex("TX btcmd:", reply, btcmd::kFrameSize);
      serial.Write(reply, btcmd::kFrameSize);
      break;
    }
    case (uint8_t)btcmd::Command::kEnterBootloader:
    {
      // swmotor step 1: data = motor ID
      if (cmd.data != id_)
      {
        break;
      }
      mode_ = Mode::kBootloader;
      Log("motor %u switched to bootloader", id_);
      btcmd::Encode(cmd.command, id_, reply);
      LogHex("TX btcmd:", reply, btcmd::kFrameSize);
      serial.Write(reply, btcmd::kFrameSize);
      break;
    }
    case (uint8_t)btcmd::Command::kBootFirmware:
    {
      // swmotor step 2: data = motor ID, reply data high nibble carries boot status
      if (cmd.data != id_)
      {
        break;
      }
      mode_ = Mode::kMotor;
      Log("motor %u booted firmware, switched to motor mode", id_);
      btcmd::Encode(cmd.command,
                    (uint8_t)((kBootStatusOk << 4) | id_), reply);
      LogHex("TX btcmd:", reply, btcmd::kFrameSize);
      serial.Write(reply, btcmd::kFrameSize);
      break;
    }
    default:
      // Commands of other MotorToolbox tools (e.g. firmware upgrade) are not emulated
      break;
  }
}

void FakeMotor::HandleControlFrame(SerialPort &serial, const uint8_t *frame)
{
  LogHex("RX ctrl: ", frame, motor_frame::kControlFrameSize);
  if (!motor_frame::IsValidControlFrame(frame))
  {
    Log("drop control frame, bad crc");
    return;
  }
  if (mode_ != Mode::kMotor)
  {
    // Control frames are only served in motor mode
    return;
  }
  uint8_t id = motor_frame::ExtractId(frame[2]);
  uint8_t mode = motor_frame::ExtractMode(frame[2]);
  if (id == motor_frame::kBroadcastId)
  {
    // Broadcast frames (including the changeid/swboot probe) have no reply
    return;
  }
  if (id != id_)
  {
    // Frame is addressed to another motor
    return;
  }
  if (mode > motor_frame::kMaxMode)
  {
    Log("drop control frame, unknown mode %u", mode);
    return;
  }
  SendFeedback(serial, mode);
}

void FakeMotor::HandleCancelBoot(SerialPort &serial)
{
  (void)serial;
  if (mode_ != Mode::kBootloader)
  {
    mode_ = Mode::kBootloader;
    Log("cancelboot stream received, firmware boot blocked, stay in bootloader");
  }
}

void FakeMotor::SendFeedback(SerialPort &serial, uint8_t mode)
{
  uint8_t reply[motor_frame::kFeedbackFrameSize] = {0};
  motor_frame::BuildFeedbackFrame(id_, mode, reply);
  LogHex("TX fbk:  ", reply, motor_frame::kFeedbackFrameSize);
  serial.Write(reply, motor_frame::kFeedbackFrameSize);
}

void FakeMotor::SendIdByte(SerialPort &serial)
{
  uint8_t reply = id_;
  Log("TX id:   %02X", reply);
  serial.Write(&reply, 1);
}

}  // namespace fake_motor
