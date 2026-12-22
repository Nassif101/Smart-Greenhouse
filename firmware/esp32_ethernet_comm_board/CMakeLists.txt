# ESP32 program: passes messages between the STM32 and MQTT. Built with ESP-IDF, see README.md.
cmake_minimum_required(VERSION 3.22)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(greenhouse_comm_board C CXX ASM)
