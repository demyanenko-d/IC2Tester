#pragma once
#include "pico/stdlib.h"
#include <stdlib.h>

constexpr std::size_t BUFFER_SIZE = 200 * 1024;
extern bool initialized;

void init_capture();
void capture();
uint8_t* get_capture_buffer();
