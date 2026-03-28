CFLAGS = -Wall -Wextra -Werror -pedantic --std=c99

MAIN = main

BUILD_DIR = build
OBJECTS = $(patsubst %.c, $(BUILD_DIR)/%.o, $(MAIN))

.PHONY: all clean debug


all: clean $(MAIN)

$(MAIN): main.c
	gcc -o $(MAIN) $^ $(CFLAGS)

#$(BUILD_DIR)/%.o: $(MAIN).c
#	mkdir -p $(dir $@)
#	gcc $(CFLAGS) -c $< -o $@

clean:
	@echo "Limpando arquivos..."
	rm -rf $(BUILD_DIR) $(MAIN) *.gch

debug: CFLAGS+=-g
debug: CFLAGS+=-DDEBUG
debug: clean $(MAIN)