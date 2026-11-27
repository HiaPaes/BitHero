#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "hardware/sync.h"
#include "ssd1306.h"
#include "ws2812.pio.h"
// ============================================================
// CONFIGURAÇÃO DA BITDOGLAB
// ============================================================
#define PIN_BUZZER        21
#define PIN_BOTAO_A        5
#define PIN_BOTAO_B        6
#define PIN_BOTAO_C       10
#define PIN_JOYSTICK_X    27
#define PIN_JOYSTICK_Y    26
#define PIN_OLED_SDA       2
#define PIN_OLED_SCL       3
#define PIN_MATRIZ         7
#define PIN_LED_VERMELHO  13
#define PIN_LED_VERDE      11
#define PIN_LED_AZUL       12
#define I2C_PORT i2c1
#define I2C_FREQ 400000
// ============================================================
// CONFIGURAÇÕES DO JOGO
// ============================================================
#define BPM 60
#define TEMPO_BATIDA_US (60000000ull / BPM)
#define ANTECEDENCIA_US (TEMPO_BATIDA_US * 3ull)
// Pode apertar até 0,2 s antes da nota
#define JANELA_ANTES_US 200000ull
// Pode apertar até 0,4 s depois da nota
#define JANELA_DEPOIS_US 400000ull
// Ajuste fino do sincronismo visual.
// Positivo: a nota chega visualmente um pouco mais cedo.
// Negativo: a nota chega visualmente um pouco mais tarde.
#define OFFSET_SINCRONISMO_US 0ll
// A matriz é atualizada independentemente do OLED.
#define INTERVALO_MATRIZ_US 5000ull
#define INTERVALO_OLED_US 250000ull
#define INVERTER_MATRIZ_Y true
// ============================================================
// CONFIGURAÇÃO DO FEEDBACK DO LED RGB
// ============================================================
// Duração total do pisca
#define LED_FEEDBACK_DURACAO_US 300000ull
// Intervalo entre ligado e desligado
#define LED_FEEDBACK_PERIODO_US 100000ull
// ============================================================
// TRILHAS
// ============================================================
enum {
    TRILHA_VERDE = 0,
    TRILHA_VERMELHA = 1,
    TRILHA_AMARELA = 2
};
// ============================================================
// CORES DA MATRIZ
// ============================================================
typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} Cor;
// A antiga verde agora é AZUL
// A antiga vermelha agora é VERDE
// A antiga amarela agora é VERMELHA
static const Cor CORES_TRILHAS[3] = {
    {0, 0, 50},     // AZUL
    {0, 50, 0},     // VERDE
    {50, 0, 0}      // VERMELHA
};
static const uint8_t COLUNAS_MATRIZ[3] = {
    0, 2, 4
};
// ============================================================
// MÚSICA
// ============================================================
typedef struct {
    uint16_t frequencia;
    uint8_t batidas;
} NotaMusical;
static const NotaMusical MUSICA[] = {
    {262,1},
    {262,1},
    {392,1},
    {392,1},
    {440,1},
    {440,1},
    {392,2},
    {349,1},
    {349,1},
    {330,1},
    {330,1},
    {294,1},
    {294,1},
    {262,2},
    {392,1},
    {392,1},
    {349,1},
    {349,1},
    {330,1},
    {330,1},
    {294,2},
    {392,1},
    {392,1},
    {349,1},
    {349,1},
    {330,1},
    {330,1},
    {294,2},
    {262,1},
    {262,1},
    {392,1},
    {392,1},
    {440,1},
    {440,1},
    {392,2},
    {349,1},
    {349,1},
    {330,1},
    {330,1},
    {294,1},
    {294,1},
    {262,2}
};
#define NUM_NOTAS \
    (sizeof(MUSICA) / sizeof(MUSICA[0]))
// ============================================================
// EVENTO DA NOTA
// ============================================================
typedef struct {
    uint64_t tempo_nota;
    uint16_t frequencia;
    uint64_t duracao;
    uint8_t trilha;
    bool julgada;
    bool acertada;
} Evento;
static Evento eventos[NUM_NOTAS];
// ============================================================
// PERIFÉRICOS
// ============================================================
static SSD1306 oled;
static PIO matriz_pio = pio0;
static uint matriz_sm = 0;
static uint matriz_offset = 0;
static Cor matriz_buffer[25];
static uint buzzer_slice;
// ============================================================
// FILA DAS INTERRUPÇÕES
// ============================================================
#define TAM_FILA_BOTOES 32
typedef struct {
    uint8_t trilha;
    uint64_t tempo_us;
} EventoBotao;
static volatile EventoBotao fila_botoes[
    TAM_FILA_BOTOES
];
static volatile uint8_t fila_cabeca = 0;
static volatile uint8_t fila_cauda = 0;
// Só aceitamos botões como jogada durante o jogo
static volatile bool irq_jogo_ativo = false;
// ============================================================
// DEBOUNCE
// ============================================================
#define DEBOUNCE_US 40000ull
static volatile uint64_t ultimo_a = 0;
static volatile uint64_t ultimo_b = 0;
static volatile uint64_t ultimo_c = 0;
// ============================================================
// ESTADO DO FEEDBACK DO LED RGB
// ============================================================
static bool led_feedback_ativo = false;
static bool led_feedback_acerto = false;
static uint64_t led_feedback_inicio = 0;
static uint64_t led_feedback_fim = 0;
// ============================================================
// TEMPO
// ============================================================
static inline uint64_t agora_us(void) {
    return time_us_64();
}
// ============================================================
// BOTÕES
// ============================================================
static bool botao_a(void) {
    return !gpio_get(PIN_BOTAO_A);
}
static bool botao_b(void) {
    return !gpio_get(PIN_BOTAO_B);
}
static bool botao_c(void) {
    return !gpio_get(PIN_BOTAO_C);
}
static void esperar_soltar(uint pin) {
    while (!gpio_get(pin)) {
        sleep_ms(20);
    }
}
// ============================================================
// ADC
// ============================================================
static uint16_t adc_read_u16(uint input) {
    adc_select_input(input);
    uint16_t raw = adc_read();
    return (uint16_t)(
        ((uint32_t)raw * 65535u) / 4095u
    );
}
// ============================================================
// INTERRUPÇÃO DOS BOTÕES
// ============================================================
//
// A = VERMELHA
// B = AZUL
// C = VERDE
//
// ============================================================
static void gpio_callback(
    uint gpio,
    uint32_t events
) {
    if (!irq_jogo_ativo) {
        return;
    }
    if (!(events & GPIO_IRQ_EDGE_FALL)) {
        return;
    }
    uint64_t tempo =
        agora_us();
    uint8_t trilha;
    // --------------------------------------------------------
    // A = VERMELHA
    // --------------------------------------------------------
    if (gpio == PIN_BOTAO_A) {
        if (
            tempo - ultimo_a <
            DEBOUNCE_US
        ) {
            return;
        }
        ultimo_a = tempo;
        trilha =
            TRILHA_AMARELA;
    }
    // --------------------------------------------------------
    // B = AZUL
    // --------------------------------------------------------
    else if (gpio == PIN_BOTAO_B) {
        if (
            tempo - ultimo_b <
            DEBOUNCE_US
        ) {
            return;
        }
        ultimo_b = tempo;
        trilha =
            TRILHA_VERDE;
    }
    // --------------------------------------------------------
    // C = VERDE
    // --------------------------------------------------------
    else if (gpio == PIN_BOTAO_C) {
        if (
            tempo - ultimo_c <
            DEBOUNCE_US
        ) {
            return;
        }
        ultimo_c = tempo;
        trilha =
            TRILHA_VERMELHA;
    }
    else {
        return;
    }
    // --------------------------------------------------------
    // Calcula próxima posição
    // --------------------------------------------------------
    uint8_t proxima =
        (uint8_t)(
            (fila_cabeca + 1) %
            TAM_FILA_BOTOES
        );
    // Fila cheia
    if (
        proxima == fila_cauda
    ) {
        return;
    }
    // --------------------------------------------------------
    // Grava evento
    // --------------------------------------------------------
    fila_botoes[
        fila_cabeca
    ].trilha =
        trilha;
    fila_botoes[
        fila_cabeca
    ].tempo_us =
        tempo;
    // Atualiza a cabeça por último
    fila_cabeca =
        proxima;
}
// ============================================================
// RETIRA EVENTO DA FILA
// ============================================================
static bool retirar_evento_botao(
    EventoBotao *evento
) {
    bool existe = false;
    uint32_t estado =
        save_and_disable_interrupts();
    if (
        fila_cauda !=
        fila_cabeca
    ) {
        evento->trilha =
            fila_botoes[
                fila_cauda
            ].trilha;
        evento->tempo_us =
            fila_botoes[
                fila_cauda
            ].tempo_us;
        fila_cauda =
            (uint8_t)(
                (fila_cauda + 1) %
                TAM_FILA_BOTOES
            );
        existe = true;
    }
    restore_interrupts(
        estado
    );
    return existe;
}
// ============================================================
// LED RGB
// ============================================================
static void definir_led_rgb(
    bool vermelho,
    bool verde,
    bool azul
) {
    gpio_put(
        PIN_LED_VERMELHO,
        vermelho
    );
    gpio_put(
        PIN_LED_VERDE,
        verde
    );
    gpio_put(
        PIN_LED_AZUL,
        azul
    );
}
// ============================================================
// INICIA FEEDBACK DO LED
// ============================================================
//
// acertou = true  -> pisca VERDE
// acertou = false -> pisca VERMELHO
//
// ============================================================
static void iniciar_led_feedback(
    bool acertou
) {
    led_feedback_ativo = true;
    led_feedback_acerto =
        acertou;
    led_feedback_inicio =
        agora_us();
    led_feedback_fim =
        led_feedback_inicio +
        LED_FEEDBACK_DURACAO_US;
}
// ============================================================
// ATUALIZA O PISCA DO LED RGB
// ============================================================
//
// Fora do feedback:
//     LED APAGADO
//
// Durante feedback de acerto:
//     LED VERDE
//
// Durante feedback de erro:
//     LED VERMELHO
//
// ============================================================
static void atualizar_led_feedback(void) {
    uint64_t agora =
        agora_us();
    // --------------------------------------------------------
    // Não existe feedback ativo
    // --------------------------------------------------------
    if (!led_feedback_ativo) {
        definir_led_rgb(
            false,
            false,
            false
        );
        return;
    }
    // --------------------------------------------------------
    // Feedback terminou
    // --------------------------------------------------------
    if (agora >= led_feedback_fim) {
        led_feedback_ativo =
            false;
        definir_led_rgb(
            false,
            false,
            false
        );
        return;
    }
    // --------------------------------------------------------
    // Calcula o estado do pisca
    // --------------------------------------------------------
    uint32_t decorrido =
        agora -
        led_feedback_inicio;
    bool ligado =
        (
            (decorrido /
             LED_FEEDBACK_PERIODO_US) % 2u
        ) == 0u;
    // --------------------------------------------------------
    // LED ligado
    // --------------------------------------------------------
    if (ligado) {
        if (led_feedback_acerto) {
            // VERDE
            definir_led_rgb(
                false,
                true,
                false
            );
        } else {
            // VERMELHO
            definir_led_rgb(
                true,
                false,
                false
            );
        }
    }
    // --------------------------------------------------------
    // LED desligado
    // --------------------------------------------------------
    else {
        definir_led_rgb(
            false,
            false,
            false
        );
    }
}
// ============================================================
// BUZZER
// ============================================================
static void buzzer_init(void) {
    gpio_set_function(
        PIN_BUZZER,
        GPIO_FUNC_PWM
    );
    buzzer_slice =
        pwm_gpio_to_slice_num(
            PIN_BUZZER
        );
    pwm_config cfg =
        pwm_get_default_config();
    pwm_config_set_wrap(
        &cfg,
        65535
    );
    pwm_config_set_clkdiv(
        &cfg,
        8.0f
    );
    pwm_init(
        buzzer_slice,
        &cfg,
        true
    );
    pwm_set_gpio_level(
        PIN_BUZZER,
        0
    );
}
static void buzzer_set_freq(
    uint16_t freq
) {
    float div =
        (float)clock_get_hz(clk_sys) /
        ((float)freq * 65536.0f);
    if (div < 1.0f) {
        div = 1.0f;
    }
    if (div > 255.0f) {
        div = 255.0f;
    }
    pwm_set_clkdiv(
        buzzer_slice,
        div
    );
    pwm_set_wrap(
        buzzer_slice,
        65535
    );
    pwm_set_gpio_level(
        PIN_BUZZER,
        1000
    );
}
static void buzzer_off(void) {
    pwm_set_gpio_level(
        PIN_BUZZER,
        0
    );
}
// ============================================================
// MATRIZ
// ============================================================
static uint32_t cor_para_word(Cor c) {
    return (
        ((uint32_t)c.g << 16) |
        ((uint32_t)c.r << 8) |
        c.b
    );
}
static void ws2812_program_init(
    PIO pio,
    uint sm,
    uint offset,
    uint pin,
    float freq,
    bool rgbw
) {
    (void)rgbw;
    pio_sm_config c =
        ws2812_program_get_default_config(
            offset
        );
    sm_config_set_sideset_pins(
        &c,
        pin
    );
    sm_config_set_out_shift(
        &c,
        false,
        true,
        24
    );
    sm_config_set_fifo_join(
        &c,
        PIO_FIFO_JOIN_TX
    );
    float div =
        (float)clock_get_hz(clk_sys) /
        (freq * 10.0f);
    sm_config_set_clkdiv(
        &c,
        div
    );
    pio_gpio_init(
        pio,
        pin
    );
    pio_sm_set_consecutive_pindirs(
        pio,
        sm,
        pin,
        1,
        true
    );
    pio_sm_init(
        pio,
        sm,
        offset,
        &c
    );
    pio_sm_set_enabled(
        pio,
        sm,
        true
    );
}
static void matriz_init(void) {
    matriz_sm =
        pio_claim_unused_sm(
            matriz_pio,
            true
        );
    matriz_offset =
        pio_add_program(
            matriz_pio,
            &ws2812_program
        );
    ws2812_program_init(
        matriz_pio,
        matriz_sm,
        matriz_offset,
        PIN_MATRIZ,
        800000.0f,
        false
    );
    memset(
        matriz_buffer,
        0,
        sizeof(matriz_buffer)
    );
}
static void matriz_write(void) {
    for (
        size_t i = 0;
        i < 25;
        ++i
    ) {
        pio_sm_put_blocking(
            matriz_pio,
            matriz_sm,
            cor_para_word(
                matriz_buffer[i]
            ) << 8u
        );
    }
    sleep_us(80);
}
static int indice_matriz(
    int x_pixel,
    int y_pixel
) {
    if (INVERTER_MATRIZ_Y) {
        y_pixel =
            4 - y_pixel;
    }
    if ((y_pixel % 2) == 0) {
        return
            y_pixel * 5 +
            x_pixel;
    }
    return
        y_pixel * 5 +
        (4 - x_pixel);
}
static void colocar_pixel(
    int x_pixel,
    int y_pixel,
    Cor cor
) {
    if (
        x_pixel < 0 ||
        x_pixel > 4 ||
        y_pixel < 0 ||
        y_pixel > 4
    ) {
        return;
    }
    matriz_buffer[
        indice_matriz(
            x_pixel,
            y_pixel
        )
    ] = cor;
}
static void limpar_matriz(void) {
    memset(
        matriz_buffer,
        0,
        sizeof(matriz_buffer)
    );
    matriz_write();
}
// ============================================================
// REDUZ COR
// ============================================================
static Cor reduzir_cor(
    Cor cor,
    uint8_t divisor
) {
    Cor resultado = {
        (uint8_t)(
            cor.r / divisor
        ),
        (uint8_t)(
            cor.g / divisor
        ),
        (uint8_t)(
            cor.b / divisor
        )
    };
    return resultado;
}
// ============================================================
// DESENHAR MATRIZ
// ============================================================
static void desenhar_matriz(
    Evento *ev,
    uint64_t tempo_atual
) {
    memset(
        matriz_buffer,
        0,
        sizeof(matriz_buffer)
    );
    // ========================================================
    // ZONA DE ACERTO
    // ========================================================
    for (
        uint8_t trilha = 0;
        trilha < 3;
        ++trilha
    ) {
        Cor cor =
            reduzir_cor(
                CORES_TRILHAS[trilha],
                5
            );
        colocar_pixel(
            COLUNAS_MATRIZ[trilha],
            4,
            cor
        );
    }
    // ========================================================
    // NOTAS
    // ========================================================
    for (
        size_t i = 0;
        i < NUM_NOTAS;
        ++i
    ) {
        Evento *evento =
            &ev[i];
        if (evento->julgada) {
            continue;
        }
        int64_t tempo_restante =
            (int64_t)evento->tempo_nota -
            (int64_t)tempo_atual;
        if (
            tempo_restante >=
            -(int64_t)JANELA_DEPOIS_US &&
            tempo_restante <=
            (int64_t)ANTECEDENCIA_US
        ) {
            int linha;
            if (
                tempo_restante <= 0
            ) {
                linha = 4;
            } else {
                linha =
                    (int)(
                        ((int64_t)ANTECEDENCIA_US -
                         tempo_restante) *
                        4ll /
                        (int64_t)ANTECEDENCIA_US
                    );
            }
            if (linha < 0) {
                linha = 0;
            }
            if (linha > 4) {
                linha = 4;
            }
            Cor cor =
                CORES_TRILHAS[
                    evento->trilha
                ];
            colocar_pixel(
                COLUNAS_MATRIZ[
                    evento->trilha
                ],
                linha,
                cor
            );
        }
    }
    matriz_write();
}
// ============================================================
// CRIAÇÃO DOS EVENTOS
// ============================================================
static uint64_t criar_eventos(void) {
    uint64_t tempo_nota =
        ANTECEDENCIA_US;
    for (
        size_t i = 0;
        i < NUM_NOTAS;
        ++i
    ) {
        uint64_t duracao =
            (uint64_t)MUSICA[i].batidas *
            TEMPO_BATIDA_US;
        uint16_t freq =
            MUSICA[i].frequencia;
        uint8_t trilha;
        // ====================================================
        // FREQUÊNCIA -> TRILHA
        //
        // 262 -> azul -> B
        // 294 -> verde -> C
        // 330 -> vermelho -> A
        // ====================================================
        switch (freq) {
            case 262:
                trilha =
                    TRILHA_VERDE;
                break;
            case 294:
                trilha =
                    TRILHA_VERMELHA;
                break;
            case 330:
                trilha =
                    TRILHA_AMARELA;
                break;
            case 349:
                trilha =
                    TRILHA_VERDE;
                break;
            case 392:
                trilha =
                    TRILHA_VERMELHA;
                break;
            case 440:
                trilha =
                    TRILHA_AMARELA;
                break;
            default:
                trilha =
                    TRILHA_VERDE;
                break;
        }
        eventos[i].tempo_nota =
            tempo_nota;
        eventos[i].frequencia =
            freq;
        eventos[i].duracao =
            duracao;
        eventos[i].trilha =
            trilha;
        eventos[i].julgada =
            false;
        eventos[i].acertada =
            false;
        tempo_nota +=
            duracao;
    }
    return tempo_nota;
}
// ============================================================
// MENU PRINCIPAL
// ============================================================
static void mostrar_menu(
    int posicao_atual
) {
    ssd1306_fill(
        &oled,
        false
    );
    ssd1306_text(
        &oled,
        36,
        2,
        "BITHERO"
    );
    ssd1306_text(
        &oled,
        10,
        posicao_atual,
        ">"
    );
    ssd1306_text(
        &oled,
        30,
        20,
        "MUSICA"
    );
    ssd1306_text(
        &oled,
        30,
        35,
        "CREDITOS"
    );
    ssd1306_text(
        &oled,
        8,
        53,
        "A: SELECIONAR"
    );
    ssd1306_show(
        &oled
    );
}
// ============================================================
// SELEÇÃO DE MÚSICA
// ============================================================
static void mostrar_selecao_musica(void) {
    ssd1306_fill(
        &oled,
        false
    );
    ssd1306_text(
        &oled,
        38,
        4,
        "MUSICA"
    );
    ssd1306_text(
        &oled,
        10,
        20,
        "BRILHA BRILHA"
    );
    ssd1306_text(
        &oled,
        22,
        33,
        "ESTRELINHA"
    );
    ssd1306_text(
        &oled,
        0,
        53,
        "A:JOGAR B:VOLTAR"
    );
    ssd1306_show(
        &oled
    );
    memset(
        matriz_buffer,
        0,
        sizeof(matriz_buffer)
    );
    // AZUL
    colocar_pixel(
        0,
        4,
        reduzir_cor(
            CORES_TRILHAS[
                TRILHA_VERDE
            ],
            5
        )
    );
    // VERDE
    colocar_pixel(
        2,
        4,
        reduzir_cor(
            CORES_TRILHAS[
                TRILHA_VERMELHA
            ],
            5
        )
    );
    // VERMELHO
    colocar_pixel(
        4,
        4,
        reduzir_cor(
            CORES_TRILHAS[
                TRILHA_AMARELA
            ],
            5
        )
    );
    matriz_write();
    // RGB permanece apagado no menu
    definir_led_rgb(
        false,
        false,
        false
    );
}
// ============================================================
// CRÉDITOS
// ============================================================
static void mostrar_creditos(void) {
    ssd1306_fill(
        &oled,
        false
    );
    ssd1306_text(
        &oled,
        30,
        4,
        "CREDITOS"
    );
    ssd1306_text(
        &oled,
        7,
        22,
        "GIOVANNA OGATA"
    );
    ssd1306_text(
        &oled,
        22,
        35,
        "HIAGO PAES"
    );
    ssd1306_text(
        &oled,
        28,
        54,
        "B: VOLTAR"
    );
    ssd1306_show(
        &oled
    );
    // RGB apagado
    definir_led_rgb(
        false,
        false,
        false
    );
}
// ============================================================
// TELA DO JOGO
// ============================================================
static void mostrar_jogo(
    int pontuacao,
    int combo,
    int progresso,
    const char *mensagem
) {
    char linha[32];
    ssd1306_fill(
        &oled,
        false
    );
    ssd1306_text(
        &oled,
        5,
        0,
        "BRILHA BRILHA"
    );
    snprintf(
        linha,
        sizeof(linha),
        "PONTOS: %d",
        pontuacao
    );
    ssd1306_text(
        &oled,
        0,
        13,
        linha
    );
    snprintf(
        linha,
        sizeof(linha),
        "COMBO: %d",
        combo
    );
    ssd1306_text(
        &oled,
        0,
        25,
        linha
    );
    // A = vermelho
    // C = verde
    // B = azul
    ssd1306_text(
        &oled,
        0,
        38,
        "A:R C:V B:A"
    );
    if (
        mensagem[0] != '\0'
    ) {
        ssd1306_text(
            &oled,
            0,
            50,
            mensagem
        );
    } else {
        snprintf(
            linha,
            sizeof(linha),
            "%d%%",
            progresso
        );
        ssd1306_text(
            &oled,
            100,
            50,
            linha
        );
    }
    ssd1306_rect(
        &oled,
        0,
        59,
        128,
        5,
        true
    );
    int largura =
        progresso * 124 / 100;
    if (largura > 0) {
        ssd1306_fill_rect(
            &oled,
            2,
            61,
            largura,
            2,
            true
        );
    }
    ssd1306_show(
        &oled
    );
}
// ============================================================
// CONTAGEM REGRESSIVA
// ============================================================
static void contagem_regressiva(void) {
    // LED apagado durante a contagem
    definir_led_rgb(
        false,
        false,
        false
    );
    for (
        int numero = 5;
        numero > 0;
        --numero
    ) {
        char texto[4];
        snprintf(
            texto,
            sizeof(texto),
            "%d",
            numero
        );
        ssd1306_fill(
            &oled,
            false
        );
        ssd1306_text(
            &oled,
            20,
            10,
            "PREPARAR..."
        );
        ssd1306_text(
            &oled,
            58,
            35,
            texto
        );
        ssd1306_show(
            &oled
        );
        sleep_ms(1000);
    }
    ssd1306_fill(
        &oled,
        false
    );
    ssd1306_text(
        &oled,
        48,
        27,
        "VAI!"
    );
    ssd1306_show(
        &oled
    );
    sleep_ms(1000);
}
// ============================================================
// RESULTADO
// ============================================================
typedef enum {
    ACAO_REPETIR,
    ACAO_VOLTAR
} AcaoResultado;
typedef struct {
    int pontuacao;
    int acertos;
    int total_notas;
    int erros;
} Resultado;
static AcaoResultado mostrar_resultado(
    const Resultado *resultado
) {
    int precisao =
        (resultado->total_notas > 0)
        ?
        resultado->acertos * 100 /
        resultado->total_notas
        :
        0;
    // LED apagado na tela de resultado
    definir_led_rgb(
        false,
        false,
        false
    );
    while (true) {
        char linha[32];
        ssd1306_fill(
            &oled,
            false
        );
        ssd1306_text(
            &oled,
            27,
            0,
            "RESULTADO"
        );
        snprintf(
            linha,
            sizeof(linha),
            "PONTOS: %d",
            resultado->pontuacao
        );
        ssd1306_text(
            &oled,
            0,
            13,
            linha
        );
        snprintf(
            linha,
            sizeof(linha),
            "PRECISAO: %d%%",
            precisao
        );
        ssd1306_text(
            &oled,
            0,
            25,
            linha
        );
        snprintf(
            linha,
            sizeof(linha),
            "FALHAS: %d",
            resultado->erros
        );
        ssd1306_text(
            &oled,
            0,
            37,
            linha
        );
        ssd1306_text(
            &oled,
            0,
            57,
            "A:NOVO B:VOLTAR"
        );
        ssd1306_show(
            &oled
        );
        if (botao_a()) {
            esperar_soltar(
                PIN_BOTAO_A
            );
            return ACAO_REPETIR;
        }
        if (botao_b()) {
            esperar_soltar(
                PIN_BOTAO_B
            );
            return ACAO_VOLTAR;
        }
        sleep_ms(30);
    }
}
// ============================================================
// PROCURAR NOTA
// ============================================================
static Evento *procurar_nota(
    uint64_t tempo_atual,
    uint64_t *menor_diferenca
) {
    Evento *melhor_evento = NULL;
    *menor_diferenca =
        UINT64_MAX;
    for (
        size_t i = 0;
        i < NUM_NOTAS;
        ++i
    ) {
        Evento *evento =
            &eventos[i];
        // Nota já foi julgada
        if (evento->julgada) {
            continue;
        }
        // ----------------------------------------------------
        // Verifica se o botão foi pressionado cedo demais
        // ----------------------------------------------------
        if (
            tempo_atual + JANELA_ANTES_US <
            evento->tempo_nota
        ) {
            continue;
        }
        // ----------------------------------------------------
        // Verifica se passou do limite de acerto
        // ----------------------------------------------------
        if (
            tempo_atual >
            evento->tempo_nota +
            JANELA_DEPOIS_US
        ) {
            continue;
        }
        // ----------------------------------------------------
        // Calcula diferença absoluta
        // ----------------------------------------------------
        uint64_t diferenca;
        if (
            tempo_atual >=
            evento->tempo_nota
        ) {
            diferenca =
                tempo_atual -
                evento->tempo_nota;
        } else {
            diferenca =
                evento->tempo_nota -
                tempo_atual;
        }
        // ----------------------------------------------------
        // Escolhe a nota mais próxima
        // ----------------------------------------------------
        if (
            diferenca <
            *menor_diferenca
        ) {
            *menor_diferenca =
                diferenca;
            melhor_evento =
                evento;
        }
    }
    return melhor_evento;
}
// ============================================================
// JOGO
// ============================================================
static bool jogar(
    Resultado *resultado
) {
    // ========================================================
    // EVENTOS
    // ========================================================
    uint64_t tempo_final =
        criar_eventos();
    // ========================================================
    // LIMPA A FILA
    // ========================================================
    uint32_t estado =
        save_and_disable_interrupts();
    fila_cabeca = 0;
    fila_cauda = 0;
    restore_interrupts(
        estado
    );
    // ========================================================
    // DEBOUNCE
    // ========================================================
    ultimo_a = 0;
    ultimo_b = 0;
    ultimo_c = 0;
    // ========================================================
    // FEEDBACK DO LED
    // ========================================================
    led_feedback_ativo = false;
    led_feedback_acerto = false;
    led_feedback_inicio = 0;
    led_feedback_fim = 0;
    definir_led_rgb(
        false,
        false,
        false
    );
    // ========================================================
    // INÍCIO DA PARTIDA
    // ========================================================
    uint64_t inicio =
        agora_us();
    // ========================================================
    // ATIVA PROCESSAMENTO DOS BOTÕES
    // ========================================================
    irq_jogo_ativo = true;
    // ========================================================
    // CONTROLE DO ÁUDIO
    // ========================================================
    size_t indice_audio = 0;
    uint64_t fim_audio = 0;
    // ========================================================
    // PONTUAÇÃO
    // ========================================================
    int pontuacao = 0;
    int combo = 0;
    int acertos = 0;
    int erros = 0;
    // ========================================================
    // MENSAGEM
    // ========================================================
    char mensagem[24] = "";
    uint64_t fim_mensagem = 0;
    // --------------------------------------------------------
    // Agendamento independente da matriz e do OLED
    // --------------------------------------------------------
    uint64_t proxima_matriz_us = 0;
    uint64_t proximo_oled_us = 0;
    // ========================================================
    // LOOP
    // ========================================================
    while (true) {
        uint64_t agora =
            agora_us();
        uint64_t tempo_atual =
            agora - inicio;
        // ====================================================
        // BUZZER
        // ====================================================
        if (
            indice_audio <
            NUM_NOTAS
        ) {
            Evento *evento_audio =
                &eventos[indice_audio];
            if (
                tempo_atual >=
                evento_audio->tempo_nota
            ) {
                buzzer_set_freq(
                    evento_audio->frequencia
                );
                fim_audio =
                    tempo_atual +
                    (
                        evento_audio->duracao *
                        85u /
                        100u
                    );
                indice_audio++;
            }
        }
        if (
            fim_audio != 0 &&
            tempo_atual >=
            fim_audio
        ) {
            buzzer_off();
            fim_audio = 0;
        }
        // ====================================================
        // EVENTOS DOS BOTÕES
        // ====================================================
        EventoBotao botao;
        while (
            retirar_evento_botao(
                &botao
            )
        ) {
            // ------------------------------------------------
            // Tempo exato em que o botão foi apertado
            // ------------------------------------------------
            if (
                botao.tempo_us <
                inicio
            ) {
                continue;
            }
            uint64_t tempo_evento =
                botao.tempo_us -
                inicio;
            // ------------------------------------------------
            // Procura a nota correspondente
            // ------------------------------------------------
            uint64_t diferenca;
            Evento *evento =
                procurar_nota(
                    tempo_evento,
                    &diferenca
                );
            // ------------------------------------------------
            // Existe nota dentro da janela?
            // ------------------------------------------------
            if (
                evento != NULL
            ) {
                evento->julgada =
                    true;
                if (
                    botao.trilha ==
                    evento->trilha
                ) {
                    evento->acertada =
                        true;
                    acertos++;
                    combo++;
                    pontuacao +=
                        100 +
                        combo * 2;
                    strcpy(
                        mensagem,
                        "ACERTOU!"
                    );
                    // ============================
                    // PISCA VERDE
                    // ============================
                    iniciar_led_feedback(
                        true
                    );
                } else {
                    combo = 0;
                    erros++;
                    strcpy(
                        mensagem,
                        "TRILHA ERRADA"
                    );
                    // ============================
                    // PISCA VERMELHO
                    // ============================
                    iniciar_led_feedback(
                        false
                    );
                }
            } else {
                combo = 0;
                erros++;
                strcpy(
                    mensagem,
                    "ERROU!"
                );
                // ============================
                // PISCA VERMELHO
                // ============================
                iniciar_led_feedback(
                    false
                );
            }
            fim_mensagem =
                agora + 500000ull;
        }
        // ====================================================
        // NOTAS PERDIDAS
        // ====================================================
        for (
            size_t i = 0;
            i < NUM_NOTAS;
            ++i
        ) {
            Evento *evento =
                &eventos[i];
            if (
                !evento->julgada &&
                tempo_atual >
                evento->tempo_nota +
                JANELA_DEPOIS_US
            ) {
                evento->julgada =
                    true;
                combo = 0;
                erros++;
                strcpy(
                    mensagem,
                    "ERROU!"
                );
                fim_mensagem =
                    agora + 400000ull;
                // ============================
                // PISCA VERMELHO
                // ============================
                iniciar_led_feedback(
                    false
                );
            }
        }
        // ====================================================
        // MENSAGEM
        // ====================================================
        if (
            mensagem[0] != '\0' &&
            agora >= fim_mensagem
        ) {
            mensagem[0] =
                '\0';
        }
        // ====================================================
        // LED RGB
        // ====================================================
        //
        // SOMENTE:
        //
        // ACERTO -> PISCA VERDE
        // ERRO   -> PISCA VERMELHO
        //
        // Fora do feedback fica apagado.
        // ====================================================
        atualizar_led_feedback();
        // ====================================================
        // PROGRESSO
        // ====================================================
        int progresso =
            (tempo_final > 0)
            ?
            (int)(
                tempo_atual *
                100u /
                tempo_final
            )
            :
            100;
        if (progresso < 0) {
            progresso = 0;
        }
        if (progresso > 100) {
            progresso = 100;
        }
        // ====================================================
        // MATRIZ
        // ====================================================
        // Atualização rápida e independente do OLED.
        // O timestamp do botão continua sendo a referência
        // para o julgamento; o desenho é apenas visual.
        if (
            tempo_atual >=
            proxima_matriz_us
        ) {
            int64_t tempo_visual =
                (int64_t)tempo_atual +
                OFFSET_SINCRONISMO_US;
            uint64_t tempo_matriz =
                (tempo_visual > 0)
                ? (uint64_t)tempo_visual
                : 0ull;
            desenhar_matriz(
                eventos,
                tempo_matriz
            );
            proxima_matriz_us =
                tempo_atual +
                INTERVALO_MATRIZ_US;
        }
        // ====================================================
        // OLED
        // ====================================================
        // O OLED é atualizado bem menos vezes para não travar
        // a atualização da matriz nem afetar a resposta do jogo.
        if (
            tempo_atual >=
            proximo_oled_us
        ) {
            mostrar_jogo(
                pontuacao,
                combo,
                progresso,
                mensagem
            );
            proximo_oled_us =
                tempo_atual +
                INTERVALO_OLED_US;
        }
        // ====================================================
        // FINAL DA MÚSICA
        // ====================================================
        if (
            tempo_atual >=
            tempo_final + 500000ull
        ) {
            break;
        }
        // Pequena pausa para aliviar a CPU.
        // A interrupção dos botões continua funcionando durante ela.
        sleep_us(1000);
    }
    // ========================================================
    // DESATIVA RECEPÇÃO DOS BOTÕES
    // ========================================================
    irq_jogo_ativo = false;
    // ========================================================
    // LIMPA FILA
    // ========================================================
    estado =
        save_and_disable_interrupts();
    fila_cabeca = 0;
    fila_cauda = 0;
    restore_interrupts(
        estado
    );
    // ========================================================
    // FINAL
    // ========================================================
    buzzer_off();
    limpar_matriz();
    led_feedback_ativo = false;
    definir_led_rgb(
        false,
        false,
        false
    );
    resultado->pontuacao =
        pontuacao;
    resultado->acertos =
        acertos;
    resultado->total_notas =
        (int)NUM_NOTAS;
    resultado->erros =
        erros;
    return true;
}
// ============================================================
// MENU DA MÚSICA
// ============================================================
static void menu_musica(void) {
    while (true) {
        mostrar_selecao_musica();
        if (botao_a()) {
            esperar_soltar(
                PIN_BOTAO_A
            );
            contagem_regressiva();
            Resultado resultado;
            if (
                jogar(
                    &resultado
                )
            ) {
                AcaoResultado acao =
                    mostrar_resultado(
                        &resultado
                    );
                if (
                    acao ==
                    ACAO_REPETIR
                ) {
                    contagem_regressiva();
                    (void)jogar(
                        &resultado
                    );
                } else {
                    limpar_matriz();
                }
            }
        }
        if (botao_b()) {
            esperar_soltar(
                PIN_BOTAO_B
            );
            limpar_matriz();
            return;
        }
        sleep_ms(30);
    }
}
// ============================================================
// MENU PRINCIPAL
// ============================================================
static void menu_principal(void) {
    int posicao_atual = 20;
    while (true) {
        uint16_t py =
            (uint16_t)(
                (uint32_t)
                adc_read_u16(0) *
                63u /
                65535u
            );
        if (py < 25) {
            posicao_atual = 20;
        } else if (py > 37) {
            posicao_atual = 35;
        }
        mostrar_menu(
            posicao_atual
        );
        if (botao_a()) {
            esperar_soltar(
                PIN_BOTAO_A
            );
            if (
                posicao_atual ==
                20
            ) {
                menu_musica();
            } else if (
                posicao_atual ==
                35
            ) {
                mostrar_creditos();
                while (!botao_b()) {
                    sleep_ms(30);
                }
                esperar_soltar(
                    PIN_BOTAO_B
                );
            }
        }
        sleep_ms(50);
    }
}
// ============================================================
// INICIALIZAÇÃO DOS GPIOs
// ============================================================
static void gpio_init_bitdoglab(void) {
    // ========================================================
    // BOTÃO A
    // ========================================================
    gpio_init(
        PIN_BOTAO_A
    );
    gpio_set_dir(
        PIN_BOTAO_A,
        GPIO_IN
    );
    gpio_pull_up(
        PIN_BOTAO_A
    );
    // ========================================================
    // BOTÃO B
    // ========================================================
    gpio_init(
        PIN_BOTAO_B
    );
    gpio_set_dir(
        PIN_BOTAO_B,
        GPIO_IN
    );
    gpio_pull_up(
        PIN_BOTAO_B
    );
    // ========================================================
    // BOTÃO C
    // ========================================================
    gpio_init(
        PIN_BOTAO_C
    );
    gpio_set_dir(
        PIN_BOTAO_C,
        GPIO_IN
    );
    gpio_pull_up(
        PIN_BOTAO_C
    );
    // ========================================================
    // REGISTRA A INTERRUPÇÃO
    // ========================================================
    gpio_set_irq_enabled_with_callback(
        PIN_BOTAO_A,
        GPIO_IRQ_EDGE_FALL,
        true,
        &gpio_callback
    );
    gpio_set_irq_enabled(
        PIN_BOTAO_B,
        GPIO_IRQ_EDGE_FALL,
        true
    );
    gpio_set_irq_enabled(
        PIN_BOTAO_C,
        GPIO_IRQ_EDGE_FALL,
        true
    );
    // ========================================================
    // LEDs RGB
    // ========================================================
    gpio_init(
        PIN_LED_VERMELHO
    );
    gpio_set_dir(
        PIN_LED_VERMELHO,
        GPIO_OUT
    );
    gpio_init(
        PIN_LED_VERDE
    );
    gpio_set_dir(
        PIN_LED_VERDE,
        GPIO_OUT
    );
    gpio_init(
        PIN_LED_AZUL
    );
    gpio_set_dir(
        PIN_LED_AZUL,
        GPIO_OUT
    );
    // LED começa apagado
    definir_led_rgb(
        false,
        false,
        false
    );
    // ========================================================
    // JOYSTICK
    // ========================================================
    adc_init();
    adc_gpio_init(
        PIN_JOYSTICK_X
    );
    adc_gpio_init(
        PIN_JOYSTICK_Y
    );
    // ========================================================
    // OLED
    // ========================================================
    i2c_init(
        I2C_PORT,
        I2C_FREQ
    );
    gpio_set_function(
        PIN_OLED_SDA,
        GPIO_FUNC_I2C
    );
    gpio_set_function(
        PIN_OLED_SCL,
        GPIO_FUNC_I2C
    );
    gpio_pull_up(
        PIN_OLED_SDA
    );
    gpio_pull_up(
        PIN_OLED_SCL
    );
}
// ============================================================
// MAIN
// ============================================================
int main(void) {
    stdio_init_all();
    gpio_init_bitdoglab();
    buzzer_init();
    matriz_init();
    ssd1306_init(
        &oled,
        I2C_PORT,
        SSD1306_ADDR
    );
    limpar_matriz();
    definir_led_rgb(
        false,
        false,
        false
    );
    menu_principal();
    while (true) {
        tight_loop_contents();
    }
    return 0;
}
