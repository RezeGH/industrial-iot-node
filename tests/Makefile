# Host unit tests for the pure logic (no ESP-IDF needed).
#   make -C tests          build and run
#   make -C tests clean

FW      := ../firmware/components
CFLAGS  := -std=c11 -Wall -Wextra -Werror -O1 \
           -I$(FW)/processing/include -I$(FW)/alarm/include
SRCS    := test_logic.c \
           $(FW)/processing/processing_core.c \
           $(FW)/alarm/alarm_logic.c

test_logic: $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -lm -o $@
	./$@

clean:
	rm -f test_logic

.PHONY: clean
