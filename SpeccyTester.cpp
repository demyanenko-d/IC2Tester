
#include "pico/stdlib.h"      // Базовые функции Pico
#include <stdio.h>             // Стандартный ввод/вывод
#include <cstdint>             // Типы данных
#include <cmath>
#include "ws2812.h"           // Управление светодиодами
#include "capture.h"          // Модуль захвата
#include "hardware/clocks.h"  // Работа с частотой
#include "hardware/vreg.h"    // Управление питанием
#include <cstring>             // Работа с памятью


#define LED_PIN 0
#define LED_LENGTH 6

// Счётчики успешных и ошибочных тестов
int correct_cnt = 0;
int error_cnt = 0;

// Назначение GPIO:
// 0 — SEL (выбор канала)
// 1 — CS/ (разрешение)
// 2 — IN0 (вход 0)
// 3 — IN1 (вход 1)
// 4 — OUT (выход)


// Структура для хранения тестовых случаев
struct testcase_t
{
    uint8_t input_mask; // Маска входных сигналов
    struct
    {
        uint8_t mask;   // Маска выходных бит
        uint8_t value;  // Ожидаемое значение
    } cases[256];
};

testcase_t test74ls257; // Тестовые случаи для 74257

constexpr size_t PIN_R = 2;
constexpr size_t PIN_G = 1;
constexpr size_t PIN_B = 0;
constexpr size_t PIN_I = 3;
constexpr size_t PIN_SSI = 4;
constexpr size_t PIN_KSI = 5;
constexpr size_t PIN_F = 6;


// Инициализация тестовых случаев для 74257
void init_test_74ls257()
{
    constexpr uint8_t BIT_SEL  = 1 << PIN_R;  // GPIO2
    constexpr uint8_t BIT_CS   = 1 << PIN_G;  // GPIO1
    constexpr uint8_t BIT_IN0  = 1 << PIN_B;  // GPIO0
    constexpr uint8_t BIT_IN1  = 1 << PIN_I;  // GPIO3
    constexpr uint8_t BIT_OUT  = 1 << PIN_SSI; // GPIO4

    // Маска только на значащие входы
    test74ls257.input_mask = BIT_SEL | BIT_CS | BIT_IN0 | BIT_IN1;

    // Очистка массива
    memset(test74ls257.cases, 0, sizeof(test74ls257.cases));

    // Перебор всех комбинаций входов
    for (int i = 0; i < 256; i++)
    {
        uint8_t mask = 0;
        uint8_t value = 0;

        bool sel  = i & BIT_SEL;
        bool cs   = i & BIT_CS;
        bool in0  = i & BIT_IN0;
        bool in1  = i & BIT_IN1;

        if (!cs) // CS/ = 0 → активен выход
        {
            mask = BIT_OUT;
            value = sel ? (in1 ? BIT_OUT : 0) : (in0 ? BIT_OUT : 0);
        }
        else
        {
            mask = 0;
            value = 0;
        }

        test74ls257.cases[i].mask  = mask;
        test74ls257.cases[i].value = value;
    }
}

constexpr size_t MIN_STABILIZATION_SAMPLES = 1; // Минимальный пропуск после изменения (не проверять в момент изменения)
constexpr size_t STABLE_WINDOW = 2;             // Для динамической проверки: считать стабильным, если выход одинаковый в STABLE_WINDOW consecutive семплах
constexpr size_t MIN_CHECKED_SAMPLES = 100; // если проверено меньше — считать подозрительным


// Анализ буфера: сравнение выходных данных с ожидаемыми
void analyse(const testcase_t &test)
{
    if (!initialized) return;

    uint8_t *buffer = get_capture_buffer();
    if (!buffer) return;

    const size_t NUM_CASES = sizeof(test.cases) / sizeof(test.cases[0]);
    auto const &safe_case = [&](uint8_t idx) -> const decltype(test.cases[0])& {
        size_t id = idx & (NUM_CASES - 1);
        return test.cases[id];
    };

    // Порог для игнорирования коротких переходных состояний
    constexpr size_t TRANSIENT_IGNORE_TICKS = 2;

    size_t checked_samples = 0;
    size_t skipped_samples = 0;

    // Переменные для фильтрации переходных ошибок
    size_t mismatch_run = 0;              // Количество подряд ошибочных стабильных сэмплов
    bool strict_counted_for_run = false;  // Было ли уже учтено строгое нарушение
    size_t strict_errors = 0;             // Количество строгих ошибок

    // Состояния
    uint8_t last_inputs = buffer[0] & test.input_mask;
    int stabilization_counter = (int)MIN_STABILIZATION_SAMPLES;
    uint8_t stable_count = 0;
    uint8_t prev_masked = buffer[0] & safe_case(last_inputs).mask;

    for (size_t i = 0; i < BUFFER_SIZE; ++i)
    {
        uint8_t sample = buffer[i];
        uint8_t cur_inputs = sample & test.input_mask;

        // Обнаружение изменения входов
        if (cur_inputs != last_inputs)
        {
            last_inputs = cur_inputs;
            stabilization_counter = (int)MIN_STABILIZATION_SAMPLES;
            stable_count = 0;

            // Короткие ошибки считаем переходными
            if (mismatch_run > 0 && !strict_counted_for_run && mismatch_run <= TRANSIENT_IGNORE_TICKS) {
                // игнорируем
            }
            mismatch_run = 0;
            strict_counted_for_run = false;

            prev_masked = buffer[i] & safe_case(cur_inputs).mask;
            continue;
        }

        // Пропуск сэмплов для стабилизации
        if (stabilization_counter > 0)
        {
            --stabilization_counter;
            stable_count = 0;

            // Сброс ошибок в период стабилизации
            mismatch_run = 0;
            strict_counted_for_run = false;

            prev_masked = buffer[i] & safe_case(cur_inputs).mask;
            continue;
        }

        const auto &case_item = safe_case(cur_inputs);
        uint8_t expected_mask  = case_item.mask;
        uint8_t expected_value = case_item.value;

        // Игнорируемые комбинации
        if (expected_mask == 0)
        {
            ++skipped_samples;
            stable_count = 0;

            // Короткие ошибки считаем переходными
            if (mismatch_run > 0 && !strict_counted_for_run && mismatch_run <= TRANSIENT_IGNORE_TICKS) {
                // игнорируем
            }
            mismatch_run = 0;
            strict_counted_for_run = false;

            prev_masked = buffer[i] & expected_mask;
            continue;
        }

        // Валидный сэмпл
        ++checked_samples;

        uint8_t masked = buffer[i] & expected_mask;
        if (masked == prev_masked) {
            if (stable_count < UINT8_MAX) ++stable_count;
        } else {
            prev_masked = masked;
            stable_count = 1;

            // Короткие ошибки считаем переходными
            if (mismatch_run > 0 && !strict_counted_for_run && mismatch_run <= TRANSIENT_IGNORE_TICKS) {
                // игнорируем
            }
            mismatch_run = 0;
            strict_counted_for_run = false;
            continue;
        }

        // Ожидание окна стабильности
        if (stable_count < STABLE_WINDOW) continue;

        // Сравнение стабильного сэмпла с ожидаемым
        if (masked == expected_value)
        {
            // Восстановление: сброс ошибки
            mismatch_run = 0;
            strict_counted_for_run = false;
        }
        else
        {
            // Стабильное несоответствие
            ++mismatch_run;

            if (mismatch_run > TRANSIENT_IGNORE_TICKS)
            {
                // Превышен порог переходных ошибок — считаем строгой ошибкой
                if (!strict_counted_for_run)
                {
                    ++strict_errors;
                    strict_counted_for_run = true;
                }
            }
        }
    } // end for

    // В конце буфера: длинные ошибки считаем строгими
    if (mismatch_run > 0 && !strict_counted_for_run && mismatch_run > TRANSIENT_IGNORE_TICKS) {
        ++strict_errors;
        strict_counted_for_run = true;
    }

    // Решение: обновление глобальных счётчиков
    if (checked_samples < MIN_CHECKED_SAMPLES) {
        ++error_cnt;
        correct_cnt = 0;
    } else {
        if (strict_errors > 0) {
            ++error_cnt;
            correct_cnt = 0;
        } else {
            ++correct_cnt;
            error_cnt = 0;
        }
    }

#ifdef DIAGNOSTICS_PRINT
    // Каждая 100-я ошибка — дамп всего буфера
    if ((error_cnt > 0) && (error_cnt % 100 == 0)) {
        printf("ANALYSE: FULL BUFFER DUMP (error #%u):\n", (unsigned)error_cnt);
        for (size_t k = 0; k < BUFFER_SIZE; ++k) {
            printf("%02X ", buffer[k]);
            if ((k + 1) % 32 == 0) printf("\n");
            if ((k + 1) % 256 == 0) fflush(stdout);
        }
        if (BUFFER_SIZE % 32 != 0) printf("\n");
    }
#endif
}




// Главная функция: инициализация и основной цикл тестирования
int main()
{
    stdio_init_all();

    // Настройка питания и частоты
    vreg_set_voltage(VREG_VOLTAGE_1_30);
    sleep_ms(20);
    set_sys_clock_khz(250000, true); // 250 МГц
    sleep_ms(50);

    ws2812_init(); // Инициализация светодиодов

    uint32_t last_flash = to_ms_since_boot(get_absolute_time());

    // Анимация при запуске
    for (int i = 0; i < 5; i++)
    {
        ws2812_set_rgb(255, 255, 255); // Все светодиоды белые
        sleep_ms(50);
        ws2812_set_rgb(0, 0, 0);       // Выключить
        sleep_ms(150);
    }

    sleep_ms(500);
    init_capture();      // Инициализация захвата
    init_test_74ls257(); // Инициализация тестовых случаев

    uint8_t* buffer = nullptr;

    // Основной цикл тестирования
    while (true)
    {
        capture(); // Запуск захвата

        while (buffer == nullptr)
        {
            buffer = get_capture_buffer();
            sleep_ms(1);
        }

        analyse(test74ls257); // Анализ результата

        // Индикация результата
        if (error_cnt > 1)
            ws2812_set_rgb(255, 0, 0);      // Ошибка — красный
        else if (correct_cnt > 20)
            ws2812_set_rgb(0, 255, 0);      // Всё хорошо — зелёный
        else
        {
            uint32_t now = to_ms_since_boot(get_absolute_time());
            if ((now - last_flash) > 3000)
            {
                ws2812_set_rgb(30, 30, 30); // Мигание
                sleep_ms(20);
                last_flash = now;
            }
            ws2812_set_rgb(0, 0, 0);        // Выключить
        }

        buffer = nullptr;
    }

    return 0;
}