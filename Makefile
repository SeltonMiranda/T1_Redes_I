CFLAGS = -Wall -Wextra -Werror -pedantic --std=c99 \
         -Wno-packed-bitfield-compat \
         -Wno-unused-function \
         -Wno-unused-parameter
SERVER_FLAGS = -DDEBUG -DSERVER_SIDE
BUILD_DIR = build
BIN_DIR = bin
SRC_DIR = src

CLIENT = $(BIN_DIR)/client
SERVER = $(BIN_DIR)/server

ALL_SRCS            = $(wildcard $(SRC_DIR)/*.c)
COMMON_SRC          = $(filter-out $(SRC_DIR)/client.c $(SRC_DIR)/server.c, $(ALL_SRCS))
COMMON_OBJS_CLIENT  = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/client/%.o, $(COMMON_SRC))
COMMON_OBJS_SERVER  = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/server/%.o, $(COMMON_SRC))

NOME_ENTREGA = GRR20235686-GRR20235688

.PHONY: all clean debug format server client entrega

all: format $(CLIENT) $(SERVER)

$(CLIENT): $(BUILD_DIR)/client/client.o $(COMMON_OBJS_CLIENT)
	@mkdir -p $(BIN_DIR)
	gcc $(CFLAGS) $^ -o $@

$(SERVER): $(BUILD_DIR)/server/server.o $(COMMON_OBJS_SERVER)
	@mkdir -p $(BIN_DIR)
	gcc $(CFLAGS) $^ -o $@

$(BUILD_DIR)/client/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	gcc $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/server/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	gcc $(CFLAGS) $(SERVER_FLAGS) -c $< -o $@

clean:
	@echo "Limpando arquivos..."
	rm -rf $(BUILD_DIR) $(BIN_DIR)

debug: CFLAGS += -g
debug: all

format:
	@echo "Formatando código..."
	find . -regex '.*\.\(c\|h\)$$' -exec clang-format -i {} \;

entrega:
	tar -czf $(NOME_ENTREGA).tgz \
		src/ assets/ Makefile .clang-format .editorconfig relatorio.pdf