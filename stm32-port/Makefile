# Makefile for the STM32G0B1RET6 PDU firmware.
#
#   ./tools/fetch_hal.sh     # once: download the pinned STM32CubeG0 sources
#   make                     # build build/pdu.elf, .hex and .bin
#   make test                # host unit tests: PDU logic, VBUS/USB gate, UART consoles (gcc)
#   make flash               # program over SWD with STM32CubeProgrammer
#   make clean
#
# Pass extra defines with EXTRA_DEFS, for example
#   make EXTRA_DEFS="-DBUZZER_PASSIVE_PWM=1"
#
# PC10 VBUS_SENSE was added per the schematic dated 2027-01-01; BOARD_DEFS
# defines BOARD_PINS_CONFIRMED by default. `make BOARD_DEFS=` builds without
# it (main.c then warns).

TARGET    := pdu
BUILD_DIR := build
DRIVERS   := Drivers

PREFIX ?= arm-none-eabi-
CC      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE    := $(PREFIX)size
HOST_CC ?= gcc

HAL_SRC_DIR := $(DRIVERS)/STM32G0xx_HAL_Driver/Src

APP_SRCS := $(wildcard Core/Src/*.c)

HAL_SRCS := \
  $(HAL_SRC_DIR)/stm32g0xx_hal.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_adc.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_adc_ex.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_cortex.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_dma.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_dma_ex.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_exti.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_fdcan.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_flash.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_flash_ex.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_gpio.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_iwdg.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_pwr.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_pwr_ex.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_rcc.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_rcc_ex.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_tim.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_tim_ex.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_uart.c \
  $(HAL_SRC_DIR)/stm32g0xx_hal_uart_ex.c \
  $(DRIVERS)/CMSIS/Device/ST/STM32G0xx/Source/Templates/system_stm32g0xx.c

ASM_SRCS := $(DRIVERS)/CMSIS/Device/ST/STM32G0xx/Source/Templates/gcc/startup_stm32g0b1xx.s

LDSCRIPT := STM32G0B1RETX_FLASH.ld

MCU  := -mcpu=cortex-m0plus -mthumb
BOARD_DEFS ?= -DBOARD_PINS_CONFIRMED
DEFS := -DUSE_HAL_DRIVER -DSTM32G0B1xx $(BOARD_DEFS) $(EXTRA_DEFS)
INCS := \
  -ICore/Inc \
  -I$(DRIVERS)/STM32G0xx_HAL_Driver/Inc \
  -I$(DRIVERS)/CMSIS/Device/ST/STM32G0xx/Include \
  -I$(DRIVERS)/CMSIS/Include

OPT    ?= -Os
CFLAGS := $(MCU) $(DEFS) $(INCS) $(OPT) -g3 -std=gnu11 -Wall \
          -ffunction-sections -fdata-sections -MMD -MP
APP_WARN := -Wextra -Wshadow -Wdouble-promotion
ASFLAGS := $(MCU) -x assembler-with-cpp
LDFLAGS := $(MCU) -T$(LDSCRIPT) --specs=nano.specs --specs=nosys.specs \
           -Wl,-Map=$(BUILD_DIR)/$(TARGET).map,--cref -Wl,--gc-sections \
           -Wl,--print-memory-usage

APP_OBJS := $(addprefix $(BUILD_DIR)/app/,$(notdir $(APP_SRCS:.c=.o)))
HAL_OBJS := $(addprefix $(BUILD_DIR)/hal/,$(notdir $(HAL_SRCS:.c=.o)))
ASM_OBJS := $(addprefix $(BUILD_DIR)/hal/,$(notdir $(ASM_SRCS:.s=.o)))
OBJS     := $(APP_OBJS) $(HAL_OBJS) $(ASM_OBJS)

vpath %.c $(sort $(dir $(HAL_SRCS)))
vpath %.s $(sort $(dir $(ASM_SRCS)))

.PHONY: all clean test flash check-drivers

all: check-drivers $(BUILD_DIR)/$(TARGET).elf $(BUILD_DIR)/$(TARGET).hex $(BUILD_DIR)/$(TARGET).bin

check-drivers:
	@test -f $(HAL_SRC_DIR)/stm32g0xx_hal.c || \
	  { echo "STM32CubeG0 sources missing: run ./tools/fetch_hal.sh first"; exit 1; }

$(BUILD_DIR)/app/%.o: Core/Src/%.c | $(BUILD_DIR)/app
	$(CC) -c $(CFLAGS) $(APP_WARN) $< -o $@

$(BUILD_DIR)/hal/%.o: %.c | $(BUILD_DIR)/hal
	$(CC) -c $(CFLAGS) $< -o $@

$(BUILD_DIR)/hal/%.o: %.s | $(BUILD_DIR)/hal
	$(CC) -c $(ASFLAGS) $< -o $@

$(BUILD_DIR)/$(TARGET).elf: $(OBJS) $(LDSCRIPT)
	$(CC) $(OBJS) $(LDFLAGS) -o $@
	$(SIZE) $@

$(BUILD_DIR)/%.hex: $(BUILD_DIR)/%.elf
	$(OBJCOPY) -O ihex $< $@

$(BUILD_DIR)/%.bin: $(BUILD_DIR)/%.elf
	$(OBJCOPY) -O binary -S $< $@

$(BUILD_DIR)/app $(BUILD_DIR)/hal $(BUILD_DIR)/test:
	mkdir -p $@

# Host-side unit tests: the hardware-independent logic, then the VBUS
# debounce and USB gate against fake USB/RCC registers with USB_DEVICE_ENABLE
# 0 and 1, then both UART drivers against a fake USART, once per
# DEBUG:HARNESS enable combination. tests/stubs comes first so its main.h
# replaces the HAL one.
UART_TEST_CONFIGS := 1:1 1:0 0:1 0:0

test: | $(BUILD_DIR)/test
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -ICore/Inc \
	  tests/test_pdu_logic.c Core/Src/pdu_logic.c -o $(BUILD_DIR)/test/test_pdu_logic
	./$(BUILD_DIR)/test/test_pdu_logic
	set -e; for usb in 0 1; do \
	  $(HOST_CC) -std=c11 -Wall -Wextra -Werror -Itests/stubs -ICore/Inc \
	    -DUSB_DEVICE_ENABLE=$$usb \
	    tests/test_vbus_usb.c Core/Src/vbus_detect.c Core/Src/usb_gate.c \
	    -o $(BUILD_DIR)/test/test_vbus_usb; \
	  ./$(BUILD_DIR)/test/test_vbus_usb; \
	done
	set -e; for ms in 1 50; do \
	  $(HOST_CC) -std=c11 -Wall -Wextra -Werror -Itests/stubs -ICore/Inc \
	    -DUSB_DEVICE_ENABLE=1 -DVBUS_DEBOUNCE_MS=$$ms \
	    tests/test_vbus_usb.c Core/Src/vbus_detect.c Core/Src/usb_gate.c \
	    -o $(BUILD_DIR)/test/test_vbus_usb; \
	  ./$(BUILD_DIR)/test/test_vbus_usb; \
	done
	set -e; for cfg in $(UART_TEST_CONFIGS); do \
	  $(HOST_CC) -std=c11 -Wall -Wextra -Werror -Itests/stubs -ICore/Inc \
	    -DDEBUG_UART_ENABLE=$${cfg%:*} -DHARNESS_UART_ENABLE=$${cfg#*:} \
	    tests/test_uart_console.c Core/Src/debug_uart.c Core/Src/harness_uart.c \
	    -o $(BUILD_DIR)/test/test_uart_console; \
	  ./$(BUILD_DIR)/test/test_uart_console; \
	done

# Program over SWD (ST-Link, STDC14) with STM32CubeProgrammer's CLI.
flash: all
	STM32_Programmer_CLI -c port=SWD -w $(BUILD_DIR)/$(TARGET).hex -v -rst

clean:
	rm -rf $(BUILD_DIR)

-include $(wildcard $(BUILD_DIR)/*/*.d)
