#include "game.h"

#include <termios.h>
#include <unistd.h>

#define DELIMITER ";"

#define MAX_ROW_LENGTH (1024)
#define ASCII_COUNT    (256)
#define MAX_STEPS      (5)
#define OBJECTS_COUNT  (PELLETS_COUNT)

#define ARRAY_LENGTH(a) ((sizeof(a)) / (sizeof(a[0])))

#define MAX(a, b)          (a) > (b) ? (a) : (b)
#define MIN(a, b)          (a) < (b) ? (a) : (b)
#define CLAMP(x, min, max) MIN((max), MAX((min), (x)))

#define CALCULATE_PLAYER_RADIUS(walked) (1 + (u8) (((walked) / (MAX_STEPS))))

#define CLEAR_SCREEN      printf("\033[1;1H\033[2J")
#define CLEAR_BUFFER(buf) memset(buf, 0, sizeof(*buf))

/**************** Estruturas privadas ***************************/

/* Só por que eu queria retornar dois valores de uma vez numa função :d */
typedef struct tuple_t {
    void* first;
    void* second;
} tuple_t;

typedef struct vec_tuple_t {
    vec2_t first;
    vec2_t second;
} vec_tuple_t;

typedef enum direction_t {
    UP = 0,
    RIGHT,
    DOWN,
    LEFT,
    DIRECTION_COUNT,
} direction_t;

typedef enum {
    TILE_EMPTY,
    TILE_WALL,
    TILE_PLAYER,
    TILE_GHOST,
    TILE_PELLET,
} tile_type_t;

/********************************************************/

/********** Variáveis privadas ***********************/

static tile_type_t tile_table[ASCII_COUNT] = {
        ['X'] = TILE_WALL,
        ['P'] = TILE_PLAYER,
        ['R'] = TILE_GHOST,
        ['B'] = TILE_GHOST,
        ['G'] = TILE_GHOST,
        ['Y'] = TILE_GHOST,
        ['1'] = TILE_PELLET,
        ['2'] = TILE_PELLET,
        ['3'] = TILE_PELLET,
        ['4'] = TILE_PELLET,
        ['5'] = TILE_PELLET,
        ['6'] = TILE_PELLET,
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

static char* death_file_path = "assets/death/pacman.mp4";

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

/*****************************************************/

/*
 ***********************************************************
 *                                                         *
 *                 Funções Privadas                        *
 *                                                         *
 ***********************************************************
 */

static inline tile_type_t
_get_tile_type(char c) {
    return tile_table[(uchar) c];
}

static tuple_t
_get_width_and_height(FILE* f) {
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

void
_check_victory_condition(game_state_t state) {
    if (state == GAME_OVER) {
        printf("Jogador colidiu com o fantasma!\n");
        return;
    }

    if (state == GAME_WIN) {
        printf("O jogador encontrou todas as pastilhas!\n");
        return;
    }
}

static vec_tuple_t
_calculate_window(vec2_t p_pos, u8 r, u64 width, u64 height) {
    vec2_t window_start = {
            .x = p_pos.x - r,
            .y = p_pos.y - r,
    };

    vec2_t window_end = {
            .x = p_pos.x + r,
            .y = p_pos.y + r,
    };

    window_start.x = CLAMP(window_start.x, 0, width - 1);
    window_start.y = CLAMP(window_start.y, 0, height - 1);
    window_end.x   = CLAMP(window_end.x, 0, width - 1);
    window_end.y   = CLAMP(window_end.y, 0, height - 1);

    return (vec_tuple_t) {
            .first  = window_start,
            .second = window_end,
    };
}

static bool
_is_entity(u8 tile) {
    bool is_pellet = _get_tile_type(tile) == TILE_PELLET;
    bool is_ghost  = _get_tile_type(tile) == TILE_GHOST;
    bool is_player = _get_tile_type(tile) == TILE_PLAYER;
    return is_pellet || is_ghost || is_player;
}

static void
_print_entity(u8 tile) {
    bool is_pellet = _get_tile_type(tile) == TILE_PELLET;
    bool is_ghost  = _get_tile_type(tile) == TILE_GHOST;
    bool is_player = _get_tile_type(tile) == TILE_PLAYER;

    if (is_player) {
        printf(COLOR_WHITE "P" COLOR_RESET);
        return;
    }

    if (is_ghost) {
        switch (tile) {
        case 'R': printf(COLOR_RED "R" COLOR_RESET); break;
        case 'B': printf(COLOR_BLUE "B" COLOR_RESET); break;
        case 'Y': printf(COLOR_YELLOW "Y" COLOR_RESET); break;
        case 'G': printf(COLOR_GREEN "G" COLOR_RESET); break;
        default:  break;
        }
        return;
    }

    if (is_pellet) {
        printf(COLOR_CYAN "%d" COLOR_RESET, tile - '0');
    }
}

/*
 ***********************************************************
 *                                                         *
 *                 funções públicas                        *
 *                                                         *
 ***********************************************************
 */

/**************** Game Setup **********************************/
void
game_init(game_t* game) {
    kermit_context_init(&game->ctx, game->network_interface_name);
    load_map(&game->map, game->file_map);
    player_init(&game->player, &game->map);
    ghosts_init(game->ghosts, &game->map);
    pellets_init(game->pellets, &game->map);
    game->is_game_over = false;
}

void
game_destroy(game_t* game) {
    kermit_context_destroy(&game->ctx);
    unload_map(&game->map);
}

void
game_render_buffer_init(render_buffer_t* render) {
    render->tiles                = NULL;
    render->visualization_height = 0;
    render->visualization_width  = 0;
}

void
game_render_buffer_destroy(render_buffer_t* render) {
    if (render->tiles) {
        free(render->tiles);
    }
    render->visualization_height = 0;
    render->visualization_width  = 0;
}

void
load_map(map_t* map, char* file_map) {
    FILE* f = fopen(file_map, "rb");
    if (f == NULL) {
        log_panic("PANIC! Couldn't open file map: %s\n", file_map);
    }

    tuple_t t   = _get_width_and_height(f);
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

void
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
/**************************************************************/

/******************* Game Logic *******************************/
u8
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

void
game_client_run(kermit_context_t* ctx) {
    disable_canonical_terminal();

    game_state_t    state = GAME_RUNNING;
    render_buffer_t buf;
    game_render_buffer_init(&buf);

    game_receive_initialization(ctx, &buf);
    game_render(&buf);

    while (state == GAME_RUNNING) {
        u8 movement = read_keyboard_input();
        kermit_send_move(ctx, movement);
        kermit_wait_ack_nack_error(ctx);

        kermit_receive_file(ctx, "assets/recebidos/");
        game_recv_visualization(ctx, &buf);
        game_render(&buf);

        state = game_receive_state(ctx);
    }
    _check_victory_condition(state);

    game_render_buffer_destroy(&buf);
    enable_canonical_terminal();
    printf("Jogo terminou!\n");
}

void
game_server_run(game_t* game) {
    disable_canonical_terminal();

    kermit_context_t* ctx     = &game->ctx;
    player_t*         player  = &game->player;
    map_t*            map     = &game->map;
    pellet_t*         pellets = game->pellets;
    ghost_t*          ghosts  = game->ghosts;

    u8    expected[] = {MSG_MOVE_UP, MSG_MOVE_DOWN, MSG_MOVE_LEFT, MSG_MOVE_RIGHT};
    usize len        = ARRAY_LENGTH(expected);

    time_t timeout   = TIMEOUT_MS;
    bool   found_all = false;

    game_send_initialization(game);

    // #ifdef DEBUG
    //     debug_server_render(game);
    // #endif

    while (1) {
        u8 move = kermit_recv_expected(ctx, expected, len, timeout * 100);

        update_player(map, player, move);
        update_ghosts(map, ghosts);
        bool  collided   = has_collided(player, ghosts, ctx);
        isize pellet_idx = found_pellet(player, pellets, ctx);

        game_should_send_file(collided, pellet_idx, game);
        game_send_visualization(game);

        found_all = found_all_pellets(player, pellets, ctx);
        game_send_state(ctx, collided, found_all);

        if (collided || found_all) {
            break;
        }

        // #ifdef DEBUG
        //         debug_server_render(game);
        // #endif
    }
    enable_canonical_terminal();
    printf("Jogo terminou!\n");
}

void
update_ghosts(map_t* map, ghost_t* ghosts) {
    for (usize i = 0; i < GHOSTS_COUNT; i++) {
        ghost_t* g            = &ghosts[i];
        vec2_t   new_position = {0};

        if (g->type == BLUE) {
            new_position = vec2_add(g->position, directions[g->direction]);
            char c       = map->board[new_position.y][new_position.x];
            bool is_wall = _get_tile_type(c) == TILE_WALL;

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
            bool is_wall = _get_tile_type(c) == TILE_WALL;

            if (!is_wall) {
                g->position = new_position;
            } else { /* Se bateu na parede muda de direção */
                u8 dir       = (g->direction + DIRECTION_COUNT - 1) % DIRECTION_COUNT;
                g->direction = dir;
            }
        }

        if (g->type == YELLOW) {
            i32 dir      = rand() % DIRECTION_COUNT;
            new_position = vec2_add(g->position, directions[dir]);
            char c       = map->board[new_position.y][new_position.x];
            bool is_wall = _get_tile_type(c) == TILE_WALL;

            if (!is_wall) {
                g->position = new_position;
            }
        }

        if (g->type == GREEN) {
            new_position = vec2_add(g->position, directions[g->direction]);
            char c       = map->board[new_position.y][new_position.x];
            bool is_wall = _get_tile_type(c) == TILE_WALL;

            if (!is_wall) {
                g->position = new_position;
            } else {
                i8 turn      = g->last_turn == 1 ? -1 : 1;
                g->last_turn = turn;
                g->direction = (g->direction + DIRECTION_COUNT + turn) % DIRECTION_COUNT;
            }
        }
    }
}

void
update_player(map_t* map, player_t* player, u8 type) {
    vec2_t new_position = {0};
    switch (type) {
    case MSG_MOVE_UP:    new_position = vec2_add(player->position, directions[UP]); break;
    case MSG_MOVE_DOWN:  new_position = vec2_add(player->position, directions[DOWN]); break;
    case MSG_MOVE_LEFT:  new_position = vec2_add(player->position, directions[LEFT]); break;
    case MSG_MOVE_RIGHT: new_position = vec2_add(player->position, directions[RIGHT]); break;
    }

    char c       = map->board[new_position.y][new_position.x];
    bool is_wall = _get_tile_type(c) == TILE_WALL;
    if (is_wall) { /* Se for parede não atualiza steps */
        return;
    }

    player->position = new_position;
    player->steps++;
    u8 radius      = CALCULATE_PLAYER_RADIUS(player->steps);
    player->radius = CLAMP(radius, 1, map->width);
}

bool
has_collided(player_t* player, ghost_t* ghosts, kermit_context_t* ctx) {
    for (usize i = 0; i < GHOSTS_COUNT; i++) {
        ghost_t* ghost = &ghosts[i];
        if (vec2_equal(player->position, ghost->position)) {
            return true;
        }
    }
    return false;
}

isize
found_pellet(player_t* player, pellet_t* pellets, kermit_context_t* ctx) {
    for (usize i = 0; i < PELLETS_COUNT; i++) {
        pellet_t* p = &pellets[i];
        if (!p->found && vec2_equal(p->position, player->position)) {
            p->found = true;
            return i;
        }
    }
    return -1;
}

bool
found_all_pellets(player_t* player, pellet_t* pellets, kermit_context_t* ctx) {
    for (usize i = 0; i < PELLETS_COUNT; i++) {
        pellet_t* p = &pellets[i];
        if (!p->found) {
            return false;
        }
    }
    return true;
}
/**************************************************************/

/*********************** Entities *****************************/
void
player_init(player_t* player, map_t* map) {
    u32 x = rand() % map->width;
    u32 y = rand() % map->height;

    bool is_wall = _get_tile_type(map->board[y][x]) == TILE_WALL;
    while (is_wall) {
        x = rand() % map->width;
        y = rand() % map->height;
    }

    player->position.x = x;
    player->position.y = y;
    player->steps      = 0;
    player->radius     = 1;
}

void
ghosts_init(ghost_t* ghosts, map_t* map) {
    for (usize i = 0; i < GHOSTS_COUNT; i++) {
        u32 x = rand() % map->width;
        u32 y = rand() % map->height;

        char c         = map->board[y][x];
        bool is_wall   = _get_tile_type(c) == TILE_WALL;
        bool is_player = _get_tile_type(c) == TILE_PLAYER;
        while (is_wall || is_player) {
            x = rand() % map->width;
            y = rand() % map->height;
        }

        ghost_t* ghost    = &ghosts[i];
        ghost->direction  = 0;
        ghost->last_turn  = -1;
        ghost->position.x = x;
        ghost->position.y = y;
        ghost->type       = i % GHOSTS_COUNT;
    }
}

void
pellets_init(pellet_t* pellets, map_t* map) {
    for (usize i = 0; i < PELLETS_COUNT; i++) {
        u32 x = rand() % map->width;
        u32 y = rand() % map->height;

        char c         = map->board[y][x];
        bool is_wall   = _get_tile_type(c) == TILE_WALL;
        bool is_player = _get_tile_type(c) == TILE_PLAYER;
        bool is_ghost  = _get_tile_type(c) == TILE_GHOST;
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
/**************************************************************/

/***************** Game Protocol ******************************/
void
game_should_send_file(bool collided, isize pellet_idx, game_t* game) {
    kermit_context_t* ctx     = &game->ctx;
    pellet_t*         pellets = game->pellets;

    if (collided) {
        kermit_send_file(ctx, death_file_path, MSG_FILE_TYPE_VIDEO, "pacman");
        return;
    }

    if (pellet_idx != -1) {
        pellet_t* p = &pellets[pellet_idx];
        log_debug("Achou arquivo %s", p->file_path);

        char file_name[32] = {0};
        u8   file_type     = file_type_to_msg[pellet_idx];

        sprintf(file_name, "%ld", pellet_idx + 1);
        kermit_send_file(ctx, p->file_path, file_type, file_name);
        return;
    }

    kermit_send_no_file(ctx);
    kermit_wait_ack_nack_error(ctx);
}

void
game_send_visualization(game_t* game) {
    kermit_context_t* ctx     = &game->ctx;
    player_t*         player  = &game->player;
    map_t*            map     = &game->map;
    ghost_t*          ghosts  = game->ghosts;
    pellet_t*         pellets = game->pellets;

    vec_tuple_t t = _calculate_window(player->position, player->radius, map->width, map->height);
    vec2_t      start = t.first;
    vec2_t      end   = t.second;

    u8    data[MSG_DATA_SIZE] = {0};
    usize data_len            = 0;
    for (i64 y = start.y; y <= end.y; y++) {
        for (i64 x = start.x; x <= end.x; x++) {
            u8 tile = map->board[y][x];

            for (usize i = 0; i < GHOSTS_COUNT; i++) {
                ghost_t* g = &ghosts[i];
                if (x == g->position.x && y == g->position.y) {
                    switch (g->type) {
                    case RED:   tile = 'R'; break;
                    case GREEN: tile = 'G'; break;
                    case BLUE:  tile = 'B'; break;
                    case YELLOW:
                        tile = 'Y';
                        break;
                        break;
                    }
                }
            }

            for (usize i = 0; i < PELLETS_COUNT; i++) {
                pellet_t* p = &pellets[i];
                if (!p->found && x == p->position.x && y == p->position.y) {
                    tile = '1' + i;
                    break;
                }
            }

            if (x == player->position.x && y == player->position.y) {
                tile = 'P';
            }

            data[data_len] = tile;
            data_len++;
            if (data_len == MSG_DATA_SIZE) {
                NEW_PACKET(msg);
                BUILD_PACKET_DATA(MSG_DATA_SIZE, ctx->send_seq, MSG_VISUALIZATION, data, msg);
                COPY_PACKET(msg, game->ctx.last_msg);

                log_debug("[Server] Enviando MSG_VISUALIZATION");
                debug_packet_header(msg);

                kermit_send_packet(game->ctx.socket_fd, msg);
                kermit_wait_ack_nack_error(&game->ctx);
                data_len = 0;
            }
        }
    }

    if (data_len > 0) { /* Restante dos tiles */
        NEW_PACKET(msg);
        BUILD_PACKET_DATA(data_len, ctx->send_seq, MSG_VISUALIZATION, data, msg);
        COPY_PACKET(msg, game->ctx.last_msg);

        log_debug("[Server] Enviando MSG_VISUALIZATION");
        debug_packet_header(msg);

        kermit_send_packet(game->ctx.socket_fd, msg);
        kermit_wait_ack_nack_error(&game->ctx);
    }

    memset(data, 0, MSG_DATA_SIZE);
    data[0] = (u8) (end.x - start.x + 1);
    data[1] = (u8) (end.y - start.y + 1);

    NEW_PACKET(msg);
    BUILD_PACKET_DATA(2, ctx->send_seq, MSG_VISUALIZATION_END, data, msg);
    COPY_PACKET(msg, ctx->last_msg);

    log_debug("[Server] Enviando MSG_VISUALIZATION_END");
    debug_packet_header(msg);

    kermit_send_packet(ctx->socket_fd, msg);
    kermit_wait_ack_nack_error(ctx);
}

void
game_send_state(kermit_context_t* ctx, bool collided, bool found_all_pellets) {
    if (collided) {
        kermit_send_game_over(ctx);
    }
    if (found_all_pellets) {
        kermit_send_game_win(ctx);
    }
    if (!collided && !found_all_pellets) {
        kermit_send_game_running(ctx);
    }
    kermit_wait_ack_nack_error(ctx);
}

void
game_send_initialization(game_t* game) {
    NEW_PACKET(msg);
    u8    data[MSG_DATA_SIZE] = {0};
    usize data_len            = 0;

    map_t*    m = &game->map;
    player_t* p = &game->player;

    vec_tuple_t t            = _calculate_window(p->position, p->radius, m->width, m->height);
    vec2_t      window_start = t.first;
    vec2_t      window_end   = t.second;

    for (i64 y = window_start.y; y <= window_end.y; y++) {
        for (i64 x = window_start.x; x <= window_end.x; x++) {
            u8 tile = m->board[y][x];

            for (usize i = 0; i < PELLETS_COUNT; i++) {
                pellet_t* p = &game->pellets[i];
                if (!p->found && p->position.x == x && p->position.y == y) {
                    tile = '0' + i;
                    break;
                }
            }

            for (usize i = 0; i < GHOSTS_COUNT; i++) {
                if (game->ghosts[i].position.x == x && game->ghosts[i].position.y == y) {
                    switch (game->ghosts[i].type) {
                    case RED:    tile = 'R'; break;
                    case BLUE:   tile = 'B'; break;
                    case YELLOW: tile = 'Y'; break;
                    case GREEN:  tile = 'G'; break;
                    }
                    break;
                }
            }

            if (x == p->position.x && y == p->position.y) {
                tile = 'P';
            }

            data[data_len] = tile;
            data_len++;
        }
    }

    data[9]  = (u8) m->width;
    data[10] = (u8) m->height;
    data[11] = (u8) (window_end.x - window_start.x + 1);
    data[12] = (u8) (window_end.y - window_start.y + 1);

    BUILD_PACKET_DATA(13, game->ctx.send_seq, MSG_INITIALIZATION, data, msg);
    COPY_PACKET(msg, game->ctx.last_msg);

    log_debug("[Server] Enviado MSG_INITIALIZATION");
    debug_packet_header(msg);

    kermit_send_packet(game->ctx.socket_fd, msg);
    kermit_wait_ack_nack_error(&game->ctx);
}

void
game_recv_visualization(kermit_context_t* ctx, render_buffer_t* buf) {
    NEW_PACKET(msg);
    bool   done       = false;
    time_t timeout    = TIMEOUT_MS;
    usize  tile_count = 0;

    while (!done) {
        if (kermit_receive_packet(ctx->socket_fd, msg, timeout) == -1)
            continue;

        if (!kermit_is_crc_correct(msg)) {
            kermit_send_nack(ctx);
            continue;
        }

        if (KERMIT_GET_SEQ(msg) != ctx->recv_seq) {
            continue;
        }

        // log_debug("[Client] Recebido MSG_VISUALIZATION | MSG_VISUALIZATION_END");
        // debug_packet_header(msg);

        kermit_confirm_message_received(ctx);

        u8  type = KERMIT_GET_TYPE(msg);
        u8  size = KERMIT_GET_SIZE(msg);
        u8* data = KERMIT_GET_DATA(msg);

        switch (type) {
        case MSG_VISUALIZATION:
            for (usize i = 0; i < size; i++) {
                buf->tiles[tile_count] = data[i];
                tile_count++;
            }
            break;

        case MSG_VISUALIZATION_END:
            buf->visualization_width  = data[0];
            buf->visualization_height = data[1];
            done                      = true;
            break;
        }
    }
    return;
}

game_state_t
game_receive_state(kermit_context_t* ctx) {
    u8     expected[] = {MSG_GAME_OVER, MSG_GAME_RUNNING, MSG_GAME_WIN};
    usize  len        = ARRAY_LENGTH(expected);
    time_t timeout    = TIMEOUT_MS;

    // log_debug("[Client] Recebido MSG_GAME_STATE");
    u8 type = kermit_recv_expected(ctx, expected, len, timeout);
    if (type == TYPE_ERROR) {
        log_panic("[game_receive_state] Estado do jogo não recebido");
    }

    switch (type) {
    case MSG_GAME_OVER:    return GAME_OVER;
    case MSG_GAME_WIN:     return GAME_WIN;
    case MSG_GAME_RUNNING: return GAME_RUNNING;
    default:               return GAME_OVER;
    }
}

void
game_receive_initialization(kermit_context_t* ctx, render_buffer_t* buffer) {
    log_debug("[client] Esperando por INITIALIZATION...");

    u8     attempt = 1;
    time_t timeout = TIMEOUT_MS;
    NEW_PACKET(msg);

    while (attempt <= MAX_RETRIES) {
        if (kermit_receive_packet(ctx->socket_fd, msg, timeout) == -1) {
            attempt++;
            timeout *= 2;
            continue;
        }

        if (!kermit_is_crc_correct(msg)) {
            kermit_send_nack(ctx);
            continue;
        }

        if (KERMIT_GET_SEQ(msg) != ctx->recv_seq) {
            continue;
        }

        if (KERMIT_GET_TYPE(msg) != MSG_INITIALIZATION) {
            continue;
        }
        // log_debug("[client] recebido INITIALIZATION");
        // debug_packet_header(msg);

        kermit_confirm_message_received(ctx);
        break;
    }

    u8* data       = KERMIT_GET_DATA(msg);
    u8  map_width  = data[9];
    u8  map_height = data[10];
    buffer->tiles  = (u8*) malloc(sizeof(u8) * map_width * map_height);
    if (buffer->tiles == NULL) {
        log_panic("ERRO! Não foi possível alocar memória para renderização");
    }

    for (isize i = 0; i < KERMIT_GET_SIZE(msg) - 4; i++) {
        buffer->tiles[i] = data[i];
    }
    buffer->visualization_width  = data[11];
    buffer->visualization_height = data[12];
}
/**************************************************************/

/********************** Game Renderization ********************/
void
game_render(render_buffer_t* buf) {
    CLEAR_SCREEN;
    for (usize y = 0; y < buf->visualization_height; y++) {
        for (usize x = 0; x < buf->visualization_width; x++) {
            u8 tile = buf->tiles[y * buf->visualization_width + x];

            if (_is_entity(tile)) {
                _print_entity(tile);
            }

            if (tile == '0') {
                printf(COLOR_DARK_GRAY "0" COLOR_RESET);
            }

            if (tile == 'X') {
                printf(COLOR_WHITE "X" COLOR_RESET);
            }
        }
        putchar('\n');
    }
}
/**************************************************************/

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