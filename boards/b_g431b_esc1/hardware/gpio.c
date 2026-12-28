#include "gpio.h"
#include "board_variant.h"
#include "sys.h"

typedef void (*GPIO_Action_FuncPtr_t)(GPIO_TypeDef*, u32);

GPIO_Action_FuncPtr_t GPIO_FuncList[] = {
	LL_GPIO_ResetOutputPin,
	LL_GPIO_SetOutputPin,
	LL_GPIO_TogglePin,
};

void GPIO_Debug_Init(void) {
	LL_GPIO_InitTypeDef GPIO_InitStruct;
	LL_GPIO_StructInit(&GPIO_InitStruct);

	GPIO_InitStruct.Pin		   = DEBUG_TX_PIN;
	GPIO_InitStruct.Mode	   = LL_GPIO_MODE_ALTERNATE;
	GPIO_InitStruct.Speed	   = LL_GPIO_SPEED_FREQ_MEDIUM;
	GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
	GPIO_InitStruct.Pull	   = LL_GPIO_PULL_NO;
	GPIO_InitStruct.Alternate  = DEBUG_TX_RX_AF;
	LL_GPIO_Init(DEBUG_TX_RX_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = DEBUG_RX_PIN;
	LL_GPIO_Init(DEBUG_TX_RX_PORT, &GPIO_InitStruct);
}

void GPIO_Led_Init(void) {
	LL_GPIO_InitTypeDef GPIO_InitStruct;
	LL_GPIO_StructInit(&GPIO_InitStruct);

	GPIO_InitStruct.Pin		   = LED_PIN;
	GPIO_InitStruct.Mode	   = LL_GPIO_MODE_OUTPUT;
	GPIO_InitStruct.Speed	   = LL_GPIO_SPEED_FREQ_VERY_HIGH;
	GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
	GPIO_InitStruct.Pull	   = LL_GPIO_PULL_NO;
	LL_GPIO_Init(LED_PORT, &GPIO_InitStruct);
}

__INLINE void GPIO_Led_Set(void) {
	LL_GPIO_SetOutputPin(LED_PORT, LED_PIN);
}

__INLINE void GPIO_Led_Reset(void) {
	LL_GPIO_ResetOutputPin(LED_PORT, LED_PIN);
}

__INLINE void GPIO_Led_Toggle(void) {
	LL_GPIO_TogglePin(LED_PORT, LED_PIN);
}

void GPIO_Encoder_Init(void) {
	LL_GPIO_InitTypeDef GPIO_InitStruct;
	LL_GPIO_StructInit(&GPIO_InitStruct);

	GPIO_InitStruct.Pin		   = ENCODER_SDA_PIN | ENCODER_SCL_PIN;
	GPIO_InitStruct.Mode	   = LL_GPIO_MODE_ALTERNATE;
	GPIO_InitStruct.Speed	   = LL_GPIO_SPEED_FREQ_HIGH;
	GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_OPENDRAIN;
	GPIO_InitStruct.Pull	   = LL_GPIO_PULL_UP;
	GPIO_InitStruct.Alternate  = ENCODER_I2C_AF;
	LL_GPIO_Init(ENCODER_I2C_PORT, &GPIO_InitStruct);

	// DIR pin (PB6) — output push-pull, initial LOW (clockwise)
	LL_GPIO_ResetOutputPin(ENCODER_DIR_PORT, ENCODER_DIR_PIN);
	LL_GPIO_StructInit(&GPIO_InitStruct);
	GPIO_InitStruct.Pin		   = ENCODER_DIR_PIN;
	GPIO_InitStruct.Mode	   = LL_GPIO_MODE_OUTPUT;
	GPIO_InitStruct.Speed	   = LL_GPIO_SPEED_FREQ_LOW;
	GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
	GPIO_InitStruct.Pull	   = LL_GPIO_PULL_NO;
	LL_GPIO_Init(ENCODER_DIR_PORT, &GPIO_InitStruct);
}

void GPIO_Encoder_DeInit(void) {
	LL_GPIO_InitTypeDef GPIO_InitStruct;
	LL_GPIO_StructInit(&GPIO_InitStruct);

	GPIO_InitStruct.Mode	   = LL_GPIO_MODE_ANALOG;
	GPIO_InitStruct.Speed	   = LL_GPIO_SPEED_FREQ_LOW;
	GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
	GPIO_InitStruct.Pull	   = LL_GPIO_PULL_NO;

	GPIO_InitStruct.Pin = ENCODER_SDA_PIN | ENCODER_SCL_PIN;
	LL_GPIO_Init(ENCODER_I2C_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = ENCODER_DIR_PIN;
	LL_GPIO_Init(ENCODER_DIR_PORT, &GPIO_InitStruct);
}

void GPIO_Encoder_Dir_Set(bool clockwise) {
	if (clockwise) {
		LL_GPIO_ResetOutputPin(ENCODER_DIR_PORT, ENCODER_DIR_PIN);
	} else {
		LL_GPIO_SetOutputPin(ENCODER_DIR_PORT, ENCODER_DIR_PIN);
	}
}

static void GPIO_PwmPinInit(GPIO_TypeDef* port, u32 pin, u32 alternate, u32 speed) {
	LL_GPIO_InitTypeDef init;
	LL_GPIO_StructInit(&init);
	init.Pin		= pin;
	init.Mode		= LL_GPIO_MODE_ALTERNATE;
	init.Speed		= speed;
	init.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
	init.Pull		= LL_GPIO_PULL_NO;
	init.Alternate	= alternate;
	LL_GPIO_Init(port, &init);
}

void GPIO_Pwm_Init(void) {
	// PC13 is current-limited by the backup domain; keep its edge rate low.
	GPIO_PwmPinInit(MOSFET_UH_PORT, MOSFET_UH_PIN, MOSFET_UH_AF, LL_GPIO_SPEED_FREQ_VERY_HIGH);
	GPIO_PwmPinInit(MOSFET_UL_PORT, MOSFET_UL_PIN, MOSFET_UL_AF, LL_GPIO_SPEED_FREQ_LOW);
	GPIO_PwmPinInit(MOSFET_VH_PORT, MOSFET_VH_PIN, MOSFET_VH_AF, LL_GPIO_SPEED_FREQ_VERY_HIGH);
	GPIO_PwmPinInit(MOSFET_VL_PORT, MOSFET_VL_PIN, MOSFET_VL_AF, LL_GPIO_SPEED_FREQ_VERY_HIGH);
	GPIO_PwmPinInit(MOSFET_WH_PORT, MOSFET_WH_PIN, MOSFET_WH_AF, LL_GPIO_SPEED_FREQ_VERY_HIGH);
	GPIO_PwmPinInit(MOSFET_WL_PORT, MOSFET_WL_PIN, MOSFET_WL_AF, LL_GPIO_SPEED_FREQ_VERY_HIGH);
}

void GPIO_Mosfet_Init(void) {
	// all gates are driven LOW before the pins leave the reset (floating input) state
	GPIO_Mosfet_AllOff();

	LL_GPIO_InitTypeDef GPIO_InitStruct;
	LL_GPIO_StructInit(&GPIO_InitStruct);

	GPIO_InitStruct.Mode	   = LL_GPIO_MODE_OUTPUT;
	GPIO_InitStruct.Speed	   = LL_GPIO_SPEED_FREQ_VERY_HIGH;
	GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
	GPIO_InitStruct.Pull	   = LL_GPIO_PULL_DOWN;

	GPIO_InitStruct.Pin = MOSFET_UH_PIN;
	LL_GPIO_Init(MOSFET_UH_PORT, &GPIO_InitStruct);

	// PC13 is fed through the backup domain power switch (3mA), the datasheet limits it to 2MHz
	GPIO_InitStruct.Pin	  = MOSFET_UL_PIN;
	GPIO_InitStruct.Speed = LL_GPIO_SPEED_FREQ_LOW;
	LL_GPIO_Init(MOSFET_UL_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Speed = LL_GPIO_SPEED_FREQ_VERY_HIGH;
	GPIO_InitStruct.Pin	  = MOSFET_VH_PIN;
	LL_GPIO_Init(MOSFET_VH_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = MOSFET_VL_PIN;
	LL_GPIO_Init(MOSFET_VL_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = MOSFET_WH_PIN;
	LL_GPIO_Init(MOSFET_WH_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = MOSFET_WL_PIN;
	LL_GPIO_Init(MOSFET_WL_PORT, &GPIO_InitStruct);
}

void GPIO_Mosfet_DeInit(void) {
	GPIO_Mosfet_AllOff();

	LL_GPIO_InitTypeDef GPIO_InitStruct;
	LL_GPIO_StructInit(&GPIO_InitStruct);

	GPIO_InitStruct.Mode	   = LL_GPIO_MODE_ANALOG;
	GPIO_InitStruct.Speed	   = LL_GPIO_SPEED_FREQ_LOW;
	GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
	GPIO_InitStruct.Pull	   = LL_GPIO_PULL_DOWN;

	GPIO_InitStruct.Pin = MOSFET_UH_PIN;
	LL_GPIO_Init(MOSFET_UH_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = MOSFET_UL_PIN;
	LL_GPIO_Init(MOSFET_UL_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = MOSFET_VH_PIN;
	LL_GPIO_Init(MOSFET_VH_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = MOSFET_VL_PIN;
	LL_GPIO_Init(MOSFET_VL_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = MOSFET_WH_PIN;
	LL_GPIO_Init(MOSFET_WH_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = MOSFET_WL_PIN;
	LL_GPIO_Init(MOSFET_WL_PORT, &GPIO_InitStruct);
}

void GPIO_Mosfet_AllOff(void) {
	LL_GPIO_ResetOutputPin(MOSFET_UH_PORT, MOSFET_UH_PIN);
	LL_GPIO_ResetOutputPin(MOSFET_UL_PORT, MOSFET_UL_PIN);
	LL_GPIO_ResetOutputPin(MOSFET_VH_PORT, MOSFET_VH_PIN);
	LL_GPIO_ResetOutputPin(MOSFET_VL_PORT, MOSFET_VL_PIN);
	LL_GPIO_ResetOutputPin(MOSFET_WH_PORT, MOSFET_WH_PIN);
	LL_GPIO_ResetOutputPin(MOSFET_WL_PORT, MOSFET_WL_PIN);
}

/**
 * The high and the low gate of one half-bridge must never be ON at the same time (shoot-through).
 * The L6387ED interlocks HIN/LIN internally, but the opposite gate is dropped here as well
 * so that the pin state always matches the real driver output.
 */
void GPIO_Mosfet_UH_Set(bool on) {
	LL_GPIO_ResetOutputPin(MOSFET_UL_PORT, MOSFET_UL_PIN);
	GPIO_FuncList[on ? GPIO_SET : GPIO_RST](MOSFET_UH_PORT, MOSFET_UH_PIN);
}

void GPIO_Mosfet_UL_Set(bool on) {
	LL_GPIO_ResetOutputPin(MOSFET_UH_PORT, MOSFET_UH_PIN);
	GPIO_FuncList[on ? GPIO_SET : GPIO_RST](MOSFET_UL_PORT, MOSFET_UL_PIN);
}

void GPIO_Mosfet_VH_Set(bool on) {
	LL_GPIO_ResetOutputPin(MOSFET_VL_PORT, MOSFET_VL_PIN);
	GPIO_FuncList[on ? GPIO_SET : GPIO_RST](MOSFET_VH_PORT, MOSFET_VH_PIN);
}

void GPIO_Mosfet_VL_Set(bool on) {
	LL_GPIO_ResetOutputPin(MOSFET_VH_PORT, MOSFET_VH_PIN);
	GPIO_FuncList[on ? GPIO_SET : GPIO_RST](MOSFET_VL_PORT, MOSFET_VL_PIN);
}

void GPIO_Mosfet_WH_Set(bool on) {
	LL_GPIO_ResetOutputPin(MOSFET_WL_PORT, MOSFET_WL_PIN);
	GPIO_FuncList[on ? GPIO_SET : GPIO_RST](MOSFET_WH_PORT, MOSFET_WH_PIN);
}

void GPIO_Mosfet_WL_Set(bool on) {
	LL_GPIO_ResetOutputPin(MOSFET_WH_PORT, MOSFET_WH_PIN);
	GPIO_FuncList[on ? GPIO_SET : GPIO_RST](MOSFET_WL_PORT, MOSFET_WL_PIN);
}

void GPIO_CurrSens_Init(void) {
	LL_GPIO_InitTypeDef GPIO_InitStruct;
	LL_GPIO_StructInit(&GPIO_InitStruct);

	GPIO_InitStruct.Mode = LL_GPIO_MODE_ANALOG;
	GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;

	GPIO_InitStruct.Pin = CURR_SENS_U_PINS;
	LL_GPIO_Init(CURR_SENS_U_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = CURR_SENS_V_PINS;
	LL_GPIO_Init(CURR_SENS_V_PORT, &GPIO_InitStruct);

	GPIO_InitStruct.Pin = CURR_SENS_W_PINS;
	LL_GPIO_Init(CURR_SENS_W_PORT, &GPIO_InitStruct);
}

void GPIO_Pot_Init(void) {
	LL_GPIO_InitTypeDef GPIO_InitStruct;
	LL_GPIO_StructInit(&GPIO_InitStruct);

	GPIO_InitStruct.Pin	 = POT_PIN;
	GPIO_InitStruct.Mode = LL_GPIO_MODE_ANALOG;
	GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
	LL_GPIO_Init(POT_PORT, &GPIO_InitStruct);
}