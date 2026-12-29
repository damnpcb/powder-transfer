BUILD ?= build
OPT   ?= -O2 -g
CC   = arm-none-eabi-gcc
CPU  = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CFLAGS = $(CPU) -std=gnu11 $(OPT) -Wall -Wextra -ffunction-sections -fdata-sections \
         -DSTM32F401xE -Icmsis/include -Ilib/sterownik/src
SRC  = $(wildcard src/*.c lib/sterownik/src/*.c) cmsis/system_stm32f4xx.c cmsis/startup_stm32f401xe.s
OBJ  = $(addprefix $(BUILD)/,$(addsuffix .o,$(SRC)))

all: $(BUILD)/firmware.bin
$(BUILD)/firmware.elf: $(OBJ) cmsis/STM32F401RE.ld
	$(CC) $(CPU) $(OBJ) -Tcmsis/STM32F401RE.ld --specs=nano.specs --specs=nosys.specs \
	  -Wl,--gc-sections -lm -o $@
	arm-none-eabi-size $@
$(BUILD)/firmware.bin: $(BUILD)/firmware.elf
	arm-none-eabi-objcopy -O binary $< $@
$(BUILD)/%.o: %
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@
flash: $(BUILD)/firmware.bin
	st-flash --reset write $< 0x08000000
clean:
	rm -rf build
.PHONY: all flash clean
