# make test    every unit test, with the address and undefined-behaviour checkers
# make mutate  breaks the code on purpose and checks that the tests notice
# make demo    simulated ring: all three sensors, measuring plan, memory, sending, recording file
# make arm     compiles the library for the nRF54L15 processor core (needs arm-none-eabi-gcc)
WARN = -std=c11 -Wall -Wextra -Wshadow -Wstrict-prototypes -Werror
SAN = -fsanitize=address,undefined -fno-sanitize-recover=all
HOST = $(WARN) -g -O1 -D_DEFAULT_SOURCE -D_DARWIN_C_SOURCE $(SAN) -Iinclude -Itests
PYTHON ?= python3
TESTS = max86141 lis2dux12 tmp119 clockfit record pack at25sl store send pulse beats oxygen duty
LIB = $(wildcard src/*.c)
HEAD = $(wildcard include/*.h tests/*.h)

.PHONY: test mutate demo arm clean
test: $(TESTS:%=build/test_%)
	@for t in $^; do echo "== $$t"; ./$$t || exit 1; done
build/test_%: tests/test_%.c $(LIB) $(HEAD)
	@mkdir -p build
	$(CC) $(HOST) $< $(LIB) -lm -o $@
build/sim_ring: examples/sim_ring.c $(LIB) $(HEAD)
	@mkdir -p build
	$(CC) $(HOST) $< $(LIB) -lm -o $@
demo: build/sim_ring
	./build/sim_ring build/demo.opb build/demo.messages
mutate:
	$(PYTHON) tests/mutate.py
arm:
	@mkdir -p build/arm
	for f in $(LIB); do arm-none-eabi-gcc $(WARN) -Wdouble-promotion -Os -mcpu=cortex-m33 -mthumb -mfloat-abi=hard -mfpu=fpv5-sp-d16 \
	  -ffunction-sections -Iinclude -c $$f -o build/arm/$$(basename $$f .c).o || exit 1; done
	arm-none-eabi-size build/arm/*.o
clean:
	rm -rf build
