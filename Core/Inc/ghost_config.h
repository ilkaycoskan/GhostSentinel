/* ghost_config.h - all tunable parameters of Ghost Sentinel Lite in one place */
#ifndef GHOST_CONFIG_H
#define GHOST_CONFIG_H

/* ---------- Pins ----------
 * Pin and port names (PWR_EN_Pin, SOUND_DO_Pin, LD2_Pin, B1_Pin ...) come from
 * the labels in GhostSentinel.ioc and are generated into main.h.
 * To move a pin: change it in the .ioc and regenerate. Code uses only labels. */

/* MAİN POWER */
#define STATUS_LED_ENABLE     0    /* 1 = LD2 mirrors main power (demo, costs ~2.5 mA)
                                      0 = LD2 off (field, keeps µA sleep)              */

/* ---------- LoRa link (E22-900T22S, its own MCU, UART interface) ---------- */
#define LORA_UART_BAUD        4800U        /* must match E22 REG0 (0x42) and the .ioc */
#define LORA_FREQ_HZ          868125000UL  /* E22 REG2 channel 18; set in the module  */
#define LORA_RX_HOLD_MS       200U         /* stay out of Stop 2 while a line arrives */
#define LORA_LINE_MAX         64U          /* longest accepted command line + '\0'    */
#define LORA_CMD_WAKE_1       "wake"
#define LORA_CMD_WAKE_2       "uyan"
#define LORA_CMD_SLEEP_1      "sleep"
#define LORA_CMD_SLEEP_2      "uyu"

/* ---------- Sound capture (TIM6 TRGO -> ADC1 -> DMA) ---------- */
#define SND_FS_HZ             8000U        /* TIM6: 4 MHz / (499 + 1); set in the .ioc */
#define SND_N                 1024U        /* 1024 / 8 kHz = 128 ms window             */
#define SND_DMA_TIMEOUT_MS    500U         /* max wait for the DMA "buffer full" flag  */
#define SND_QUIET_MS          500U         /* ignore new sound edges after an event    */

/* ---------- Goertzel frequency scan ---------- */
#define GZ_F_MIN_HZ           100U
#define GZ_F_MAX_HZ           3000U
#define GZ_F_STEP_HZ          100U
#define GZ_HF_SPLIT_HZ        1000U        /* energy >= this counts as "high frequency" */

/* ---------- Timing ---------- */
#define DEBUG_UART_TIMEOUT_MS 10U          /* printf must never block the system */

/* ---------- Classifier thresholds ---------- */
#define CREST_IMPULSE_X10     27           /* crest >= 2.7 -> impulsive (clap/knock)   */
#define CREST_MOTOR_X10       25           /* crest <= 2.5 -> sustained                */
#define HF_CLAP               50           /* impulsive + HF >= 50 % -> clap           */
#define HF_MOTOR              50           /* sustained + HF >= 50 % -> motor          */

/* ---------- Main power ---------- */
#define POWER_MAX_MS          (10UL * 60UL * 1000UL)  /* safety auto-off */
#define IWDG_TIMEOUT_S        25U          /* LSI 32 kHz, prescaler 256, reload 3124 (.ioc) */

/* ---------- Timing ---------- */
#define HEARTBEAT_PERIOD_MS   10000U

/* ---------- Tickless idle (LPTIM1 on LSE / 16) ---------- */
#define TL_LPTIM_HZ           2048U        /* 32768 Hz / 16                  */
#define TL_MAX_TICKS          31000U       /* 16-bit LPTIM limit at 2048 Hz  */

#endif /* GHOST_CONFIG_H */
