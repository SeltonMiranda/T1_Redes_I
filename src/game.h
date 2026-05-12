/**
 * TODO: Arrumar log de mensagens
 */

#ifndef __GAME__
#define __GAME__

#include "kermit.h"

#define PELLETS_COUNT (6)
#define GHOSTS_COUNT  (4)
#define MAX_ENTITIES  (PELLETS_COUNT + GHOSTS_COUNT)

/* Mapa default de acordo com a especificação do trabalho */
#define DEFAULT_MAP "assets/levels/mundo.csv"

/**
 * mapa do jogo.
 */
typedef struct map_t {
    char** board;  /* matriz de caracteres */
    u64    width;  /* comprimento do mapa */
    u64    height; /* altura do mapa */
} map_t;

typedef struct pellet_t {
    vec2_t position;
    bool   found;     /* Se já foi encontrado ou não */
    char*  file_path; /* nome do arquivo da respectiva pastilha */
} pellet_t;

typedef struct player_t {
    vec2_t position;
    u32    steps;  /* Quantidade de passos dados */
    u8     radius; /* Campo de visão */
} player_t;

typedef enum ghost_type_t {
    RED,
    YELLOW,
    GREEN,
    BLUE,
} ghost_type_t;

typedef struct ghost_t {
    vec2_t       position;
    ghost_type_t type;
    u8           direction;
    i8           last_turn; /* Para o fanstamas verde */
} ghost_t;

typedef enum game_state_t {
    GAME_RUNNING = 0,
    GAME_OVER,
    GAME_WIN,
} game_state_t;

typedef struct game_t {
    kermit_context_t ctx;
    player_t         player;
    map_t            map;
    ghost_t          ghosts[GHOSTS_COUNT];
    pellet_t         pellets[PELLETS_COUNT];
    char*            file_map;               /* Caminho do arquivo onde está o mapa do jogo */
    char*            network_interface_name; /* interface que irá escutar */
    bool             is_game_over;
} game_t;

typedef struct render_buffer {
    u8  visualization_width;
    u8  visualization_height;
    u8* tiles;
} render_buffer_t;

/***************** Game Setup *************************/
void
game_init(game_t* game);

void
game_destroy(game_t* game);

void
game_render_buffer_init(render_buffer_t* render);

void
game_render_buffer_destroy(render_buffer_t* render);

void
load_map(map_t* map, char* file_map);

void
unload_map(map_t* map);
/*******************************************************/

/***************** Game Logic **************************/
u8
read_keyboard_input();

void
game_client_run(kermit_context_t* ctx);

void
game_server_run(game_t* game);

void
update_ghosts(map_t* map, ghost_t* ghosts);

void
update_player(map_t* map, player_t* player, u8 type);

bool
has_collided(player_t* player, ghost_t* ghosts, kermit_context_t* ctx);

isize
found_pellet(player_t* player, pellet_t* pellets, kermit_context_t* ctx);

bool
found_all_pellets(player_t* player, pellet_t* pellets, kermit_context_t* ctx);
/*******************************************************/

/*********************** Entities **********************/
void
player_init(player_t* player, map_t* map);

void
ghosts_init(ghost_t* ghosts, map_t* map);

void
pellets_init(pellet_t* pellets, map_t* map);
/*******************************************************/

/********************** Game protocol ******************/
void
game_should_send_file(bool collided, isize pellet_idx, game_t* game);

void
game_send_visualization(game_t* game);

void
game_send_state(kermit_context_t* ctx, bool collided, bool found_all_pellets);

void
game_send_initialization(game_t* game);

void
game_recv_visualization(kermit_context_t* ctx, render_buffer_t* buf);

game_state_t
game_receive_state(kermit_context_t* ctx);

void
game_receive_initialization(kermit_context_t* ctx, render_buffer_t* buffer);
/*******************************************************/

/******************* Game render ***********************/
void
game_render(render_buffer_t* buf);
/*******************************************************/

/*
 ***********************************************************
 *                                                         *
 *                        Depuração                        *
 *                                                         *
 ***********************************************************
 */

void
debug_game_map(game_t* game);

void
debug_server_render(game_t* game);

#endif // __GAME__
