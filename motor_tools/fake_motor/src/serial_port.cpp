/**
 * @file serial_port.cpp
 * @brief Serial port configuration and I/O implementation
 */

#include "serial_port.h"

#include "log.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

namespace fake_motor
{

namespace
{

/**
 * @brief Convert a baud rate to its termios constant
 * @param baudrate baud rate in bit/s
 * @return termios speed constant or -1 if not supported
 */
speed_t BaudrateToSpeed(int baudrate)
{
  switch (baudrate)
  {
    case 9600: return B9600;
    case 19200: return B19200;
    case 38400: return B38400;
    case 57600: return B57600;
    case 115200: return B115200;
    case 230400: return B230400;
    case 460800: return B460800;
    case 921600: return B921600;
    case 1000000: return B1000000;
    case 1500000: return B1500000;
    case 2000000: return B2000000;
    case 2500000: return B2500000;
    case 3000000: return B3000000;
    case 3500000: return B3500000;
    case 4000000: return B4000000;
    default: return (speed_t)-1;
  }
}

}  // namespace

bool SerialPort::Open(const char *device, int baudrate)
{
  speed_t speed = BaudrateToSpeed(baudrate);
  if (speed == (speed_t)-1)
  {
    Log("unsupported baud rate %d", baudrate);
    return false;
  }

  fd_ = ::open(device, O_RDWR | O_NOCTTY);
  if (fd_ < 0)
  {
    Log("open %s failed: %s", device, std::strerror(errno));
    return false;
  }

  // Raw 8N1 mode with local line control
  struct termios tio;
  std::memset(&tio, 0, sizeof(tio));
  if (::tcgetattr(fd_, &tio) != 0)
  {
    Log("tcgetattr failed: %s", std::strerror(errno));
    Close();
    return false;
  }
  ::cfmakeraw(&tio);
  tio.c_cflag |= (CLOCAL | CREAD);
  tio.c_cflag &= ~(CSIZE | PARENB | CSTOPB | CRTSCTS);
  tio.c_cflag |= CS8;
  tio.c_cc[VMIN] = 0;
  tio.c_cc[VTIME] = 0;
  ::cfsetispeed(&tio, speed);
  ::cfsetospeed(&tio, speed);
  if (::tcsetattr(fd_, TCSANOW, &tio) != 0)
  {
    Log("tcsetattr failed: %s", std::strerror(errno));
    Close();
    return false;
  }
  ::tcflush(fd_, TCIOFLUSH);
  return true;
}

int SerialPort::Read(uint8_t *buffer, size_t len, int timeout_ms)
{
  struct pollfd pfd;
  pfd.fd = fd_;
  pfd.events = POLLIN;
  pfd.revents = 0;
  int ret = ::poll(&pfd, 1, timeout_ms);
  if (ret <= 0)
  {
    return ret;
  }
  if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
  {
    errno = EIO;
    return -1;
  }
  ssize_t n = ::read(fd_, buffer, len);
  if (n < 0)
  {
    if (errno == EAGAIN || errno == EINTR)
    {
      return 0;
    }
    return -1;
  }
  return (int)n;
}

bool SerialPort::Write(const uint8_t *data, size_t len)
{
  size_t written = 0;
  while (written < len)
  {
    ssize_t n = ::write(fd_, data + written, len - written);
    if (n < 0)
    {
      if (errno == EINTR)
      {
        continue;
      }
      Log("write failed: %s", std::strerror(errno));
      return false;
    }
    written += (size_t)n;
  }
  return true;
}

void SerialPort::Close()
{
  if (fd_ >= 0)
  {
    ::close(fd_);
    fd_ = -1;
  }
}

}  // namespace fake_motor
