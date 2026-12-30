/**
 * @file log.h
 * @brief Logging helpers for fake_motor
 */

#ifndef FAKE_MOTOR_LOG_H
#define FAKE_MOTOR_LOG_H

#include <cstdarg>
#include <cstdint>
#include <cstdio>

namespace fake_motor
{

/**
 * @brief Print a log line to stderr
 * @param format printf-style format string
 */
inline void Log(const char *format, ...)
{
  va_list args;
  va_start(args, format);
  std::fprintf(stderr, "[fake_motor] ");
  std::vfprintf(stderr, format, args);
  std::fprintf(stderr, "\n");
  va_end(args);
}

/**
 * @brief Print a byte buffer as hex to stderr
 * @param prefix text printed before the bytes
 * @param data byte buffer
 * @param len number of bytes
 */
inline void LogHex(const char *prefix, const uint8_t *data, size_t len)
{
  std::fprintf(stderr, "[fake_motor] %s", prefix);
  for (size_t i = 0; i < len; ++i)
  {
    std::fprintf(stderr, " %02X", data[i]);
  }
  std::fprintf(stderr, "\n");
}

}  // namespace fake_motor

#endif  // FAKE_MOTOR_LOG_H
