cmake_minimum_required(VERSION 3.10)
project(fake_motor CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(fake_motor
  main.cpp
  src/btcmd_frame.cpp
  src/fake_motor.cpp
  src/motor_frame.cpp
  src/serial_port.cpp
)
target_include_directories(fake_motor PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../../include
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)
