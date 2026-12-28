#ifndef __BOARD_IRQ_CFG_H
#define __BOARD_IRQ_CFG_H

#include "mcu_irq_cfg.h"

#define NVIC_IRQ_PRIO_ADC_CURR_SENS	 NVIC_IRQ_PRIO_2
#define NVIC_IRQ_PRIO_ENCODER_STREAM NVIC_IRQ_PRIO_5

/* Interrupts below are masked after entering a critical section. */
#define NVIC_IRQ_PRIO_USART_DEBUG_DMA_RX NVIC_IRQ_PRIO_5
#define NVIC_IRQ_PRIO_USART_DEBUG_DMA_TX NVIC_IRQ_PRIO_5
#define NVIC_IRQ_PRIO_USART_DEBUG_IDLE	 NVIC_IRQ_PRIO_5

#endif /* __BOARD_IRQ_CFG_H */
