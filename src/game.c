/**
 * Falta:
 * - Verificar colisões
 * - Verificar condição de vitória
 * - Determinar se o PACMAN terá uma ou várias vidas
 * - Ajeitar a 'IA' horrível dos fantasmas
 * - Enviar/receber arquivo
 * - O que fazer na perda de conexão entre cliente e servidor
 * - Outras coisas que eu não lembro
 *
 * Como testar:
 * 1. Na raiz do projeto, digite: make
 * 2. Entre no modo superusuário, digitando: sudo su
 * 3. rode o script: ./scripts/test_env.sh
 * 4. em dois terminais separados:
 *      ./scripts/run_server.sh e ./scripts/run_client.sh
 *
 * Caso queira ver o debug:
 * 1.faça: make clean, depois: make debug
 * 2.refaça o passo 2 acima até o 4.
 *
 * obs: Se você fizer make enquanto está como superusuário,
 * dependendo do seu editor de texto, ele pode bloquear o salvamento do
 * arquivo, diante disso digite: 'sudo chown -R $USER:$USER .' na raíz
 * do projeto.
 */

#include "game.h"

#include <termios.h>
#include <unistd.h>

#define DELIMITER ";"

#define MAX_ROW_LENGTH (1024)
#define ASCII_COUNT    (256)
#define MAX_STEPS      (5)
#define OBJECTS_COUNT  (PELLETS_COUNT)

/**
 * A macro CLAMP serve para deixar valores dentro de determinado intervalo.
 * Por exemplo, seja x = 10 e min = 5 e max = 8, CLAMP(x, min, max) retorna
 * o valor 8. Se x = 6, então retorna 6.
 *
 * Ela é muito útil em jogos, quando queremos que certos números permaneçam
 * em uma certa faixa de valores.
 */
#define MAX(a, b)          (a) > (b) ? (a) : (b)
#define MIN(a, b)          (a) < (b) ? (a) : (b)
#define CLAMP(x, min, max) MIN((max), MAX((min), (x)))

#define CALCULATE_PLAYER_RADIUS(walked) (1 + (u8) (((walked) / (MAX_STEPS))))

#define CLEAR_SCREEN      printf("\033[1;1H\033[2J")
#define CLEAR_BUFFER(buf) memset(buf, 0, sizeof(*buf))

/* Só por que eu queria retornar dois valores de uma vez numa função :d*/
typedef struct tuple_t {
    void* first;
    void* second;
} tuple_t;

typedef enum direction_t {
    UP = 0,
    RIGHT,
    DOWN,
    LEFT,
    DIRECTION_COUNT
} direction_t;

typedef enum {
    TILE_EMPTY,
    TILE_WALL,
    TILE_PLAYER,
    TILE_GHOST,
} tile_type_t;

static tile_type_t tile_table[ASCII_COUNT] = {
        ['X'] = TILE_WALL,
        ['P'] = TILE_PLAYER,
        ['R'] = TILE_GHOST,
        ['B'] = TILE_GHOST,
        ['G'] = TILE_GHOST,
        ['Y'] = TILE_GHOST,
};

static const vec2_t directions[DIRECTION_COUNT] = {
        [UP]    = {.x = 0, .y = -1},
        [RIGHT] = {.x = 1, .y = 0},
        [DOWN]  = {.x = 0, .y = 1},
        [LEFT]  = {.x = -1, .y = 0},
};

static char* objects_path[OBJECTS_COUNT] = {
        "assets/objects/1.txt",
        "assets/objects/2.txt",
        "assets/objects/3.jpg",
        "assets/objects/4.jpg",
        "assets/objects/5.mp4",
        "assets/objects/6.mp4",
};

static const u8 file_type_to_msg[OBJECTS_COUNT] = {
        [0] = MSG_FILE_TYPE_TEXT,
        [1] = MSG_FILE_TYPE_TEXT,
        [2] = MSG_FILE_TYPE_IMAGE,
        [3] = MSG_FILE_TYPE_IMAGE,
        [4] = MSG_FILE_TYPE_VIDEO,
        [5] = MSG_FILE_TYPE_VIDEO,
};

static const u8 keyboardInput[ASCII_COUNT] = {
        ['w'] = MSG_MOVE_UP,
        ['A'] = MSG_MOVE_UP,
        ['s'] = MSG_MOVE_DOWN,
        ['B'] = MSG_MOVE_DOWN,
        ['a'] = MSG_MOVE_LEFT,
        ['D'] = MSG_MOVE_LEFT,
        ['d'] = MSG_MOVE_RIGHT,
        ['C'] = MSG_MOVE_RIGHT,
};

/*
 ***********************************************************
 *                                                         *
 *                 Funções Privadas                        *
 *                                                         *
 ***********************************************************
 */

static u8
read_keyboard_input() {
    i32 ch = -1;
    ch     = getchar();
    /* Lidar com as setas do teclado. Veja 'escape codes' */
    if (ch == 27) {
        getchar();
        ch = getchar();
    }
    return keyboardInput[ch];
}

static inline tile_type_t
get_tile_type(char c) {
    return tile_table[(unsigned char) c];
}

static void
unload_map(map_t* map) {
    for (usize y = 0; y < map->height; y++) {
        free(map->board[y]);
        map->board[y] = NULL;
    }
    free(map->board);
    map->board  = NULL;
    map->height = 0;
    map->width  = 0;
}

static tuple_t
get_width_and_height(FILE* f) {
    char  line[MAX_ROW_LENGTH] = {0};
    u64   rows                 = 0;
    u64   cols                 = 0;
    char* token                = NULL;
    if (fgets(line, MAX_ROW_LENGTH, f)) {
        rows++;
        token = strtok(line, DELIMITER);
        while (token != NULL) {
            cols++;
            token = strtok(NULL, DELIMITER);
        }
    }
    while (fgets(line, MAX_ROW_LENGTH, f)) {
        rows++;
    }
    rewind(f);
    return (tuple_t) {
            (void*) cols,
            (void*) rows,
    };
}

/**
 * Função para carregar o mapa a partir de um arquivo CSV.
 */
static void
load_map(map_t* map, char* file_map) {
    FILE* f = fopen(file_map, "rb");
    if (f == NULL) {
        log_panic("PANIC! Couldn't open file map: %s\n", file_map);
    }

    tuple_t t   = get_width_and_height(f);
    map->width  = (u64) t.first;
    map->height = (u64) t.second;

    map->board = (char**) malloc(sizeof(char*) * map->height);
    if (map->board == NULL) {
        log_panic("PANIC! Couldn't allocate memory for map");
    }

    char line[MAX_ROW_LENGTH] = {0};
    u32  row                  = 0;
    while (fgets(line, MAX_ROW_LENGTH, f) && row < map->height) {
        map->board[row] = (char*) malloc(sizeof(char) * map->width);
        if (map->board[row] == NULL) {
            log_panic("PANIC! Couldn't allocate memory for map");
        }

        u32 col                     = 0;
        line[strcspn(line, "\r\n")] = 0;
        char* token                 = strtok(line, DELIMITER);
        while (token != NULL && col < map->width) {
            map->board[row][col] = token[0];
            col++;
            token = strtok(NULL, DELIMITER);
        }
        row++;
    }
    fclose(f);
}

static void
player_init(player_t* player, map_t* map) {
    u32 x = rand() % map->width;
    u32 y = rand() % map->height;

    // loop até encontrar uma posição que não seja parede
    bool is_wall = get_tile_type(map->board[y][x]) == TILE_WALL;
    while (is_wall) {
        x = rand() % map->width;
        y = rand() % map->height;
    }

    player->position.x = x;
    player->position.y = y;
    player->steps      = 0;
    player->radius     = 1;
}

static void
ghosts_init(ghost_t* ghosts, map_t* map) {
    for (usize i = 0; i < GHOSTS_COUNT; i++) {
        u32 x = rand() % map->width;
        u32 y = rand() % map->height;

        /* Encontrar uma posição que não seja parede ou jogador  */
        char c         = map->board[y][x];
        bool is_wall   = get_tile_type(c) == TILE_WALL;
        bool is_player = get_tile_type(c) == TILE_PLAYER;
        while (is_wall || is_player) {
            x = rand() % map->width;
            y = rand() % map->height;
        }

        ghost_t* ghost    = &ghosts[i];
        ghost->direction  = 0;
        ghost->position.x = x;
        ghost->position.y = y;
        ghost->type       = i % GHOSTS_COUNT;
    }
}

static void
pellets_init(pellet_t* pellets, map_t* map) {
    for (usize i = 0; i < PELLETS_COUNT; i++) {
        u32 x = rand() % map->width;
        u32 y = rand() % map->height;

        /* Encontrar uma posição que não seja fantasma, jogador ou parede */
        char c         = map->board[y][x];
        bool is_wall   = get_tile_type(c) == TILE_WALL;
        bool is_player = get_tile_type(c) == TILE_PLAYER;
        bool is_ghost  = get_tile_type(c) == TILE_GHOST;
        while (is_wall || is_player || is_ghost) {
            x = rand() % map->width;
            y = rand() % map->height;
        }

        pellet_t* pellet   = &pellets[i];
        pellet->position.x = x;
        pellet->position.y = y;
        pellet->found      = false;
        pellet->file_path  = objects_path[i];
    }
}

/*
 * Falta:
 * - Movimentação do fantasma verde (não entendi a especificação do trabalho)
 * - detectar colisões entre fantasmas e jogador
 *
 * ideia melhor para refatoração -> cada fantasma tem uma função de
 * comportamento, com uma lookup table de ponteiros para funções.
 */
static void
update_ghosts(map_t* map, ghost_t* ghosts) {
    for (usize i = 0; i < GHOSTS_COUNT; i++) {
        ghost_t* g            = &ghosts[i];
        vec2_t   new_position = {0};

        if (g->type == BLUE) {
            new_position = vec2_add(g->position, directions[g->direction]);
            char c       = map->board[new_position.y][new_position.x];
            bool is_wall = get_tile_type(c) == TILE_WALL;

            if (!is_wall) {
                g->position = new_position;
            } else { /* Se bateu na parede muda de direção */
                u8 dir       = (g->direction + 1) % DIRECTION_COUNT;
                g->direction = dir;
            }
        }

        if (g->type == RED) {
            new_position = vec2_add(g->position, directions[g->direction]);
            char c       = map->board[new_position.y][new_position.x];
            bool is_wall = get_tile_type(c) == TILE_WALL;

            if (!is_wall) {
                g->position = new_position;
            } else { /* Se bateu na parede muda de direção */
                u8 dir = (g->direction + DIRECTION_COUNT - 1) % DIRECTION_COUNT;
                g->direction = dir;
            }
        }

        if (g->type == YELLOW) {
            i32 dir      = rand() % DIRECTION_COUNT;
            new_position = vec2_add(g->position, directions[dir]);
            char c       = map->board[new_position.y][new_position.x];
            bool is_wall = get_tile_type(c) == TILE_WALL;

            if (!is_wall) {
                g->position = new_position;
            }
        }

        // (FIX) Fantasma Verde
    }
}

/* Falta:
 * - Detectar colisão entre jogador e fantasma
 */
static void
update_player(map_t* map, player_t* player, u8 type) {
    vec2_t new_position = {0};
    switch (type) {
    case MSG_MOVE_UP:
        new_position = vec2_add(player->position, directions[UP]);
        break;
    case MSG_MOVE_DOWN:
        new_position = vec2_add(player->position, directions[DOWN]);
        break;
    case MSG_MOVE_LEFT:
        new_position = vec2_add(player->position, directions[LEFT]);
        break;
    case MSG_MOVE_RIGHT:
        new_position = vec2_add(player->position, directions[RIGHT]);
        break;
    }

    char c       = map->board[new_position.y][new_position.x];
    bool is_wall = get_tile_type(c) == TILE_WALL ? true : false;
    if (is_wall) { /* Se for parede não atualiza steps */
        return;
    }

    player->position = new_position;
    player->steps++;
    u8 radius      = CALCULATE_PLAYER_RADIUS(player->steps);
    player->radius = CLAMP(radius, 1, map->width);
}

/**
 * Retorna o índice da pastilha para ser usada para encontrar o nome do
 * arquivo que será enviado
 */
static isize
has_found_any_pellet(player_t* player, pellet_t* pellets) {
    for (usize i = 0; i < PELLETS_COUNT; i++) {
        pellet_t* p = &pellets[i];
        if (!p->found && vec2_equal(p->position, player->position)) {
            p->found = true;
            return i;
        }
    }
    return -1;
}

static void
recv_visualization(kermit_context_t* ctx, render_buffer_t* buf) {
    CLEAR_BUFFER(buf);
    NEW_PACKET(msg);
    bool   done    = false;
    time_t timeout = 5000;

    while (!done) {
        if (receive_packet(ctx->socket_fd, msg, timeout) == -1)
            continue;

        if (!is_crc_correct(msg)) {
            send_nack(ctx);
            continue;
        }

        if (KERMIT_GET_SEQ(msg) != ctx->recv_seq) {
            continue;
        }

        increment_recv_sequence(ctx);
        send_ack(ctx);
        increment_send_sequence(ctx);

        u8  type = KERMIT_GET_TYPE(msg);
        u8  size = KERMIT_GET_SIZE(msg);
        u8* data = KERMIT_GET_DATA(msg);

        switch (type) {
        case MSG_VISUALIZATION_START:
            buf->radius         = data[0];
            buf->window_start.x = data[1];
            buf->window_start.y = data[2];
            buf->window_end.x   = data[3];
            buf->window_end.y   = data[4];
            break;

        case MSG_VISUALIZATION:
            for (usize i = 0; i < size; i++) {
                buf->tiles[buf->tile_count++] = data[i];
            }
            break;

        case MSG_VISUALIZATION_END: break;

        case MSG_PLAYER:
            buf->player_position.x = data[0];
            buf->player_position.y = data[1];
            break;

        case MSG_ENTITY:
            {
                usize count = data[0];
                for (usize i = 0; i < count; i++) {
                    u8 idx                = buf->entity_count;
                    buf->entity_type[idx] = data[1 + i * 3];
                    buf->entities[idx].x  = data[2 + i * 3];
                    buf->entities[idx].y  = data[3 + i * 3];
                    buf->entity_count++;
                }
                done = true;
                break;
            }
        }
    }
}

/**
 * Renderiza o campo de visão do jogador no cliente.
 * Eu deveria ter feito a função de um jeito que ela sobrescrevesse (overlay) os
 * símbolos na tela. Da maneira que está, talvez seja complicada
 * de compreender.
 */
static void
render(render_buffer_t* buf) {
    vec2_t window = vec2_sub(buf->window_end, buf->window_start);
    CLEAR_SCREEN;

    /**
     * No buffer 'tiles', os dados começam na posição zero, por isso precisamos
     * de dx e dy (leia-se delta x e delta y). Para desenharmos o player e as
     * entidades, precisamos saber a posição absoluta (o cálculo do x e y), uma
     * vez que o cliente recebe as posições absolutas das entidades/player.
     *
     * Dessa forma, usa-se dx e dy para acessar o elemento correto no buffer
     * 'tiles' e as variáveis x,y para verificar se há um player/entidade.
     */
    for (i64 dy = 0; dy < window.y + 1; dy++) {
        i64 y = buf->window_start.y + dy;

        for (i64 dx = 0; dx < window.x + 1; dx++) {
            i64 x = buf->window_start.x + dx;

            /* Player */
            vec2_t p_position = buf->player_position;
            if (x == p_position.x && y == p_position.y) {
                printf(COLOR_WHITE "P" COLOR_RESET);
                continue;
            }

            /* Entidades */
            bool found = false;
            for (usize i = 0; i < buf->entity_count; i++) {
                vec2_t e_position = buf->entities[i];
                if (x == e_position.x && y == e_position.y) {
                    char c = buf->entity_type[i];
                    switch (c) {
                    case 'R': printf(COLOR_RED "R" COLOR_RESET); break;
                    case 'B': printf(COLOR_BLUE "B" COLOR_RESET); break;
                    case 'Y': printf(COLOR_YELLOW "Y" COLOR_RESET); break;
                    case 'G': printf(COLOR_GREEN "G" COLOR_RESET); break;
                    case '1':
                    case '2':
                    case '3':
                    case '4':
                    case '5':
                    case '6':
                        printf(COLOR_CYAN "%d" COLOR_RESET, c - '0');
                        break;
                    default: break;
                    }
                    found = true;
                    break;
                }
            }

            if (found) {
                continue;
            }

            char c = buf->tiles[dy * (window.x + 1) + dx];
            if (c == '0') {
                printf(COLOR_DARK_GRAY "0" COLOR_RESET);
            } else if (c == 'X') {
                printf(COLOR_WHITE "X" COLOR_RESET);
            }
            // putchar(buf->tiles[dy * (window.x + 1) + dx]);
        }
        putchar('\n');
    }
}

/*
 ***********************************************************
 *                                                         *
 *                 funções públicas                        *
 *                                                         *
 ***********************************************************
 */

/**
 * Inicializa o jogo no servidor. Manda MSG_INITIALIZATION até o cliente
 * fazer o handshake.
 */
void
game_init(game_t* game) {
    kermit_context_init(&game->ctx, game->network_interface_name);
    load_map(&game->map, game->file_map);
    player_init(&game->player, &game->map);
    ghosts_init(game->ghosts, &game->map);
    pellets_init(game->pellets, &game->map);

    send_initialization(&game->ctx);
    wait_ack_or_nack(&game->ctx);
    increment_send_sequence(&game->ctx);
}

void
game_destroy(game_t* game) {
    kermit_context_destroy(&game->ctx);
    unload_map(&game->map);
}

void
game_client_run(kermit_context_t* ctx) {
    disable_canonical_terminal();
    render_buffer_t buf;

    game_render_buffer_init(&buf);
    recv_visualization(ctx, &buf);
    render(&buf);

    while (1) {
        u8 movement = read_keyboard_input();
        send_move(ctx, movement);
        wait_ack_or_nack(ctx);
        increment_send_sequence(ctx);

        log_debug("Enviando mensagem: (%s) para o servidor",
                  type_to_string(movement));

        receive_file(ctx, "assets/recebidos/");

        recv_visualization(ctx, &buf);
        render(&buf);
    }

    enable_canonical_terminal();
}

/**
 * Loop do jogo no servidor. Espera por mensagens de movimento.
 */
void
game_server_run(game_t* game) {
    disable_canonical_terminal();

    u8 expected[] = {MSG_MOVE_UP, MSG_MOVE_DOWN, MSG_MOVE_LEFT, MSG_MOVE_RIGHT};
    usize  len    = sizeof(expected) / sizeof(expected[0]);
    time_t timeout = 5000;

#ifdef DEBUG
    debug_server_render(game);
#endif

    game_send_visualization(game);
    while (1) {
        u8 move = recv_expected(&game->ctx, expected, len, timeout);
        increment_recv_sequence(&game->ctx);
        send_ack(&game->ctx);
        increment_send_sequence(&game->ctx);

        update_player(&game->map, &game->player, move);
        update_ghosts(&game->map, game->ghosts);

        isize pellet_idx = has_found_any_pellet(&game->player, game->pellets);
        if (pellet_idx != -1) {
            char* file_path     = game->pellets[pellet_idx].file_path;
            char  file_name[32] = {0};

            log_debug("Achou arquivo %s", file_path);

            sprintf(file_name, "%ld", pellet_idx + 1);
            send_file(&game->ctx,
                      file_path,
                      file_type_to_msg[pellet_idx],
                      file_name);
        } else {
            send_no_file(&game->ctx);
            wait_ack_or_nack(&game->ctx);
            increment_send_sequence(&game->ctx);
        }

        game_send_visualization(game);
#ifdef DEBUG
        debug_server_render(game);
#endif
    }

    enable_canonical_terminal();
}

/**
 * Interpretação dos bytes:
 * 1. Envia-se MSG_VISUALIZATION_START, a mensagem que comunica ao cliente que
 * irá começar o envio do campo de visão do jogador. O conteúdo da mensagem é:
 * byte 0 -> raio do campo de visão do jogador
 * byte 1 -> coordenada, no eixo x, do início da janela
 * byte 2 -> coordenada, no eixo y, do início da janela
 * byte 3 -> coordenada, no eixo x, do final da janela
 * byte 4 -> coordenada, no eixo y, do final da janela
 *
 * 2. Envia-se MSG_VISUALIZATION a qual possui os blocos (tiles) presentes no
 * mapa naquela janela. Como pode ser muito grande, envia-se várias mensagens.
 * Os dados do mapa são mandados em ordem row-major.
 *
 * 3. Envia-se MSG_VISUALIZATION_END para indicar que os blocos terminaram.
 * Não tem dados.
 *
 * 4. Envia-se MSG_PLAYER, com os bytes:
 * byte 0 -> posição absoluta do jogador no eixo x
 * byte 1 -> posição absoluta do jogador no eixo y
 *
 * 5. Envia-se MSG_ENTITY, que envia informações sobre as entidades do jogo.
 * Usa-se a seguinte interpretação do conteúdo da mensagem:
 * byte 1 + i -> Tipo da entidade (fantasma/pastilha)
 * byte 2 + i -> posição absoluta da entidade no eixo x
 * byte 3 + i -> posição absoluta da entidade no eixo y
 * para 0 <= i <= Quantidade de entidades dentro do campo de visão.
 * PERCEBA QUE ao todo, temos 10 entidades (excluindo o jogador), como usa-se
 * 3 bytes por entidade, logo precisamos de 30 bytes. Usa-se o byte 0 para
 * sabermos quantas entidades estão dentro da janela. Dessa forma, todas as
 * entidades cabem numa única mensagem.
 *
 * A função está enorme, há muito código repetido. Provavelmente dá para
 * enxugá-la.
 */

// (FIX) mudar para MSG_INITIALIZATION
void
game_send_visualization(game_t* game) {
    kermit_context_t* ctx    = &game->ctx;
    player_t*         player = &game->player;
    map_t*            map    = &game->map;

    vec2_t window_start = {
            .x = player->position.x - player->radius,
            .y = player->position.y - player->radius,
    };

    vec2_t window_end = {
            .x = player->position.x + player->radius,
            .y = player->position.y + player->radius,
    };

    /*
     * Talvez fazer só map->width/heigth seja suficiente mas daí teria que
     * mudar no cliente.
     */
    window_start.x = CLAMP(window_start.x, 0, map->width - 1);
    window_start.y = CLAMP(window_start.y, 0, map->height - 1);
    window_end.x   = CLAMP(window_end.x, 0, map->width - 1);
    window_end.y   = CLAMP(window_end.y, 0, map->height - 1);

    /**
     * -------------------------------------------------------
     * MSG_VISUALIZATION_START
     * -------------------------------------------------------
     */
    {
        u8 data[MSG_DATA_SIZE] = {0};
        data[0]                = (u8) player->radius;
        data[1]                = (u8) window_start.x;
        data[2]                = (u8) window_start.y;
        data[3]                = (u8) window_end.x;
        data[4]                = (u8) window_end.y;

        NEW_PACKET(pkt);
        BUILD_PACKET_DATA(5, ctx->send_seq, MSG_VISUALIZATION_START, data, pkt);
        COPY_PACKET(pkt, ctx->last_msg);
        send_packet(ctx->socket_fd, pkt);
        wait_ack_or_nack(ctx);
        increment_send_sequence(ctx);
    }

    /**
     * -------------------------------------------------------
     * MSG_VISUALIZATION (tiles)
     * -------------------------------------------------------
     */
    {
        u8    buf[MSG_DATA_SIZE];
        usize buf_len = 0;

        for (i64 y = window_start.y; y <= window_end.y; y++) {
            for (i64 x = window_start.x; x <= window_end.x; x++) {
                buf[buf_len++] = map->board[y][x];

                /* Se preencheu toda a mensagem, envia */
                if (buf_len == MSG_DATA_SIZE) {
                    NEW_PACKET(pkt);
                    BUILD_PACKET_DATA(MSG_DATA_SIZE,
                                      ctx->send_seq,
                                      MSG_VISUALIZATION,
                                      buf,
                                      pkt);
                    COPY_PACKET(pkt, ctx->last_msg);
                    send_packet(ctx->socket_fd, pkt);
                    wait_ack_or_nack(ctx);
                    increment_send_sequence(ctx);
                    buf_len = 0;
                }
            }
        }

        /* O que sobrou */
        if (buf_len > 0) {
            NEW_PACKET(pkt);
            BUILD_PACKET_DATA(
                    buf_len, ctx->send_seq, MSG_VISUALIZATION, buf, pkt);
            COPY_PACKET(pkt, ctx->last_msg);
            send_packet(ctx->socket_fd, pkt);
            wait_ack_or_nack(ctx);
            increment_send_sequence(ctx);
        }
    }

    /**
     * -------------------------------------------------------
     * MSG_VISUALIZATION_END
     * -------------------------------------------------------
     */
    {
        NEW_PACKET(pkt);
        BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_VISUALIZATION_END, pkt);
        COPY_PACKET(pkt, ctx->last_msg);
        send_packet(ctx->socket_fd, pkt);
        wait_ack_or_nack(ctx);
        increment_send_sequence(ctx);
    }

    /**
     * -------------------------------------------------------
     * MSG_PLAYER
     * -------------------------------------------------------
     */
    {
        u8 data[MSG_DATA_SIZE] = {0};
        data[0]                = (u8) player->position.x;
        data[1]                = (u8) player->position.y;

        NEW_PACKET(pkt);
        BUILD_PACKET_DATA(2, ctx->send_seq, MSG_PLAYER, data, pkt);
        COPY_PACKET(pkt, ctx->last_msg);
        send_packet(ctx->socket_fd, pkt);
        wait_ack_or_nack(ctx);
        increment_send_sequence(ctx);
    }

    /**
     * -------------------------------------------------------
     * MSG_ENTITY
     * -------------------------------------------------------
     */
    {
        u8 buf[MSG_DATA_SIZE] = {0};
        u8 count              = 0;
        u8 r                  = player->radius;

        // byte 0 reservado para quantidade de entidades
        usize buf_len = 1;

        static const char ghost_chars[] = {
                [RED] = 'R', [GREEN] = 'G', [BLUE] = 'B', [YELLOW] = 'Y'};

        // -------------------------
        // Fantasmas
        // -------------------------
        for (usize i = 0; i < GHOSTS_COUNT; i++) {
            ghost_t* g = &game->ghosts[i];

            i64 dx = g->position.x - player->position.x;
            i64 dy = g->position.y - player->position.y;

            /* Verifica se a entidade está dentro da janela do player */
            if (dx < -r || dx > r || dy < -r || dy > r) {
                continue;
            }

            buf[buf_len] = ghost_chars[g->type];
            buf_len++;
            buf[buf_len] = (u8) g->position.x;
            buf_len++;
            buf[buf_len] = (u8) g->position.y;
            buf_len++;
            count++;
        }

        /**
         * -------------------------
         * Pastilhas
         * -------------------------
         */
        for (usize i = 0; i < PELLETS_COUNT; i++) {
            pellet_t* pl = &game->pellets[i];

            if (pl->found) {
                continue;
            }

            i64 dx = pl->position.x - player->position.x;
            i64 dy = pl->position.y - player->position.y;

            /* Verifica se a entidade está dentro da janela do player */
            if (dx < -r || dx > r || dy < -r || dy > r) {
                continue;
            }

            buf[buf_len] = (u8) ('1' + i);
            buf_len++;
            buf[buf_len] = (u8) pl->position.x;
            buf_len++;
            buf[buf_len] = (u8) pl->position.y;
            buf_len++;
            count++;
        }
        buf[0] = count;

        NEW_PACKET(pkt);
        BUILD_PACKET_DATA(buf_len, ctx->send_seq, MSG_ENTITY, buf, pkt);
        COPY_PACKET(pkt, ctx->last_msg);
        send_packet(ctx->socket_fd, pkt);
        wait_ack_or_nack(ctx);
        increment_send_sequence(ctx);
    }
}

void
game_render_buffer_init(render_buffer_t* render) {
    CLEAR_BUFFER(render);
}

/*
 ***********************************************************
 *                                                         *
 *                        Depuração                        *
 *                                                         *
 ***********************************************************
 */

void
debug_game_map(game_t* game) {
    map_t* map = &game->map;
    for (usize y = 0; y < map->height; y++) {
        for (usize x = 0; x < map->width; x++) {
            printf("%c", map->board[y][x]);
        }
        printf("\n");
    }
}

void
debug_server_render(game_t* game) {
    map_t*    map = &game->map;
    player_t* p   = &game->player;
    for (i64 y = 0; y < (i64) map->height; y++) {
        for (i64 x = 0; x < (i64) map->width; x++) {
            if (p->position.x == x && p->position.y == y) {
                putchar('P');
                continue;
            }

            bool     ghost_here = false;
            ghost_t* g          = NULL;
            for (usize i = 0; i < GHOSTS_COUNT; i++) {
                g = &game->ghosts[i];
                if (g->position.x == x && g->position.y == y) {
                    switch (g->type) {
                    case RED:    putchar('R'); break;
                    case GREEN:  putchar('G'); break;
                    case BLUE:   putchar('B'); break;
                    case YELLOW: putchar('Y'); break;
                    default:     break;
                    }
                    ghost_here = true;
                    break;
                }
            }

            if (ghost_here) {
                continue;
            }

            bool pellet_here = false;
            for (usize i = 0; i < PELLETS_COUNT; i++) {
                pellet_t* pl = &game->pellets[i];
                if (!pl->found && pl->position.x == x && pl->position.y == y) {
                    printf("%zu", i + 1);
                    pellet_here = true;
                }
            }

            if (pellet_here) {
                continue;
            }

            printf("%c", map->board[y][x] == '0' ? ' ' : map->board[y][x]);
        }
        putchar('\n');
    }
}
