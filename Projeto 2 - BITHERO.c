/* Brilha: original. Awaken: menos notas, ate dois sensores e queda de 2,2 s. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------------- Configuracao que pode ser ajustada ---------------- */
#ifndef USE_DF_BUSY
#define USE_DF_BUSY 1 /* 1: conectar BUSY -> GP18; 0: estimativa */
#endif
#define PIN_TOUCH_BLUE 17 /* corrigido conforme o teste enviado */
#define PIN_TOUCH_GREEN 16
#define PIN_TOUCH_RED 14
#define TOUCH_ACTIVE_HIGH 1 /* TTP223 momentaneo, sem toggle */
#define PIN_A 5
#define PIN_B 6
#define PIN_C 10      /* mantido do codigo funcional fornecido */
#define PIN_JOY_SW 22 /* clique do joystick tambem pausa/retoma */
#define PIN_JOY_Y 26
#define PIN_DF_TX 0
#define PIN_DF_RX 1
#define PIN_DF_BUSY 18
#define PIN_BUZZER 21
#define PIN_RGB_R 13
#define PIN_RGB_G 11
#define PIN_RGB_B 12
#define PIN_MATRIX 7
#define PIN_OLED_SDA 2
#define PIN_OLED_SCL 3
#define OLED_ADDR 0x3c
#define MATRIX_FLIP_Y 1
#define DF_VOLUME 20
#define DF_START_ESTIMATE_US 42752 /* media da foto; referencia = inicio do envio */
#define DF_PAUSE_ESTIMATE_US 42752 /* estimativa nao medida separadamente */
#define DF_RESUME_ESTIMATE_US 42752
#define DF_START_TIMEOUT_US 5000000ULL /* ate 5 s para o DFPlayer iniciar a faixa */
#define DF_OTHER_TIMEOUT_US 2500000ULL /* ate 2,5 s para pausa/retomada */
#define DF_BUSY_TO_AUDIO_US 0     /* calibrar: BUSY nao mede o inicio acustico */
#define TOUCH_OFFSET_INITIAL_US 0 /* nao subtrair automaticamente os 30 ms */
#define AUDIO_RATE_PPM 0          /* positivo: cronometro musical avanca mais rapido */
#define RELEASE_FILTER_US 30000
#define CHORD_US 90000  /* dispersao maxima entre dedos de um acorde */
#define FALL_US 1600000
#define AWAKEN_FALL_US 2200000 /* Animacao mais lenta; audio na velocidade original. */
#define MAX_NOTES 256
#define QSIZE 128
#define BIT_BLUE 1
#define BIT_GREEN 2
#define BIT_RED 4

typedef struct {
    uint32_t ms;
    uint8_t mask;
} Beat;
static const Beat awaken[] = {
    {4017, 1}, {5015, 2}, {6023, 4}, {7021, 3}, {8018, 1}, {9016, 2},
    {10014, 4}, {11012, 5}, {12019, 1}, {13017, 2}, {14015, 4}, {15022, 6},
    {16020, 2}, {17018, 1}, {18016, 1}, {19013, 3}, {20021, 2}, {21019, 1},
    {22026, 1}, {23024, 5}, {24022, 2}, {25020, 1}, {26017, 1}, {27015, 6},
    {28013, 2}, {29021, 1}, {30018, 1}, {31026, 3}, {32024, 2}, {33012, 1},
    {34019, 1}, {35017, 5}, {36015, 2}, {37012, 1}, {38020, 1}, {39028, 6},
    {40016, 2}, {41013, 1}, {42021, 1}, {43019, 3}, {44017, 2}, {45014, 1},
    {46022, 1}, {47020, 5}, {48017, 4}, {49015, 2}, {50023, 1}, {51021, 6},
    {52018, 1}, {53016, 2}, {54024, 1}, {55021, 3}, {55969, 4}, {57017, 2},
    {58035, 1}, {59032, 5}, {60020, 1}, {61028, 2}, {62016, 1}, {63023, 6},
    {64021, 4}, {65019, 2}, {66017, 1}, {67014, 3}, {68022, 1}, {69020, 2},
    {70017, 1}, {71025, 5}, {72023, 4}, {73011, 2}, {74018, 1}, {75006, 6},
    {76024, 1}, {77021, 2}, {78029, 1}, {79017, 3}, {80015, 2}, {81012, 4},
    {82020, 1}, {83018, 5}, {84016, 1}, {85023, 2}, {86021, 4}, {87009, 6},
    {88007, 2}, {90012, 4}, {92017, 1}, {94013, 3}, {95021, 1}, {96018, 1},
    {97016, 2}, {98014, 5}, {99520, 4}, {101506, 1}, {102514, 2}, {103521, 6},
    {104519, 1}, {105517, 1}, {106514, 2}, {107512, 3}, {109518, 1}, {110515, 4},
    {111513, 1}, {113010, 5}, {114007, 2}, {116013, 4}, {118008, 2}, {119016, 6},
    {120014, 2},
};
typedef struct {
    uint16_t hz;
    uint8_t beats;
} Tone;
static const Tone twinkle[] = {
    {262, 1}, {262, 1}, {392, 1}, {392, 1}, {440, 1}, {440, 1}, {392, 2}, {349, 1}, {349, 1},
    {330, 1}, {330, 1}, {294, 1}, {294, 1}, {262, 2}, {392, 1}, {392, 1}, {349, 1}, {349, 1},
    {330, 1}, {330, 1}, {294, 2}, {392, 1}, {392, 1}, {349, 1}, {349, 1}, {330, 1}, {330, 1},
    {294, 2}, {262, 1}, {262, 1}, {392, 1}, {392, 1}, {440, 1}, {440, 1}, {392, 2}, {349, 1},
    {349, 1}, {330, 1}, {330, 1}, {294, 1}, {294, 1}, {262, 2}};
typedef struct {
    int64_t at;
    uint32_t duration;
    uint16_t hz;
    uint8_t mask, status; /* 0 pendente, 1 acerto, 2 perdida */
} Note;
typedef struct {
    Note notes[MAX_NOTES];
    unsigned count, hits, misses, extras, combo, max_combo, points;
    int64_t error_sum, early, late, end_us, fall_us;
    bool medium;
} Game;
static Game game;

static unsigned bits(uint8_t m) {
    unsigned n = 0;
    for (; m; m >>= 1)
        n += m & 1;
    return n;
}
static uint8_t single_mask(uint8_t mask, unsigned index) {
    unsigned select = index % bits(mask);
    for (unsigned i = 0; i < 3; i++)
        if (mask & (1u << i)) {
            if (select == 0)
                return (uint8_t)(1u << i);
            select--;
        }
    return BIT_BLUE;
}
static void load_game(int song, bool medium) {
    memset(&game, 0, sizeof(game));
    game.medium = medium;
    game.fall_us = song == 1 ? AWAKEN_FALL_US : FALL_US;
    game.early = song == 1 ? 200000 : (medium ? 170000 : 200000);
    game.late = song == 1 ? 300000 : (medium ? 220000 : 400000);
    if (song == 0) {
        game.count = sizeof(twinkle) / sizeof(twinkle[0]);
        int64_t at = 0;
        for (unsigned i = 0; i < game.count; i++) {
            uint16_t f = twinkle[i].hz;
            uint8_t m = (f == 262 || f == 349)   ? BIT_BLUE
                        : (f == 294 || f == 392) ? BIT_GREEN
                                                 : BIT_RED;
            if (medium && i % 7 == 6)
                m |= (m == BIT_RED ? BIT_BLUE : BIT_RED);
            game.notes[i] = (Note){at, twinkle[i].beats * 1000000u - 80000, f, m, 0};
            at += (int64_t)twinkle[i].beats * 1000000;
        }
        game.end_us = at;
    } else {
        game.count = sizeof(awaken) / sizeof(awaken[0]);
        for (unsigned i = 0; i < game.count; i++)
            game.notes[i] = (Note){(int64_t)awaken[i].ms * 1000, 0, 0,
                                   medium ? awaken[i].mask : single_mask(awaken[i].mask, i), 0};
        game.end_us = 127896000;
    }
}
static int judge(uint8_t mask, const int64_t times[3], bool overlap, bool duplicate) {
    /* Um acorde vale uma nota. Cada dedo deve respeitar a janela temporal.
     * Uma mascara errada consome a nota candidata; nao permite corrigir por spam. */
    int64_t sum = 0;
    unsigned n = bits(mask);
    if (!n)
        return 0;
    for (unsigned j = 0; j < 3; j++)
        if (mask & (1u << j))
            sum += times[j];
    int64_t mean = sum / n, best = INT64_MAX;
    int idx = -1;
    for (unsigned i = 0; i < game.count; i++) {
        Note *e = &game.notes[i];
        int64_t delta = mean - e->at;
        if (e->status || delta < -game.early || delta > game.late)
            continue;
        if (llabs(delta) < best) {
            best = llabs(delta);
            idx = (int)i;
        }
    }
    if (idx < 0) {
        game.extras++;
        game.combo = 0;
        return -1;
    }
    Note *e = &game.notes[idx];
    bool ok = (mask == e->mask) && !duplicate && (n == 1 || overlap);
    int64_t maxerr = 0, totalerr = 0;
    for (unsigned j = 0; j < 3; j++)
        if (mask & (1u << j)) {
            int64_t d = times[j] - e->at;
            if (d < -game.early || d > game.late)
                ok = false;
            if (llabs(d) > maxerr)
                maxerr = llabs(d);
            totalerr += llabs(d);
        }
    if (ok) {
        e->status = 1;
        game.hits++;
        game.combo++;
        if (game.combo > game.max_combo)
            game.max_combo = game.combo;
        unsigned base = maxerr <= 60000 ? 100 : maxerr <= 120000 ? 80 : 60;
        unsigned mult = 1 + game.combo / 10;
        if (mult > 4)
            mult = 4;
        game.points += base * mult;
        game.error_sum += totalerr / (int64_t)n;
        return 1;
    }
    e->status = 2;
    game.misses++;
    game.combo = 0;
    return -1;
}
static unsigned expire_notes(int64_t now) {
    unsigned lost = 0;
    for (unsigned i = 0; i < game.count; i++) {
        Note *e = &game.notes[i];
        /* Espera o fechamento do gesto, mas conserva a janela real de julgamento. */
        if (!e->status && now > e->at + game.late + CHORD_US) {
            e->status = 2;
            game.misses++;
            game.combo = 0;
            lost++;
        }
    }
    return lost;
}
static int note_row(int64_t remaining) {
    if (remaining > game.fall_us)
        return -1;
    if (remaining <= 0)
        return 4;
    return (int)((game.fall_us - remaining) * 4 / game.fall_us);
}
static int64_t scaled_time(int64_t elapsed) {
    return elapsed * (1000000ll + AUDIO_RATE_PPM) / 1000000ll;
}
static int64_t unscaled_time(int64_t musical) {
    return musical * 1000000ll / (1000000ll + AUDIO_RATE_PPM);
}

typedef struct {
    bool active, overlap, duplicate;
    uint8_t mask;
    int64_t start, times[3];
} Gesture;
static Gesture gesture;
static uint8_t held, blocked;
static int64_t released[3];
static int gesture_finish(void) {
    if (!gesture.active)
        return 0;
    int r = judge(gesture.mask, gesture.times, gesture.overlap, gesture.duplicate);
    memset(&gesture, 0, sizeof(gesture));
    return r;
}
static void input_reset(uint8_t currently_held) {
    memset(&gesture, 0, sizeof(gesture));
    held = currently_held;
    blocked = currently_held;
    for (unsigned i = 0; i < 3; i++)
        released[i] = INT64_MIN / 2;
}
static int input_edge(unsigned sensor, bool down, int64_t t) {
    uint8_t b = (uint8_t)(1u << sensor);
    int result = 0;
    if (gesture.active && t - gesture.start > CHORD_US)
        result = gesture_finish();
    if (!down) {
        held &= (uint8_t)~b;
        released[sensor] = t;
        return result;
    }
    if (held & b)
        return result;
    held |= b;
    if (blocked & b) {
        if (t - released[sensor] < RELEASE_FILTER_US)
            return result;
        blocked &= (uint8_t)~b;
    }
    blocked |= b;
    if (!gesture.active) {
        gesture.active = true;
        gesture.start = t;
    }
    if (gesture.mask & b)
        gesture.duplicate = true;
    gesture.mask |= b;
    gesture.times[sensor] = t;
    /* Deve existir sobreposicao eletrica dos sensores do acorde. */
    gesture.overlap = (held & gesture.mask) == gesture.mask;
    return result;
}
static int input_tick(int64_t t) {
    if (gesture.active && t - gesture.start >= CHORD_US)
        return gesture_finish();
    return 0;
}

#ifndef BITHERO_TEST
#include "hardware/adc.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/i2c.h"
#include "hardware/pio.h"
#include "hardware/pwm.h"
#include "hardware/sync.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"
/* Programa PIO incorporado: nao precisa de arquivo .pio separado. */
static const uint16_t ws2812_instructions[] = {0x6221, 0x1123, 0x1400, 0xa442};
static const struct pio_program ws2812_program = {
    .instructions = ws2812_instructions, .length = 4, .origin = -1
};
static inline pio_sm_config ws2812_program_get_default_config(uint offset) {
    pio_sm_config c = pio_get_default_sm_config();
    sm_config_set_wrap(&c, offset, offset + 3);
    sm_config_set_sideset(&c, 1, false, false);
    return c;
}

/* ---------------- Captura de entradas, sem trabalho pesado na IRQ ---------------- */
typedef struct {
    uint64_t stamp;
    uint8_t sensor;
    bool down;
} Edge;
static volatile Edge queue[QSIZE];
static volatile unsigned qhead, qtail, qoverflow;
static volatile bool capture;
static volatile uint64_t busy_stamp;
static volatile uint32_t busy_seq;
static volatile bool busy_level;
static const uint8_t touch_pins[3] = {PIN_TOUCH_BLUE, PIN_TOUCH_GREEN, PIN_TOUCH_RED};
static void gpio_irq(uint gpio, uint32_t events) {
    uint64_t now = time_us_64();
    if (USE_DF_BUSY && gpio == PIN_DF_BUSY) {
        busy_stamp = now;
        busy_level = gpio_get(gpio);
        busy_seq++;
        return;
    }
    if (!capture)
        return;
    for (unsigned j = 0; j < 3; j++)
        if (gpio == touch_pins[j]) {
            /* Ambas as bordas tambem permitem exigir soltar antes da proxima nota. */
            bool down = TOUCH_ACTIVE_HIGH ? ((events & GPIO_IRQ_EDGE_RISE) != 0)
                                          : ((events & GPIO_IRQ_EDGE_FALL) != 0);
            unsigned next = (qhead + 1) % QSIZE;
            if (next == qtail) {
                qoverflow++;
                return;
            }
            queue[qhead] = (Edge){now, (uint8_t)j, down};
            qhead = next;
            return;
        }
}
static bool pop_edge(Edge *e, uint64_t until) {
    uint32_t s = save_and_disable_interrupts();
    bool ok = qhead != qtail && queue[qtail].stamp <= until;
    if (ok) {
        *e = queue[qtail];
        qtail = (qtail + 1) % QSIZE;
    }
    restore_interrupts(s);
    return ok;
}
static uint8_t touch_levels(void) {
    uint8_t m = 0;
    for (unsigned i = 0; i < 3; i++)
        if (gpio_get(touch_pins[i]) == TOUCH_ACTIVE_HIGH)
            m |= 1u << i;
    return m;
}
static void capture_set(bool enable) {
    uint32_t s = save_and_disable_interrupts();
    capture = false;
    qhead = qtail = 0;
    input_reset(touch_levels());
    capture = enable;
    restore_interrupts(s);
}
static void busy_snapshot(bool *level, uint64_t *stamp, uint32_t *seq) {
    uint32_t s = save_and_disable_interrupts();
    *level = busy_level;
    *stamp = busy_stamp;
    *seq = busy_seq;
    restore_interrupts(s);
}

/* ---------------- OLED: driver incluso, transferencia em blocos de 16 bytes ---------------- */
static uint8_t oled_back[1024], oled_front[1024];
static int oled_part = -1;
static bool oled_ok;
/* Fonte 5x7: digitos e letras maiusculas. */
static const uint8_t font[][5] = {{0x3e, 0x51, 0x49, 0x45, 0x3e},
                                  {0, 0x42, 0x7f, 0x40, 0},
                                  {0x42, 0x61, 0x51, 0x49, 0x46},
                                  {0x21, 0x41, 0x45, 0x4b, 0x31},
                                  {0x18, 0x14, 0x12, 0x7f, 0x10},
                                  {0x27, 0x45, 0x45, 0x45, 0x39},
                                  {0x3c, 0x4a, 0x49, 0x49, 0x30},
                                  {1, 0x71, 9, 5, 3},
                                  {0x36, 0x49, 0x49, 0x49, 0x36},
                                  {6, 0x49, 0x49, 0x29, 0x1e},
                                  {0x7e, 0x11, 0x11, 0x11, 0x7e},
                                  {0x7f, 0x49, 0x49, 0x49, 0x36},
                                  {0x3e, 0x41, 0x41, 0x41, 0x22},
                                  {0x7f, 0x41, 0x41, 0x22, 0x1c},
                                  {0x7f, 0x49, 0x49, 0x49, 0x41},
                                  {0x7f, 9, 9, 9, 1},
                                  {0x3e, 0x41, 0x49, 0x49, 0x7a},
                                  {0x7f, 8, 8, 8, 0x7f},
                                  {0, 0x41, 0x7f, 0x41, 0},
                                  {0x20, 0x40, 0x41, 0x3f, 1},
                                  {0x7f, 8, 0x14, 0x22, 0x41},
                                  {0x7f, 0x40, 0x40, 0x40, 0x40},
                                  {0x7f, 2, 0x0c, 2, 0x7f},
                                  {0x7f, 4, 8, 0x10, 0x7f},
                                  {0x3e, 0x41, 0x41, 0x41, 0x3e},
                                  {0x7f, 9, 9, 9, 6},
                                  {0x3e, 0x41, 0x51, 0x21, 0x5e},
                                  {0x7f, 9, 0x19, 0x29, 0x46},
                                  {0x46, 0x49, 0x49, 0x49, 0x31},
                                  {1, 1, 0x7f, 1, 1},
                                  {0x3f, 0x40, 0x40, 0x40, 0x3f},
                                  {0x1f, 0x20, 0x40, 0x20, 0x1f},
                                  {0x3f, 0x40, 0x38, 0x40, 0x3f},
                                  {0x63, 0x14, 8, 0x14, 0x63},
                                  {7, 8, 0x70, 8, 7},
                                  {0x61, 0x51, 0x49, 0x45, 0x43}};
static void oled_text_xy(unsigned x, unsigned y, const char *s) {
    if (y >= 64) return;
    for (; *s && x < 128; s++, x += 6) {
        char ch = *s;
        uint8_t g[5] = {0};
        if (ch >= '0' && ch <= '9')
            memcpy(g, font[ch - '0'], 5);
        else if (ch >= 'A' && ch <= 'Z')
            memcpy(g, font[10 + ch - 'A'], 5);
        else if (ch == '>') {
            g[1] = 0x41;
            g[2] = 0x22;
            g[3] = 0x14;
            g[4] = 8;
        } else if (ch == ':') {
            g[2] = 0x36;
        } else if (ch == '-') {
            for (int i = 0; i < 5; i++)
                g[i] = 8;
        } else if (ch == '+') {
            for (int i = 0; i < 5; i++)
                g[i] = 8;
            g[2] = 0x3e;
        } else if (ch == '/') {
            g[0] = 0x60;
            g[1] = 0x18;
            g[2] = 6;
            g[3] = 1;
        } else if (ch == '%') {
            g[0] = 0x63;
            g[1] = 0x13;
            g[2] = 8;
            g[3] = 0x64;
            g[4] = 0x63;
        } else if (ch == '.') {
            g[2] = 0x60;
        }
        for (unsigned c = 0; c < 5 && x + c < 128; c++)
            for (unsigned bit = 0; bit < 7 && y + bit < 64; bit++)
                if (g[c] & (1u << bit))
                    oled_back[((y + bit) / 8) * 128 + x + c] |= 1u << ((y + bit) % 8);
    }
}
static void oled_text(int row, const char *s) {
    if (row >= 0 && row < 8) oled_text_xy(0, (unsigned)row * 8, s);
}
static void oled_init(void) {
    i2c_init(i2c1, 400000);
    gpio_set_function(PIN_OLED_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_OLED_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_OLED_SDA);
    gpio_pull_up(PIN_OLED_SCL);
    const uint8_t cmd[] = {0,    0xae, 0xd5, 0x80, 0xa8, 0x3f, 0xd3, 0,    0x40,
                           0x8d, 0x14, 0x20, 2,    0xa1, 0xc8, 0xda, 0x12, 0x81,
                           0x7f, 0xd9, 0xf1, 0xdb, 0x40, 0xa4, 0xa6, 0xaf};
    oled_ok =
        i2c_write_timeout_us(i2c1, OLED_ADDR, cmd, sizeof(cmd), false, 5000) == (int)sizeof(cmd);
}
static void oled_step(void) {
    if (!oled_ok || oled_part < 0)
        return;
    unsigned page = (unsigned)oled_part / 8, col = ((unsigned)oled_part % 8) * 16;
    uint8_t cmd[] = {0, (uint8_t)(0xb0 + page), (uint8_t)(col & 15), (uint8_t)(0x10 + (col >> 4))};
    uint8_t buf[17];
    buf[0] = 0x40;
    memcpy(buf + 1, oled_front + page * 128 + col, 16);
    if (i2c_write_timeout_us(i2c1, OLED_ADDR, cmd, 4, false, 1000) != 4 ||
        i2c_write_timeout_us(i2c1, OLED_ADDR, buf, 17, false, 1000) != 17) {
        oled_ok = false;
        oled_part = -1;
        return;
    }
    if (++oled_part == 64)
        oled_part = -1;
}
static void oled_commit(void) {
    memcpy(oled_front, oled_back, sizeof(oled_front));
    oled_part = 0;
}

/* ---------------- Matriz: PIO + DMA, sem desabilitar IRQ de toque ---------------- */
static PIO led_pio = pio0;
static uint led_sm;
static int led_dma;
static uint32_t led_frame[25];
static void matrix_init(void) {
    led_sm = pio_claim_unused_sm(led_pio, true);
    uint off = pio_add_program(led_pio, &ws2812_program);
    pio_sm_config c = ws2812_program_get_default_config(off);
    sm_config_set_sideset_pins(&c, PIN_MATRIX);
    sm_config_set_out_shift(&c, false, true, 24);
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
    sm_config_set_clkdiv(&c, (float)clock_get_hz(clk_sys) / (800000.f * 10));
    pio_gpio_init(led_pio, PIN_MATRIX);
    pio_sm_set_consecutive_pindirs(led_pio, led_sm, PIN_MATRIX, 1, true);
    pio_sm_init(led_pio, led_sm, off, &c);
    pio_sm_set_enabled(led_pio, led_sm, true);
    led_dma = dma_claim_unused_channel(true);
    dma_channel_config d = dma_channel_get_default_config(led_dma);
    channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
    channel_config_set_read_increment(&d, true);
    channel_config_set_write_increment(&d, false);
    channel_config_set_dreq(&d, pio_get_dreq(led_pio, led_sm, true));
    dma_channel_configure(led_dma, &d, &led_pio->txf[led_sm], led_frame, 25, false);
}
static void pixel(int x, int y, uint8_t mask, unsigned strength) {
    if (x < 0 || x > 4 || y < 0 || y > 4)
        return;
    if (MATRIX_FLIP_Y)
        y = 4 - y;
    int i = y * 5 + (y % 2 ? 4 - x : x);
    unsigned b = (mask & BIT_BLUE) ? strength : 0, g = (mask & BIT_GREEN) ? strength : 0,
             r = (mask & BIT_RED) ? strength : 0;
    led_frame[i] |= (g << 24) | (r << 16) | (b << 8);
}
static void matrix_draw(int64_t t, bool show_notes) {
    if (dma_channel_is_busy(led_dma))
        return;
    memset(led_frame, 0, sizeof(led_frame));
    int cols[3] = {0, game.medium ? 1 : 2, game.medium ? 2 : 4};
    for (unsigned j = 0; j < 3; j++)
        pixel(cols[j], 4, 1u << j, 3);
    if (game.medium)
        pixel(4, 4, 7, 2);
    if (show_notes)
        for (unsigned i = 0; i < game.count; i++) {
            Note *e = &game.notes[i];
            int64_t rest = e->at - t;
            if (e->status || rest < -game.late)
                continue;
            int row = note_row(rest);
            if (row < 0)
                continue;
            for (unsigned j = 0; j < 3; j++)
                if (e->mask & (1u << j))
                    pixel(cols[j], row, 1u << j, 35);
            if (game.medium && bits(e->mask) > 1)
                pixel(4, row, e->mask, 25);
        }
    if (!show_notes)
        for (unsigned j = 0; j < 3; j++)
            if (touch_levels() & (1u << j))
                pixel(cols[j], 2, 1u << j, 35);
    dma_channel_set_read_addr(led_dma, led_frame, false);
    dma_channel_set_trans_count(led_dma, 25, true);
}

/* ---------------- Audio: UART nao bloqueante e retorno validado ---------------- */
static bool df_error, df_finished;
static uint8_t df_error_code;
static uint8_t df_rx[10];
static unsigned df_rx_n;
static uint64_t last_df_command;
static bool stop_pending;
static void df_send(uint8_t command, uint16_t param) {
    uint8_t p[10] = {0x7e, 0xff, 6, command, 0, (uint8_t)(param >> 8), (uint8_t)param, 0, 0, 0xef};
    uint16_t ck = (uint16_t)(0u - (p[1] + p[2] + p[3] + p[4] + p[5] + p[6]));
    p[7] = (uint8_t)(ck >> 8);
    p[8] = (uint8_t)ck;
    /* As transicoes ficam separadas >=120 ms. 10 bytes cabem na FIFO de 32. */
    last_df_command = time_us_64();
    uart_write_blocking(uart0, p, 10);
    uart_tx_wait_blocking(uart0);
}
static void df_poll(void) {
    while (uart_is_readable(uart0)) {
        uint8_t b = (uint8_t)uart_getc(uart0);
        if (df_rx_n == 0 && b != 0x7e)
            continue;
        df_rx[df_rx_n++] = b;
        if (df_rx_n < 10)
            continue;
        uint16_t ck =
            (uint16_t)(0u - (df_rx[1] + df_rx[2] + df_rx[3] + df_rx[4] + df_rx[5] + df_rx[6]));
        if (df_rx[0] == 0x7e && df_rx[1] == 0xff && df_rx[2] == 6 && df_rx[9] == 0xef &&
            df_rx[7] == (ck >> 8) && df_rx[8] == (ck & 255)) {
            if (df_rx[3] == 0x40) {
                df_error = true;
                df_error_code = df_rx[6];
            }
            if (df_rx[3] == 0x3b || (df_rx[3] == 0x3d && df_rx[6] == 1)) {
                if (df_rx[3] == 0x3b) {
                    df_error = true;
                    df_error_code = 0xfe;
                } else
                    df_finished = true;
            }
        }
        df_rx_n = 0;
    }
}
static uint last_hz;
static void buzzer(uint hz) {
    if (hz == last_hz)
        return;
    last_hz = hz;
    uint slice = pwm_gpio_to_slice_num(PIN_BUZZER);
    pwm_set_gpio_level(PIN_BUZZER, 0);
    if (hz) {
        pwm_set_wrap(slice, (uint16_t)(1000000u / hz - 1));
        pwm_set_counter(slice, 0);
        pwm_set_gpio_level(PIN_BUZZER, 1000000u / hz / 5);
    }
}
static void twinkle_audio(int64_t t) {
    uint hz = 0;
    for (unsigned i = 0; i < game.count; i++) {
        Note *e = &game.notes[i];
        if (t >= e->at && t < e->at + e->duration) {
            hz = e->hz;
            break;
        }
    }
    buzzer(hz);
}

/* ---------------- Interface e maquina de estados ---------------- */
typedef enum {
    MENU,
    SONGS,
    COUNTDOWN,
    WAIT_START,
    PLAY,
    WAIT_PAUSE,
    PAUSED,
    WAIT_RESUME,
    RESULT,
    CREDITS,
    ERROR_SCREEN
} State;
static State state = MENU;
static int menu_sel, song_sel;
static int32_t touch_offset = TOUCH_OFFSET_INITIAL_US, audio_offset = DF_BUSY_TO_AUDIO_US;
static uint64_t origin, countdown_end, command_at, next_ui, next_matrix, feedback_until;
static int64_t paused_at;
static uint32_t transition_seq;
static unsigned last_overflow;
static int feedback_result;
static char error_line[22];
static uint64_t busy_high_since;
static void feedback(int r, uint64_t now) {
    if (r) {
        feedback_result = r;
        feedback_until = now + 150000;
    }
}
static void set_error(const char *message) {
    capture_set(false);
    buzzer(0);
    gesture.active = false;
    snprintf(error_line, sizeof(error_line), "%s", message);
    state = ERROR_SCREEN;
    /* Uma falha de BUSY nao deve deixar a faixa continuar tocando. */
    if (song_sel == 1)
        stop_pending = true;
}
static int64_t song_time(uint64_t now) {
    if (state == PAUSED || state == WAIT_RESUME)
        return paused_at;
    return scaled_time((int64_t)now - (int64_t)origin);
}
static void start_round(uint64_t now) {
    load_game(song_sel, song_sel == 1);
    capture_set(false);
    qoverflow = 0;
    last_overflow = 0;
    df_error = false;
    df_finished = false;
    busy_high_since = 0;
    feedback_until = 0;
    countdown_end = now + 3000000;
    origin = countdown_end;
    paused_at = 0;
    if (song_sel == 1)
        stop_pending = true;
    state = COUNTDOWN;
}
static void finish_round(uint64_t now) {
    (void)now;
    capture_set(false);
    buzzer(0);
    expire_notes(game.end_us + game.late + CHORD_US + 1);
    if (song_sel == 1)
        stop_pending = true;
    state = RESULT;
    printf("\nRESULTADO: notas=%u acertos=%u perdidas=%u extras=%u pontos=%u max_combo=%u "
           "fila_perdida=%u\n",
           game.count, game.hits, game.misses, game.extras, game.points, game.max_combo, qoverflow);
}
static void abort_round(uint64_t now) {
    (void)now;
    capture_set(false);
    buzzer(0);
    if (song_sel == 1)
        stop_pending = true;
    state = SONGS;
}
static void begin_transition(State target, uint8_t cmd, uint64_t now) {
    bool level;
    uint64_t stamp;

    /* Guarda a sequencia antes do comando, para detectar a resposta do BUSY. */
    busy_snapshot(&level, &stamp, &transition_seq);
    (void)level;
    (void)stamp;

    /* Referencia anterior ao envio: nao descarta uma borda durante a UART. */
    command_at = now;
    state = target;

    /* WAIT_START envia 0x12, parametro 1: /MP3/0001.mp3. */
    df_send(cmd, target == WAIT_START ? 1 : 0);
}
static void process_inputs(uint64_t until) {
    Edge e;
    while (pop_edge(&e, until)) {
        int64_t t = scaled_time((int64_t)e.stamp - (int64_t)origin) - touch_offset;
        feedback(input_edge(e.sensor, e.down, t), until);
    }
    int64_t t = song_time(until) - touch_offset;
    feedback(input_tick(t), until);
    if (expire_notes(t))
        feedback(-1, until);
}
static void pause_request(uint64_t now) {
    if (state != PLAY || gesture.active)
        return; /* termina o gesto antes de pausar */
    if (song_sel == 0) {
        paused_at = song_time(now);
        state = PAUSED;
        capture_set(false);
        buzzer(0);
    } else if (now - last_df_command >= 120000)
        begin_transition(WAIT_PAUSE, 0x0e, now);
}
static bool pause_pending;
static uint64_t pause_requested_at;
static void update_game(uint64_t now) {
    bool busy;
    uint64_t stamp;
    uint32_t seq;
    busy_snapshot(&busy, &stamp, &seq);
    /* Leitura direta evita ficar preso a um nivel antigo caso uma IRQ seja perdida. */
    if (USE_DF_BUSY)
        busy = gpio_get(PIN_DF_BUSY);

    if (song_sel == 1 && df_error && (state >= COUNTDOWN && state <= WAIT_RESUME)) {
        char s[22];
        snprintf(s, sizeof(s), "DF ERRO %u", df_error_code);
        set_error(s);
        return;
    }
    if (state == COUNTDOWN) {
        /* A primeira nota de Brilha tambem admite a janela de antecipacao. */
        if (song_sel == 0 && now + (uint64_t)game.early >= countdown_end) {
            if (!capture)
                capture_set(true);
            process_inputs(now);
        }
        if (song_sel == 0 && now >= countdown_end) {
            state = PLAY;
            pause_pending = false;
        } else if (song_sel == 1 && now + DF_START_ESTIMATE_US >= countdown_end) {
            if (USE_DF_BUSY && !busy) {
                set_error("BUSY PRESO EM ZERO");
                return;
            }
            begin_transition(WAIT_START, 0x12, now);
        }
    }
    if (state == WAIT_START || state == WAIT_PAUSE || state == WAIT_RESUME) {
        State prev = state;
        bool desired = (state == WAIT_PAUSE);
        bool got;
        if (USE_DF_BUSY) {
            if (prev == WAIT_START || prev == WAIT_RESUME) {
                /* BUSY e ativo em nivel baixo: o nivel basta para confirmar a reproducao. */
                got = !busy;
            } else {
                /* Para pausa, mantemos a confirmacao por borda de subida. */
                got = (seq != transition_seq && stamp >= command_at && busy == desired);
            }
        } else {
            got = now >= command_at + (uint64_t)(prev == WAIT_START   ? DF_START_ESTIMATE_US
                                                 : prev == WAIT_PAUSE ? DF_PAUSE_ESTIMATE_US
                                                                      : DF_RESUME_ESTIMATE_US);
        }
        if (got) {
            uint64_t effective;
            if (!USE_DF_BUSY) {
                effective = command_at + (uint64_t)(prev == WAIT_START   ? DF_START_ESTIMATE_US
                                                    : prev == WAIT_PAUSE ? DF_PAUSE_ESTIMATE_US
                                                                         : DF_RESUME_ESTIMATE_US);
            } else if ((prev == WAIT_START || prev == WAIT_RESUME) &&
                       (seq == transition_seq || stamp < command_at)) {
                /* Se a borda nao entrou na IRQ, usa o instante em que lemos BUSY baixo. */
                effective = now;
            } else {
                effective = stamp;
            }
            /* Mesma correcao BUSY->audio nas tres transicoes; valor pode ser negativo. */
            int64_t adjusted = (int64_t)effective + audio_offset;
            if (adjusted < 0)
                adjusted = 0;
            if (prev == WAIT_START) {
                origin = (uint64_t)adjusted;
                state = PLAY;
                capture_set(true);
                pause_pending = false;
            } else if (prev == WAIT_PAUSE) {
                process_inputs(effective);
                feedback(gesture_finish(), now);
                paused_at = scaled_time(adjusted - (int64_t)origin);
                state = PAUSED;
                capture_set(false);
            } else {
                origin = (uint64_t)(adjusted - unscaled_time(paused_at));
                state = PLAY;
                capture_set(true);
            }
        } else {
            uint64_t timeout_us = (prev == WAIT_START)
                                      ? DF_START_TIMEOUT_US
                                      : DF_OTHER_TIMEOUT_US;
            if (now >= command_at && now - command_at > timeout_us) {
                printf("[DFPlayer] Timeout: estado=%d, BUSY=%u, seq=%lu, seq_ref=%lu\n",
                       (int)prev, (unsigned)busy, (unsigned long)seq,
                       (unsigned long)transition_seq);
                if (prev == WAIT_START)
                    set_error("TIMEOUT INICIO DF");
                else
                    set_error("DF/BUSY SEM RESPOSTA");
                return;
            }
        }
    }
    if (state == PLAY || state == WAIT_PAUSE) {
        process_inputs(now);
        if (qoverflow != last_overflow) {
            last_overflow = qoverflow;
            set_error("FILA DE TOQUE CHEIA");
            return;
        }
        int64_t t = song_time(now);
        if (song_sel == 0)
            twinkle_audio(t);
        if (song_sel == 1 && state == PLAY) {
            if (USE_DF_BUSY && busy) {
                if (!busy_high_since)
                    busy_high_since = now;
            } else
                busy_high_since = 0;
            if ((df_finished || (busy_high_since && now - busy_high_since > 100000)) &&
                t < game.end_us - 1500000) {
                set_error("AUDIO PAROU ANTES");
                return;
            }
        }
        if (t >= game.end_us) {
            finish_round(now);
            return;
        }
        if (pause_pending && state == PLAY && gesture.active &&
            now - pause_requested_at >= CHORD_US)
            feedback(gesture_finish(), now);
        if (pause_pending && state == PLAY && !gesture.active) {
            pause_request(now);
            if (state != PLAY)
                pause_pending = false;
        }
    }
}

typedef struct {
    bool raw, stable;
    uint64_t changed;
} Button;
static Button buttons[4];
static const uint8_t button_pins[4] = {PIN_A, PIN_B, PIN_C, PIN_JOY_SW};
static bool press(unsigned i, uint64_t now) {
    bool v = !gpio_get(button_pins[i]);
    if (v != buttons[i].raw) {
        buttons[i].raw = v;
        buttons[i].changed = now;
    }
    if (v != buttons[i].stable && now - buttons[i].changed >= 25000) {
        buttons[i].stable = v;
        return v;
    }
    return false;
}
static int joystick(uint64_t now) {
    static bool armed = true;
    static uint64_t next;
    if (now < next)
        return 0;
    next = now + 15000;
    adc_select_input(0);
    uint16_t v = adc_read();
    if (v > 1300 && v < 2800) {
        armed = true;
        return 0;
    }
    if (!armed)
        return 0;
    if (v < 900) {
        armed = false;
        return 1;
    }
    if (v > 3200) {
        armed = false;
        return -1;
    }
    return 0;
}
static void ui_actions(uint64_t now) {
    bool a = press(0, now), b = press(1, now);
    bool external = press(2, now), joy_click = press(3, now);
    bool c = external || joy_click;
    int move = joystick(now);
    if (state == MENU) {
        /* Mesma direcao do Projeto 1: ADC baixo seleciona o item superior. */
        if (move > 0) menu_sel = 0;
        if (move < 0) menu_sel = 1;
        if (a) state = menu_sel == 0 ? SONGS : CREDITS;
    } else if (state == SONGS) {
        if (move) {
            song_sel = move > 0 ? 0 : 1;
            load_game(song_sel, song_sel == 1);
        }
        if (b) state = MENU;
        else if (a) {
            pause_pending = false;
            start_round(now); // A joga direto, como no Projeto 1.
        }
    } else if (state == PLAY) {
        if (c && !pause_pending) {
            pause_pending = true;
            pause_requested_at = now;
        }
        if (b) abort_round(now);
    } else if (state == COUNTDOWN || state == WAIT_START ||
               state == WAIT_PAUSE || state == WAIT_RESUME) {
        if (b) abort_round(now);
    } else if (state == PAUSED) {
        if (b) abort_round(now);
        else if (c || a) {
            if (song_sel == 0) {
                origin = (uint64_t)((int64_t)now - unscaled_time(paused_at));
                state = PLAY;
                capture_set(true);
            } else if (now - last_df_command >= 120000)
                begin_transition(WAIT_RESUME, 0x0d, now);
        }
    } else if (state == RESULT) {
        if (b) state = SONGS;
        else if (a) {
            pause_pending = false;
            start_round(now);
        }
    } else if (state == CREDITS) {
        if (b) state = MENU;
    } else if (state == ERROR_SCREEN) {
        if (a || b) state = MENU;
    }
}
static void render_ui(uint64_t now) {
    if (oled_part >= 0)
        return;
    memset(oled_back, 0, sizeof(oled_back));
    char s[64];
    if (state == MENU) {
        oled_text_xy(36, 2, "BITHERO");
        oled_text_xy(10, menu_sel == 0 ? 20 : 35, ">");
        oled_text_xy(30, 20, "MUSICA");
        oled_text_xy(30, 35, "CREDITOS");
        oled_text_xy(8, 53, "A: SELECIONAR");
    } else if (state == SONGS) {
        oled_text_xy(38, 4, "MUSICA");
        oled_text_xy(2, song_sel == 0 ? 20 : 35, ">");
        oled_text_xy(14, 20, "BRILHA BRILHA");
        oled_text_xy(14, 35, "AWAKEN");
        oled_text_xy(0, 53, "A:JOGAR B:VOLTAR");
    } else if (state == COUNTDOWN) {
        int64_t left = (int64_t)countdown_end - (int64_t)now;
        snprintf(s, sizeof(s), "PREPARE: %lld", (long long)((left + 999999) / 1000000));
        oled_text(3, s);
        oled_text(5, "SOLTE OS SENSORES");
    } else if (state == WAIT_START || state == WAIT_PAUSE || state == WAIT_RESUME) {
        oled_text(3, state == WAIT_START   ? "INICIANDO AUDIO"
                     : state == WAIT_PAUSE ? "PAUSANDO AUDIO"
                                           : "RETOMANDO AUDIO");
        oled_text(5, USE_DF_BUSY ? "AGUARDANDO BUSY" : "USANDO ESTIMATIVA");
    } else if (state == PAUSED) {
        oled_text(2, "JOGO PAUSADO");
        oled_text(4, "C OU A: CONTINUAR");
        oled_text(5, "B: VOLTAR AO MENU");
        oled_text(7, "SOLTE ANTES DE VOLTAR");
    } else if (state == PLAY) {
        oled_text(1, song_sel ? "AWAKEN" : "BRILHA BRILHA");
        snprintf(s, sizeof(s), "PONTOS %u COMBO %u", game.points, game.combo);
        oled_text(2, s);
        snprintf(s, sizeof(s), "ACERTOS %u/%u", game.hits, game.count);
        oled_text(3, s);
        snprintf(s, sizeof(s), "FALHAS %u EXTRAS %u", game.misses, game.extras);
        oled_text(4, s);
        int64_t t = song_time(now);
        if (t < 0)
            t = 0;
        snprintf(s, sizeof(s), "TEMPO %lld/%lld S", (long long)(t / 1000000),
                 (long long)(game.end_us / 1000000));
        oled_text(5, s);
        oled_text(6, now < feedback_until ? (feedback_result > 0 ? "ACERTO" : "ERRO")
                                          : "C: PAUSA B: SAIR");
    } else if (state == RESULT) {
        // Tela final: exibe somente acertos em porcentagem, pontos e perdidas.
        unsigned pc = (game.count > 0)
                          ? (100u * game.hits / game.count)
                          : 0u;

        snprintf(s, sizeof(s), "ACERTOS: %u/%u %u%%",
            game.hits, game.count, pc);
        oled_text(1, s);

        snprintf(s, sizeof(s), "PONTOS: %u", game.points);
        oled_text(3, s);

        snprintf(s, sizeof(s), "PERDIDAS: %u", game.misses);
        oled_text(5, s);
        oled_text(7, "A: JOGAR B: VOLTAR");
    } else if (state == CREDITS) {
        oled_text_xy(30, 4, "CREDITOS");
        oled_text_xy(7, 22, "GIOVANNA OGATA");
        oled_text_xy(22, 35, "HIAGO PAES");
        oled_text_xy(28, 54, "B: VOLTAR");
    } else if (state == ERROR_SCREEN) {
        oled_text(2, "VERIFIQUE A MONTAGEM");
        oled_text(3, error_line);
        oled_text(5, "SD /MP3/0001.MP3");
        oled_text(6, "BUSY GP18 TX0 RX1");
        oled_text(7, "A OU B: MENU");
    }
    oled_commit();
}
static void hardware_init(void) {
    stdio_init_all();
    for (unsigned i = 0; i < 3; i++) {
        gpio_init(touch_pins[i]);
        gpio_set_dir(touch_pins[i], GPIO_IN);
        if (TOUCH_ACTIVE_HIGH)
            gpio_pull_down(touch_pins[i]);
        else
            gpio_pull_up(touch_pins[i]);
    }
    for (unsigned i = 0; i < 4; i++) {
        gpio_init(button_pins[i]);
        gpio_set_dir(button_pins[i], GPIO_IN);
        gpio_pull_up(button_pins[i]);
    }
    const uint8_t rgb[] = {PIN_RGB_R, PIN_RGB_G, PIN_RGB_B};
    for (unsigned i = 0; i < 3; i++) {
        gpio_init(rgb[i]);
        gpio_set_dir(rgb[i], GPIO_OUT);
        gpio_put(rgb[i], 0);
    }
    gpio_init(PIN_DF_BUSY);
    gpio_set_dir(PIN_DF_BUSY, GPIO_IN);
    gpio_pull_up(PIN_DF_BUSY);
    busy_level = gpio_get(PIN_DF_BUSY);
    gpio_set_irq_enabled_with_callback(PIN_TOUCH_BLUE, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL,
                                       true, gpio_irq);
    gpio_set_irq_enabled(PIN_TOUCH_GREEN, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true);
    gpio_set_irq_enabled(PIN_TOUCH_RED, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true);
    if (USE_DF_BUSY)
        gpio_set_irq_enabled(PIN_DF_BUSY, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true);
    adc_init();
    adc_gpio_init(PIN_JOY_Y);
    gpio_set_function(PIN_BUZZER, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(PIN_BUZZER);
    pwm_set_clkdiv(slice, (float)clock_get_hz(clk_sys) / 1000000.f);
    pwm_set_gpio_level(PIN_BUZZER, 0);
    pwm_set_enabled(slice, true);
    uart_init(uart0, 9600);
    uart_set_format(uart0, 8, 1, UART_PARITY_NONE);
    uart_set_hw_flow(uart0, false, false);
    gpio_set_function(PIN_DF_TX, GPIO_FUNC_UART);
    gpio_set_function(PIN_DF_RX, GPIO_FUNC_UART);
    matrix_init();
    oled_init();
    memset(oled_back, 0, sizeof(oled_back));
    oled_text(2, "INICIANDO BITHERO");
    oled_text(4, "NAO TOQUE NOS SENSORES");
    oled_commit();
    uint64_t ready = time_us_64() + 4000000;
    while (time_us_64() < ready) {
        oled_step();
        df_poll();
        sleep_ms(1);
    }
    df_send(0x06, DF_VOLUME);
    sleep_ms(500);
    df_send(0x16, 0);
    sleep_ms(150);
    df_error = false;
    df_finished = false;
    printf("BitHero: azul GP17, verde GP16, vermelho GP14. BUSY=%d.\n", USE_DF_BUSY);
    printf("Awaken: comando DFPlayer 0x12, faixa 1 (/MP3/0001.mp3).\n");
    printf("Timeout de inicio: %llu ms.\n", (unsigned long long)(DF_START_TIMEOUT_US / 1000));
    printf("Sem garantia de sincronismo acustico antes da calibracao na placa.\n");
}
int main(void) {
    hardware_init();
    load_game(0, false);
    while (true) {
        uint64_t now = time_us_64();
        df_poll();
        if (stop_pending && now - last_df_command >= 120000) {
            df_send(0x16, 0);
            stop_pending = false;
        }
        ui_actions(now);
        update_game(now);
        bool active = state == COUNTDOWN || state == WAIT_START || state == PLAY ||
                      state == WAIT_PAUSE || state == PAUSED || state == WAIT_RESUME;
        if (now >= next_matrix) {
            matrix_draw(song_time(now), active);
            next_matrix = now + 10000;
        }
        if (now >= next_ui && oled_part < 0) {
            render_ui(now);
            next_ui = now + 150000;
        }
        oled_step();
        bool flash = active && now < feedback_until;
        gpio_put(PIN_RGB_R, flash && feedback_result < 0);
        gpio_put(PIN_RGB_G, flash && feedback_result > 0);
        gpio_put(PIN_RGB_B, state == PAUSED);
        sleep_us(200);
    }
}
#endif