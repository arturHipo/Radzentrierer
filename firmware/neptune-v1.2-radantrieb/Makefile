# Braucht arm-none-eabi-gcc sowie die CMSIS-Dateien von ARM und ST:
#   git clone --depth 1 https://github.com/ARM-software/CMSIS_5
#   git clone --depth 1 https://github.com/STMicroelectronics/cmsis_device_f1
CMSIS ?= CMSIS_5/CMSIS/Core/Include
DEVICE ?= cmsis_device_f1/Include
CXX = arm-none-eabi-g++
FLAGS = -mcpu=cortex-m3 -mthumb -DSTM32F103xE -O2 -g -std=gnu++14 -Wall -Wextra \
  -fno-exceptions -fno-rtti -fno-threadsafe-statics -ffunction-sections -fdata-sections \
  -isystem $(CMSIS) -isystem $(DEVICE)
SRC = $(wildcard src/*.cpp)

elegoo.bin: build/fw.bin werkzeug/verpacken.py
	python3 werkzeug/verpacken.py $< $@
build/fw.bin: build/fw.elf
	arm-none-eabi-objcopy -O binary $< $@
build/fw.elf: $(SRC) $(wildcard src/*.h) neptune.ld
	mkdir -p build
	$(CXX) $(FLAGS) $(SRC) -nostartfiles -Wl,--gc-sections -Wl,-T,neptune.ld --specs=nano.specs --specs=nosys.specs -o $@
	arm-none-eabi-size $@
test:
	mkdir -p build
	g++ -std=c++14 -Wall -Wextra -fsanitize=undefined test/test_logik.cpp src/bedienung.cpp -o build/test && build/test
.PHONY: test
