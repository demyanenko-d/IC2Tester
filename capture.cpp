
#include <stdio.h>
#include "hardware/pio.h"      // Работа с периферией PIO
#include "hardware/dma.h"      // Работа с DMA
#include "hardware/clocks.h"   // Работа с тактированием
#include "capture8.pio.h"      // PIO-программа для захвата
#include "capture.h"           // Заголовок модуля
#include <cstdint>
#include <cstddef>
#include "pico/time.h"
#include "hardware/irq.h"

// Флаг инициализации
bool initialized = false;
// Проверка размера буфера для DMA
static_assert((BUFFER_SIZE % 4) == 0, "BUFFER_SIZE must be multiple of 4 for 32-bit DMA transfers");

// Буфер для захвата данных (32-битный)
static uint32_t capture_buffer_words[BUFFER_SIZE / 4] __attribute__((aligned(4)));

// Переменные для PIO, state machine и DMA
static PIO pio;
static uint sm;
static uint dma_chan;

// Флаг завершения захвата (устанавливается в IRQ)
volatile bool capture_done = false;

// Обработчик прерывания DMA
static void dma_handler() {
    uint32_t mask = 1u << dma_chan;
    if (dma_hw->ints0 & mask) {
        // Сброс IRQ
        dma_hw->ints0 = mask;
        capture_done = true;

        // Отладочный вывод первых байт
        printf("DMA done (chan=%u). First 16 bytes:", (unsigned)dma_chan);
        uint8_t *bytes = reinterpret_cast<uint8_t*>(capture_buffer_words);
        size_t to_print = 128;
        if (BUFFER_SIZE < to_print) to_print = BUFFER_SIZE;
        for (size_t i = 0; i < to_print; ++i) {
            printf(" %02X", bytes[i]);
        }
        printf("\n");
    }
}


// Инициализация захвата данных
void init_capture() {
    if (initialized) return;

    pio = pio0;
    const uint offset = pio_add_program(pio, &capture8_program);

    // Выделение state machine
    sm = pio_claim_unused_sm(pio, true);

    // Конфигурация state machine
    pio_sm_config c = pio_get_default_sm_config();
    sm_config_set_wrap(&c, offset, offset + 3); // in,in,in,in
    sm_config_set_in_pins(&c, 0);              // Входные пины с 0
    sm_config_set_in_shift(&c, false, true, 32); // Сдвиг 32 бит
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX); // Объединение FIFO
    sm_config_set_clkdiv(&c, 4.0f);            // Делитель частоты

    // Инициализация GPIO для входов
    for (int pin = 0; pin < 8; ++pin) {
        pio_gpio_init(pio, pin);
    }
    pio_sm_set_consecutive_pindirs(pio, sm, 0, 8, false);

    pio_sm_init(pio, sm, offset, &c);

    // Очистка FIFO, state machine не включаем — сначала готовим DMA
    pio_sm_clear_fifos(pio, sm);
    pio_sm_set_enabled(pio, sm, false);

    // Конфигурация DMA
    dma_chan = dma_claim_unused_channel(true);
    dma_channel_config dma_c = dma_channel_get_default_config(dma_chan);
    channel_config_set_transfer_data_size(&dma_c, DMA_SIZE_32);
    channel_config_set_read_increment(&dma_c, false);
    channel_config_set_write_increment(&dma_c, true);
    channel_config_set_dreq(&dma_c, pio_get_dreq(pio, sm, false));

    dma_channel_configure(
        dma_chan,
        &dma_c,
        nullptr,
        nullptr,
        0,
        false
    );

    // Настройка IRQ для DMA (по необходимости)
    //irq_set_exclusive_handler(DMA_IRQ_0, dma_handler);
    //irq_set_enabled(DMA_IRQ_0, true);
    //dma_channel_set_irq0_enabled(dma_chan, true);

    initialized = true;
}


// Запуск захвата: подготовка DMA, запуск state machine
void capture() {
    if (!initialized) return;

    // Если DMA занят — не стартуем
    if (dma_channel_is_busy(dma_chan)) return;

    pio_sm_clear_fifos(pio, sm);
    capture_done = false;

    // Настройка DMA-адресов
    dma_channel_set_read_addr(dma_chan, &pio->rxf[sm], false);
    dma_channel_set_write_addr(dma_chan, capture_buffer_words, false);
    dma_channel_set_trans_count(dma_chan, BUFFER_SIZE / 4, false);
    dma_channel_start(dma_chan); // DMA готов и ждёт DREQ

    // Перезапуск и включение state machine
    pio_sm_restart(pio, sm);
    pio_sm_set_enabled(pio, sm, true);
}


// Получить указатель на буфер захваченных данных
uint8_t* get_capture_buffer() {
    if (dma_channel_is_busy(dma_chan)) return nullptr;
    return reinterpret_cast<uint8_t*>(capture_buffer_words);
}
