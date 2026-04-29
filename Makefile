CFLAGS = -Wall -Wextra -Werror -pedantic --std=c99 \
			 -Wno-packed-bitfield-compat \
			 -Wno-unused-function \
			 -Wno-unused-parameter
BUILD_DIR = build
BIN_DIR = bin
SRC_DIR = src

# Executáveis principais
CLIENT = $(BIN_DIR)/client
SERVER = $(BIN_DIR)/server

# Fontes
ALL_SRCS = $(wildcard $(SRC_DIR)/*.c)
COMMON_SRC = $(filter-out $(SRC_DIR)/client.c $(SRC_DIR)/server.c, $(ALL_SRCS))
COMMON_OBJS = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/%.o, $(COMMON_SRC))

.PHONY: all clean debug format server client

all: format $(CLIENT) $(SERVER)

$(CLIENT): $(BUILD_DIR)/client.o $(COMMON_OBJS)
	@mkdir -p $(BIN_DIR)
	gcc $(CFLAGS) $^ -o $@

$(SERVER): $(BUILD_DIR)/server.o $(COMMON_OBJS)
	@mkdir -p $(BIN_DIR)
	gcc $(CFLAGS) $^ -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	gcc $(CFLAGS) -c $< -o $@

# --- UTILITÁRIOS ---

clean:
	@echo "Limpando arquivos..."
	rm -rf $(BUILD_DIR) $(BIN_DIR)

debug: CFLAGS += -g -DDEBUG
debug: all

format:
	@echo "Formatando código..."
	find . -regex '.*\.\(c\|h\)$$' -exec clang-format -i {} \;