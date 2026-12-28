#ifndef __BOARD_VARIANT_H
#define __BOARD_VARIANT_H

/*
 * B-G431B-ESC1 r0c0 pin configuration.
 * Selected by the board-<name> target; hardware code includes
 * "board_variant.h" and never hard-codes pins itself.
 */

#define DEBUG_TX_RX_PORT GPIOB
#define DEBUG_TX_PIN	 LL_GPIO_PIN_3
#define DEBUG_RX_PIN	 LL_GPIO_PIN_4
#define DEBUG_TX_RX_AF	 LL_GPIO_AF_7

#define LED_PORT GPIOC
#define LED_PIN	 LL_GPIO_PIN_6

// Onboard potentiometer: PB12 (UM2516), ADC1 regular channel 11.
#define POT_PORT		GPIOB
#define POT_PIN			LL_GPIO_PIN_12
#define POT_ADC_CHANNEL LL_ADC_CHANNEL_11

#define ENCODER_I2C_PORT GPIOB
#define ENCODER_SDA_PIN	 LL_GPIO_PIN_7
#define ENCODER_SCL_PIN	 LL_GPIO_PIN_8
#define ENCODER_I2C_AF	 LL_GPIO_AF_4
#define ENCODER_DIR_PORT GPIOB
#define ENCODER_DIR_PIN	 LL_GPIO_PIN_6

/*
 * Gate driver inputs of the three L6387ED half-bridges (MB1419 rev.C-01, sheet 5 "POWER").
 * H drives the high-side MOSFET (phase -> V+), L drives the low-side one (phase -> shunt -> GND).
 *
 * U -> U10 -> OUT1 -> shunt R54 (3 mOhm) -> Vshunt_1 -> OPAMP1 (PA1/PA3, out PA2)
 * V -> U11 -> OUT2 -> shunt R55 (3 mOhm) -> Vshunt_2 -> OPAMP2 (PA7/PA5, out PA6)
 * W -> U13 -> OUT3 -> shunt R56 (3 mOhm) -> Vshunt_3 -> OPAMP3 (PB0/PB2)
 */
#define MOSFET_UH_PORT GPIOA  // TIM1_CH1  (AF6)
#define MOSFET_UH_PIN  LL_GPIO_PIN_8
#define MOSFET_UH_AF   LL_GPIO_AF_6
#define MOSFET_UL_PORT GPIOC  // TIM1_CH1N (AF4)
#define MOSFET_UL_PIN  LL_GPIO_PIN_13
#define MOSFET_UL_AF   LL_GPIO_AF_4
#define MOSFET_VH_PORT GPIOA  // TIM1_CH2  (AF6)
#define MOSFET_VH_PIN  LL_GPIO_PIN_9
#define MOSFET_VH_AF   LL_GPIO_AF_6
#define MOSFET_VL_PORT GPIOA  // TIM1_CH2N (AF6)
#define MOSFET_VL_PIN  LL_GPIO_PIN_12
#define MOSFET_VL_AF   LL_GPIO_AF_6
#define MOSFET_WH_PORT GPIOA  // TIM1_CH3  (AF6)
#define MOSFET_WH_PIN  LL_GPIO_PIN_10
#define MOSFET_WH_AF   LL_GPIO_AF_6
#define MOSFET_WL_PORT GPIOB  // TIM1_CH3N (AF4)
#define MOSFET_WL_PIN  LL_GPIO_PIN_15
#define MOSFET_WL_AF   LL_GPIO_AF_4

#define CURR_SENS_U_PORT GPIOA
#define CURR_SENS_U_PINS (LL_GPIO_PIN_1 | LL_GPIO_PIN_3)
#define CURR_SENS_V_PORT GPIOA
#define CURR_SENS_V_PINS (LL_GPIO_PIN_7 | LL_GPIO_PIN_5)
#define CURR_SENS_W_PORT GPIOB
#define CURR_SENS_W_PINS (LL_GPIO_PIN_0 | LL_GPIO_PIN_2)

#endif /* __BOARD_VARIANT_H */
