/* BitHero - Projeto 3
 * Facil: Brilha Brilha (/MP3/0001.mp3).
 * Medio: Ode to Joy (/MP3/0002.mp3).
 * Dificil: Mozart (/MP3/0003.mp3).
 * Audio reproduzido pelo DFPlayer Mini.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Configuracao */
#ifndef USE_DF_BUSY
#define USE_DF_BUSY 1 /* 1: usa BUSY no GP18; 0: usa estimativa. */
#endif
#define PIN_TOUCH_BLUE 17 
#define PIN_TOUCH_GREEN 16
#define PIN_TOUCH_RED 14
#define PIN_TOUCH_YELLOW 15
#define TOUCH_ACTIVE_HIGH 1 /* TTP223 em modo momentaneo. */
#define PIN_A 5
#define PIN_B 6
#define PIN_C 10      
#define PIN_JOY_SW 22 /* Clique do joystick pausa/retoma. */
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
#define DF_START_ESTIMATE_US 42752 /* Latencia media de inicio do DFPlayer. */
#define DF_PAUSE_ESTIMATE_US 42752 /* Estimativa de transicao do DFPlayer. */
#define DF_RESUME_ESTIMATE_US 42752
#define DF_START_TIMEOUT_US 5000000ULL /* Timeout de inicio do DFPlayer. */
#define DF_OTHER_TIMEOUT_US 2500000ULL /* Timeout de pausa/retomada. */
#define DF_BUSY_TO_AUDIO_US 0     /* Offset entre BUSY e inicio acustico. */
#define TOUCH_OFFSET_INITIAL_US 0 /* Offset inicial dos sensores. */
#define AUDIO_RATE_PPM 0          /* Ajuste fino da base de tempo. */
#define RELEASE_FILTER_US 30000
#define CHORD_US 90000  /* Janela maxima entre sensores do acorde. */
#define FALL_US 1600000
#define ODE_FALL_US 2200000 /* Queda visual do nivel Medio. */
#define HARD_FALL_US 1800000 /* Queda visual do nivel Dificil. */
#define MAX_NOTES 256
#define QSIZE 128
#define BIT_BLUE 1
#define BIT_GREEN 2
#define BIT_RED 4
#define BIT_YELLOW 8
#define N_TOUCH 4

typedef struct {
    uint32_t ms;
    uint8_t mask;
} Beat;
static const Beat ode_to_joy[] = {
    /* Ode to Joy: C=azul, D=verde, E=vermelho,
 * F=azul+verde e G=verde+vermelho. */
    {100, 4},     {957, 4},     {1814, 3},     {2671, 6},     {3529, 6},     {4386, 3},
    {5243, 4},     {6100, 2},     {6957, 1},     {7814, 1},     {8671, 2},     {9529, 4},
    {10386, 4},     {11671, 2},     {12100, 2},     {13814, 4},     {14671, 4},     {15529, 3},
    {16386, 6},     {17243, 6},     {18100, 3},     {18957, 4},     {19814, 2},     {20671, 1},
    {21529, 1},     {22386, 2},     {23243, 4},     {24100, 2},     {25386, 1},     {25814, 1},
    {27529, 2},     {28386, 2},     {29243, 4},     {30100, 1},     {30957, 2},     {31814, 4},
    {32243, 3},     {32671, 4},     {33529, 1},     {34386, 2},     {35243, 4},     {35671, 3},
    {36100, 4},     {36957, 2},     {37814, 1},     {38671, 2},     {39529, 6},     {41243, 4},
    {42100, 4},     {42957, 3},     {43814, 6},     {44671, 6},     {45529, 3},     {46386, 4},
    {47243, 2},     {48100, 1},     {48957, 1},     {49814, 2},     {50671, 4},     {51529, 2},
    {52814, 1},     {53243, 1}, 
};
static const Beat twinkle_mp3[] = {
    /* Brilha Brilha: C/F=azul, D/G=verde e E/A=vermelho. */
    {29, 1},     {749, 1},     {1469, 2},     {2188, 2},     {2897, 4},     {3605, 4},
    {4319, 2},     {5741, 1},     {6461, 1},     {7175, 4},     {7895, 4},     {8609, 2},
    {9317, 2},     {10031, 1},     {11471, 2},     {12185, 2},     {12893, 1},     {13607, 1},
    {14321, 4},     {15029, 4},     {15749, 2},     {17177, 2},     {17897, 2},     {18605, 1},
    {19319, 1},     {20039, 4},     {20753, 4},     {21461, 2},     {22895, 1},     {23615, 1},
    {24323, 2},     {25037, 2},     {25751, 4},     {26465, 4},     {27173, 2},     {28607, 1},
    {29327, 1},     {30041, 4},     {30749, 4},     {31463, 2},     {32177, 2},     {32897, 1},

};
static const Beat nachtmusik[] = {
    /* Mozart: G=azul, A=verde, B=vermelho, C=amarelo,
 * D=azul+verde, E=verde+vermelho e F#=vermelho+amarelo. */
    {77, BIT_BLUE},     {386, BIT_BLUE | BIT_GREEN},     {967, BIT_BLUE},     {1470, BIT_BLUE | BIT_GREEN},
    {2708, BIT_BLUE},     {3328, BIT_BLUE | BIT_GREEN},     {3676, BIT_BLUE},     {4335, BIT_RED},
    {5844, BIT_BLUE | BIT_GREEN},     {6926, BIT_YELLOW},     {7431, BIT_GREEN},     {8553, BIT_YELLOW},
    {8940, BIT_GREEN},     {9250, BIT_YELLOW},     {9637, BIT_GREEN},     {9947, BIT_RED | BIT_YELLOW},
    {10255, BIT_GREEN},     {11765, BIT_BLUE | BIT_GREEN},     {12344, BIT_BLUE},     {13004, BIT_BLUE},
    {13390, BIT_RED},     {13777, BIT_GREEN},     {14125, BIT_BLUE},     {14666, BIT_BLUE},
    {15093, BIT_RED | BIT_YELLOW},     {15597, BIT_RED | BIT_YELLOW},     {16060, BIT_GREEN},     {16525, BIT_YELLOW},
    {16912, BIT_RED | BIT_YELLOW},     {17298, BIT_GREEN},     {17686, BIT_BLUE},     {18072, BIT_BLUE},
    {18458, BIT_RED},     {18845, BIT_GREEN},     {19231, BIT_BLUE},     {19619, BIT_BLUE},
    {20005, BIT_RED | BIT_YELLOW},     {20392, BIT_RED | BIT_YELLOW},     {20778, BIT_GREEN},     {21164, BIT_YELLOW},
    {21552, BIT_RED | BIT_YELLOW},     {21938, BIT_BLUE},     {22325, BIT_BLUE},     {22712, BIT_RED | BIT_YELLOW},
    {23099, BIT_GREEN | BIT_RED},     {23485, BIT_RED | BIT_YELLOW},     {23871, BIT_BLUE},     {24258, BIT_BLUE},
    {24645, BIT_GREEN},     {25032, BIT_BLUE},     {25418, BIT_GREEN},     {25806, BIT_RED},
    {26192, BIT_RED},     {26578, BIT_YELLOW},     {26965, BIT_RED},     {27351, BIT_YELLOW},
    {27739, BIT_BLUE | BIT_GREEN},     {28125, BIT_BLUE | BIT_GREEN},     {28512, BIT_GREEN | BIT_RED},     {28898, BIT_YELLOW},
    {29285, BIT_YELLOW},     {29672, BIT_RED},     {30058, BIT_RED},     {30445, BIT_GREEN},
    {30832, BIT_GREEN},     {31219, BIT_BLUE},     {31605, BIT_RED | BIT_YELLOW},     {31991, BIT_GREEN | BIT_RED},
    {32379, BIT_RED | BIT_YELLOW},     {32765, BIT_BLUE},     {33152, BIT_GREEN},     {33538, BIT_RED},
    {42494, BIT_BLUE | BIT_GREEN},     {45627, BIT_GREEN | BIT_RED},     {46168, BIT_BLUE | BIT_GREEN},     {46788, BIT_YELLOW},
    {47175, BIT_YELLOW},     {47795, BIT_YELLOW},     {48182, BIT_YELLOW},     {48568, BIT_RED},
    {49342, BIT_RED},     {49730, BIT_RED}, };

typedef struct {
    int64_t at;
    uint32_t duration;
    uint16_t hz;
    uint8_t mask, status; /* Estado da nota. */
} Note;
typedef struct {
    Note notes[MAX_NOTES];
    unsigned count, hits, misses, extras, combo, max_combo, points;
    unsigned corrected, correction_attempts;
    int64_t error_sum, early, late, end_us, fall_us;
    uint8_t level; /* 0=Facil, 1=Medio, 2=Dificil. */
} Game;
static Game game;
static int correction_idx = -1;
static bool correction_ready;
/* Congela a matriz durante a pausa. */
static int64_t correction_display_at;

static void correction_begin(unsigned index) {
    if (correction_idx >= 0)
        return;
    correction_idx = (int)index;
    correction_ready = false;
    game.notes[index].status = 2;
    game.misses++;
    game.combo = 0;
}

static unsigned bits(uint8_t m) {
    unsigned n = 0;
    for (; m; m >>= 1)
        n += m & 1;
    return n;
}
static uint8_t single_mask(uint8_t mask, unsigned index) {
    unsigned select = index % bits(mask);
    for (unsigned i = 0; i < N_TOUCH; i++)
        if (mask & (1u << i)) {
            if (select == 0)
                return (uint8_t)(1u << i);
            select--;
        }
    return BIT_BLUE;
}
static void load_game(int song, int level) {
    memset(&game, 0, sizeof(game));
    correction_idx = -1;
    correction_ready = false;
    game.level = (uint8_t)level;

    if (song == 0) {
        /* Facil: notas individuais. */
        game.fall_us = FALL_US;
        game.early = 250000;
        game.late = 400000;
        game.count = sizeof(twinkle_mp3) / sizeof(twinkle_mp3[0]);
        for (unsigned i = 0; i < game.count; i++)
            game.notes[i] = (Note){(int64_t)twinkle_mp3[i].ms * 1000, 0, 0,
                                   twinkle_mp3[i].mask, 0};
        game.end_us = 34173000;
    } else if (song == 1) {
        /* Medio: notas simples e combinacoes de dois. */
        game.fall_us = ODE_FALL_US;
        game.early = 220000;
        game.late = 320000;
        game.count = sizeof(ode_to_joy) / sizeof(ode_to_joy[0]);
        for (unsigned i = 0; i < game.count; i++)
            game.notes[i] = (Note){(int64_t)ode_to_joy[i].ms * 1000, 0, 0,
                                   ode_to_joy[i].mask, 0};
        game.end_us = 55115000;
    } else {
        /* Dificil: quatro sensores e combinacoes de dois. */
        game.fall_us = HARD_FALL_US;
        game.early = 160000;
        game.late = 220000;
        game.count = sizeof(nachtmusik) / sizeof(nachtmusik[0]);
        for (unsigned i = 0; i < game.count; i++)
            game.notes[i] = (Note){(int64_t)nachtmusik[i].ms * 1000, 0, 0,
                                   nachtmusik[i].mask, 0};
        game.end_us = 42893061;
    }
}
static int judge(uint8_t mask, const int64_t times[N_TOUCH], bool overlap, bool duplicate) {
    /* Durante a pausa, valida apenas o gesto. */
    if (correction_idx >= 0) {
        if (correction_ready || !mask)
            return 0;
        game.correction_attempts++;
        Note *e = &game.notes[correction_idx];
        int64_t first = INT64_MAX, last = INT64_MIN;
        for (unsigned j = 0; j < N_TOUCH; j++)
            if (mask & (1u << j)) {
                if (times[j] < first) first = times[j];
                if (times[j] > last) last = times[j];
            }
        if (mask != e->mask || duplicate || (bits(mask) > 1 && !overlap) ||
            last - first > CHORD_US)
            return -1;
        e->status = 3;
        correction_ready = true;
        game.corrected++;
        return 1; /* Retoma sem alterar a pontuacao. */
    }
    /* Cada acorde vale uma nota. */
    int64_t sum = 0;
    unsigned n = bits(mask);
    if (!n)
        return 0;
    for (unsigned j = 0; j < N_TOUCH; j++)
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
        /* Seleciona a proxima nota pendente. */
        for (unsigned i = 0; i < game.count; i++)
            if (!game.notes[i].status) {
                correction_begin(i);
                break;
            }
        return -1;
    }
    Note *e = &game.notes[idx];
    bool ok = (mask == e->mask) && !duplicate && (n == 1 || overlap);
    int64_t maxerr = 0, totalerr = 0;
    for (unsigned j = 0; j < N_TOUCH; j++)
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
    correction_begin((unsigned)idx);
    return -1;
}
static unsigned expire_notes(int64_t now) {
    if (correction_idx >= 0)
        return 0; /* Congela a expiracao durante a pausa. */
    for (unsigned i = 0; i < game.count; i++) {
        Note *e = &game.notes[i];
        /* Aguarda o fechamento do gesto. */
        if (!e->status && now > e->at + game.late + CHORD_US) {
            correction_begin(i);
            return 1;
        }
    }
    return 0;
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
    int64_t start, times[N_TOUCH];
} Gesture;
static Gesture gesture;
static uint8_t held, blocked;
static int64_t released[N_TOUCH];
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
    for (unsigned i = 0; i < N_TOUCH; i++)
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
    /* Exige sobreposicao dos sensores do acorde. */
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
/* Programa PIO incorporado. */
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

/* Captura de entradas */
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
static const uint8_t touch_pins[N_TOUCH] = {PIN_TOUCH_BLUE, PIN_TOUCH_GREEN, PIN_TOUCH_RED, PIN_TOUCH_YELLOW};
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
    for (unsigned j = 0; j < N_TOUCH; j++)
        if (gpio == touch_pins[j]) {
            /* Captura bordas de subida e descida. */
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
    for (unsigned i = 0; i < N_TOUCH; i++)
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

/* OLED */
static uint8_t oled_back[1024], oled_front[1024];
static int oled_part = -1;
static bool oled_ok;
/* Fonte 5x7. */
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

/* Matriz de LEDs */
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

    /* Quarto sensor: amarelo. */
    unsigned r = ((mask & BIT_RED) || (mask & BIT_YELLOW)) ? strength : 0;
    unsigned g = ((mask & BIT_GREEN) || (mask & BIT_YELLOW)) ? strength : 0;
    unsigned b = (mask & BIT_BLUE) ? strength : 0;
    led_frame[i] |= (g << 24) | (r << 16) | (b << 8);
}
static void matrix_draw(int64_t t, bool show_notes) {
    if (dma_channel_is_busy(led_dma))
        return;
    memset(led_frame, 0, sizeof(led_frame));
    if (show_notes && correction_idx >= 0)
        t = correction_display_at;

    unsigned sensors = game.level == 2 ? 4 : 3;
    int cols[4];

    if (game.level == 0) {
        cols[0] = 0; cols[1] = 2; cols[2] = 4; cols[3] = 3;
    } else {
        cols[0] = 0; cols[1] = 1; cols[2] = 2; cols[3] = 3;
    }

    for (unsigned j = 0; j < sensors; j++)
        pixel(cols[j], 4, (uint8_t)(1u << j), 3);

    /* Coluna 4 indica combinacoes. */
    if (game.level >= 1)
        pixel(4, 4, game.level == 2 ? 15 : 7, 2);

    if (show_notes)
        for (unsigned i = 0; i < game.count; i++) {
            Note *e = &game.notes[i];
            int64_t rest = e->at - t;
            bool target = (int)i == correction_idx;
            if (!target && (e->status || rest < -game.late))
                continue;
            int row = target ? 4 : note_row(rest);
            if (row < 0)
                continue;

            for (unsigned j = 0; j < sensors; j++)
                if (e->mask & (1u << j))
                    pixel(cols[j], row, (uint8_t)(1u << j), 35);

            if (game.level >= 1 && bits(e->mask) > 1)
                pixel(4, row, e->mask, 25);
        }

    if (!show_notes)
        for (unsigned j = 0; j < sensors; j++)
            if (touch_levels() & (1u << j))
                pixel(cols[j], 2, (uint8_t)(1u << j), 35);

    dma_channel_set_read_addr(led_dma, led_frame, false);
    dma_channel_set_trans_count(led_dma, 25, true);
}

/* DFPlayer Mini */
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
    /* Intervalo minimo de 120 ms entre comandos. */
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
            if (df_rx[3] == 0x3b || df_rx[3] == 0x3d) {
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

/* Interface e estados */
typedef enum {
    MENU,
    LEVELS,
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
static int menu_sel, level_sel, song_sel;
static int32_t touch_offset = TOUCH_OFFSET_INITIAL_US, audio_offset = DF_BUSY_TO_AUDIO_US;
static uint64_t origin, countdown_end, command_at, next_ui, next_matrix, feedback_until;
static int64_t paused_at;
static bool correction_pausing, correction_release_required;
static uint64_t correction_released_since;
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
    correction_idx = -1;
    correction_ready = correction_pausing = false;
    snprintf(error_line, sizeof(error_line), "%s", message);
    state = ERROR_SCREEN;
    /* Interrompe o audio em falha de BUSY. */
    stop_pending = true;
}
static int64_t song_time(uint64_t now) {
    if (state == PAUSED || state == WAIT_RESUME)
        return paused_at;
    return scaled_time((int64_t)now - (int64_t)origin);
}
static void start_round(uint64_t now) {
    load_game(song_sel, level_sel);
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
    correction_pausing = correction_release_required = false;
    correction_released_since = 0;
    stop_pending = true;
    state = COUNTDOWN;
}
static void finish_round(uint64_t now) {
    (void)now;
    capture_set(false);
    buzzer(0);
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
    correction_idx = -1;
    correction_ready = correction_pausing = false;
    stop_pending = true;
    state = SONGS;
}
static void begin_transition(State target, uint8_t cmd, uint64_t now) {
    bool level;
    uint64_t stamp;

    /* Salva o estado do BUSY antes do comando. */
    busy_snapshot(&level, &stamp, &transition_seq);
    (void)level;
    (void)stamp;

    /* Preserva bordas ocorridas durante o envio UART. */
    (void)now;
    command_at = time_us_64(); /* Instante do envio UART. */
    state = target;

    /* 0x12 inicia a faixa selecionada. */
    uint16_t track = (uint16_t)(song_sel + 1);
    df_send(cmd, target == WAIT_START ? track : 0);
}
static void process_inputs(uint64_t until) {
    if (correction_idx >= 0)
        return;
    Edge e;
    while (pop_edge(&e, until)) {
        int64_t t = scaled_time((int64_t)e.stamp - (int64_t)origin) - touch_offset;
        feedback(input_edge(e.sensor, e.down, t), until);
        if (correction_idx >= 0)
            return; /* Para no primeiro erro. */
    }
    int64_t t = song_time(until) - touch_offset;
    feedback(input_tick(t), until);
    if (correction_idx >= 0)
        return;
    if (expire_notes(t))
        feedback(-1, until);
}
static void pause_request(uint64_t now) {
    if ((state != PLAY && !(state == COUNTDOWN && correction_idx >= 0)) || gesture.active)
        return; /* Finaliza o gesto antes da pausa. */
    if (now - last_df_command >= 120000)
        begin_transition(WAIT_PAUSE, 0x0e, now);
}
static bool pause_pending;
static uint64_t pause_requested_at;

static void correction_arm(void) {
    capture_set(false);
    correction_release_required = true;
    correction_released_since = 0;
    next_ui = next_matrix = 0;
}
static void correction_pause(uint64_t now) {
    if (!correction_pausing) {
        correction_pausing = true;
        correction_display_at = song_time(now);
        capture_set(false);
        pause_pending = false;
        next_ui = next_matrix = 0;
    }
    pause_request(now);
    if (state == PAUSED)
        correction_arm();
}
static void correction_process(uint64_t now) {
    if (correction_ready)
        return;
    if (correction_release_required) {
        /* Exige liberacao dos sensores por 30 ms. */
        if (touch_levels()) {
            correction_released_since = 0;
        } else if (!correction_released_since) {
            correction_released_since = now;
        } else if (now - correction_released_since >= RELEASE_FILTER_US) {
            capture_set(true);
            correction_release_required = false;
        }
        return;
    }
    /* Usa tempo fisico para formar acordes durante a pausa. */
    Edge e;
    int result = 0;
    while (pop_edge(&e, now)) {
        result = input_edge(e.sensor, e.down, (int64_t)e.stamp);
        if (result)
            break;
    }
    if (!result)
        result = input_tick((int64_t)now);
    if (result) {
        feedback(result, now);
        correction_arm();
    }
}
static void resume_request(uint64_t now) {
    if (now - last_df_command >= 120000) {
        capture_set(false);
        begin_transition(WAIT_RESUME, 0x0d, now);
    }
}
static void update_game(uint64_t now) {
    bool busy;
    uint64_t stamp;
    uint32_t seq;
    busy_snapshot(&busy, &stamp, &seq);
    /* Confere o nivel atual do BUSY. */
    if (USE_DF_BUSY)
        busy = gpio_get(PIN_DF_BUSY);

    if (df_error && (state >= COUNTDOWN && state <= WAIT_RESUME)) {
        char s[22];
        snprintf(s, sizeof(s), "DF ERRO %u", df_error_code);
        set_error(s);
        return;
    }
    if (state == COUNTDOWN) {
        /* Antecipa o PLAY pela latencia do DFPlayer. */
        if (now + DF_START_ESTIMATE_US >= countdown_end) {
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
                /* BUSY baixo confirma reproducao. */
                got = !busy;
            } else {
                /* BUSY alto confirma pausa. */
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
                /* Usa a leitura direta como fallback. */
                effective = now;
            } else {
                effective = stamp;
            }
            /* Aplica o offset BUSY->audio. */
            int64_t adjusted = (int64_t)effective + audio_offset;
            if (adjusted < 0)
                adjusted = 0;
            if (prev == WAIT_START) {
                origin = (uint64_t)adjusted;
                state = PLAY;
                capture_set(true);
                pause_pending = false;
            } else if (prev == WAIT_PAUSE) {
                if (correction_idx < 0) {
                    process_inputs(effective);
                    if (correction_idx < 0)
                        feedback(gesture_finish(), now);
                }
                paused_at = scaled_time(adjusted - (int64_t)origin);
                state = PAUSED;
                capture_set(false);
                if (correction_idx >= 0) {
                    if (!correction_pausing) {
                        correction_pausing = true;
                        correction_display_at = paused_at;
                    }
                    correction_arm();
                }
            } else {
                origin = (uint64_t)(adjusted - unscaled_time(paused_at));
                correction_idx = -1;
                correction_ready = correction_pausing = false;
                busy_high_since = 0;
                state = PLAY;
                capture_set(true);
                next_ui = next_matrix = 0;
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
    if (state == PAUSED && correction_idx >= 0) {
        correction_process(now);
        if (qoverflow != last_overflow) {
            set_error("FILA DE TOQUE CHEIA");
            return;
        }
        if (correction_ready)
            resume_request(now);
        return;
    }
    if (state == PLAY || state == WAIT_PAUSE) {
        process_inputs(now);
        if (qoverflow != last_overflow) {
            last_overflow = qoverflow;
            set_error("FILA DE TOQUE CHEIA");
            return;
        }
        if (correction_idx >= 0) {
            correction_pause(now);
            return;
        }
        int64_t t = song_time(now);
        if (state == PLAY) {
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
        if (correction_idx >= 0) {
            correction_pause(now);
            return;
        }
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
        if (move > 0) menu_sel = 0;
        if (move < 0) menu_sel = 1;
        if (a) state = menu_sel == 0 ? LEVELS : CREDITS;
    } else if (state == LEVELS) {
        /* Um movimento altera um nivel. */
        if (move > 0 && level_sel > 0) {
            level_sel--;
            next_ui = 0;
        }
        if (move < 0 && level_sel < 2) {
            level_sel++;
            next_ui = 0;
        }

        if (b) {
            state = MENU;
        } else if (a) {
            /* Cada nivel seleciona sua faixa. */
            song_sel = level_sel;
            load_game(song_sel, level_sel);
            state = SONGS;
            next_ui = 0;
        }
    } else if (state == SONGS) {
        if (b) state = LEVELS;
        else if (a) {
            pause_pending = false;
            start_round(now);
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
        else if (correction_idx < 0 && (c || a))
            resume_request(now);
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
        oled_text_xy(30, 20, "JOGAR");
        oled_text_xy(30, 35, "CREDITOS");
        oled_text_xy(8, 53, "A: SELECIONAR");
    } else if (state == LEVELS) {
        oled_text_xy(25, 2, "DIFICULDADE");
        oled_text_xy(10, level_sel == 0 ? 18 : level_sel == 1 ? 31 : 44, ">");
        oled_text_xy(30, 18, "FACIL");
        oled_text_xy(30, 31, "MEDIO");
        oled_text_xy(30, 44, "DIFICIL");
        oled_text_xy(0, 55, "A:OK B:VOLTAR");
    } else if (state == SONGS) {
        oled_text_xy(38, 4, "MUSICA");
        oled_text_xy(12, 24, song_sel == 0 ? "BRILHA BRILHA" : song_sel == 1 ? "ODE TO JOY" : "MOZART");
        oled_text_xy(0, 53, "A:JOGAR B:NIVEL");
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
        if (correction_idx >= 0) {
            oled_text(1, "CORRIJA A NOTA");
            uint8_t m = game.notes[correction_idx].mask;
            snprintf(s, sizeof(s), "%s%s%s%s",
                     (m & BIT_BLUE) ? "AZUL " : "",
                     (m & BIT_GREEN) ? "VERDE " : "",
                     (m & BIT_RED) ? "VERMELHO " : "",
                     (m & BIT_YELLOW) ? "AMARELO" : "");
            oled_text(3, s);
            oled_text(5, correction_ready ? "RETOMANDO..." :
                         correction_release_required ? "SOLTE OS SENSORES" : "TOQUE A COMBINACAO");
            oled_text(7, "B: SAIR");
        } else {
            oled_text(2, "JOGO PAUSADO");
            oled_text(4, "C OU A: CONTINUAR");
            oled_text(5, "B: VOLTAR AO MENU");
            oled_text(7, "SOLTE ANTES DE VOLTAR");
        }
    } else if (state == PLAY) {
        oled_text(1, song_sel == 0 ? "BRILHA BRILHA" : song_sel == 1 ? "ODE TO JOY" : "MOZART");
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
// Resultado final.
        unsigned pc = (game.count > 0)
                          ? (100u * game.hits / game.count)
                          : 0u;

        snprintf(s, sizeof(s), "ACERTOS: %u/%u %u%%",
            game.hits, game.count, pc);
        oled_text(1, s);

        snprintf(s, sizeof(s), "PONTOS: %u", game.points);
        oled_text(3, s);

        snprintf(s, sizeof(s), "FALHAS: %u", game.misses);
        oled_text(5, s);
        snprintf(s, sizeof(s), "CORRIGIDAS: %u", game.corrected);
        oled_text(6, s);
        oled_text(7, "A: JOGAR B: VOLTAR");
    } else if (state == CREDITS) {
        oled_text_xy(30, 4, "CREDITOS");
        oled_text_xy(7, 22, "GIOVANNA OGATA");
        oled_text_xy(22, 35, "HIAGO PAES");
        oled_text_xy(28, 54, "B: VOLTAR");
    } else if (state == ERROR_SCREEN) {
        oled_text(2, "VERIFIQUE A MONTAGEM");
        oled_text(3, error_line);
        oled_text(5, "SD 0001 E 0002 MP3");
        oled_text(6, "BUSY GP18 TX0 RX1");
        oled_text(7, "A OU B: MENU");
    }
    oled_commit();
}
static void hardware_init(void) {
    stdio_init_all();
    for (unsigned i = 0; i < N_TOUCH; i++) {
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
    gpio_set_irq_enabled(PIN_TOUCH_YELLOW, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true);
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
    printf("BitHero: azul GP17, verde GP16, vermelho GP14, amarelo GP15. BUSY=%d.\n", USE_DF_BUSY);
    printf("DFPlayer: faixa 1 = /MP3/0001.mp3 (Brilha Brilha).\n");
    printf("DFPlayer: faixa 2 = /MP3/0002.mp3 (Ode to Joy).\n");
    printf("DFPlayer: faixa 3 = /MP3/0003.mp3 (Mozart).\n");
    printf("Timeout de inicio: %llu ms.\n", (unsigned long long)(DF_START_TIMEOUT_US / 1000));
    printf("Sem garantia de sincronismo acustico antes da calibracao na placa.\n");
}
int main(void) {
    hardware_init();
    level_sel = 0;
    song_sel = 0;
    load_game(song_sel, level_sel);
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
        gpio_put(PIN_RGB_R, (active && correction_idx >= 0 && !correction_ready) ||
                           (flash && feedback_result < 0));
        gpio_put(PIN_RGB_G, flash && feedback_result > 0);
        gpio_put(PIN_RGB_B, state == PAUSED);
        sleep_us(200);
    }
}
#endif

