#ifndef __GAME__
#define __GAME__

#include "kermit.h"

#define PELLETS_COUNT (6)
#define GHOSTS_COUNT  (4)
#define MAX_ENTITIES  (PELLETS_COUNT + GHOSTS_COUNT)

/* Mapa default de acordo com a especificação do trabalho */
#define DEFAULT_MAP "assets/levels/default.csv"

/**
 * Mapa do jogo.
 */
typedef struct map_t {
    char** board;  /* Matriz de caracteres */
    u64    width;  /* Comprimento do mapa */
    u64    height; /* Altura do mapa */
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
    /**
     * A especificação do trabalho apresenta dois jeitos diferentes
     * para o comportamento dos fantasmas, precisa perguntar para o
     * professor qual devemos usar
     *               0 (cima)
     *             /   \
     * (esquerda) 3     1 (direita)
     *             \   /
     *               2 (baixo)
     * O que usei: Cada fantasma tem uma lógica de movimentação, começando do 0:
     * GREEN  -> Alterna direita e esquerda a cada decisão que deve tomar
     * BLUE   -> Regra da mão direita
     * RED    -> Regra da mão esquerda
     * YELLOW -> Aleatório
     *
     */
    u8 direction;
} ghost_t;

typedef struct game_t {
    kermit_context_t ctx; /* Contexto do protocolo */
    player_t         player;
    map_t            map;
    ghost_t          ghosts[GHOSTS_COUNT];
    pellet_t         pellets[PELLETS_COUNT];
    char*            file_map; /* Caminho do arquivo onde está o mapa do jogo */
    char*            network_interface_name; /* interface que irá escutar */
} game_t;

typedef struct render_buffer {
    vec2_t player_position;           /* Posição absoluta do jogador */
    vec2_t window_start, window_end;  /* Janela de visão do jogador */
    vec2_t entities[MAX_ENTITIES];    /* Posições absolutas das entidades */
    char   entity_type[MAX_ENTITIES]; /* Tipo ('P', '1', ...) das entidades */
    usize  entity_count; /* Quantidade de entidades que vieram na mensagem */
    char   tiles[2048];  /* buffer com tamanho para teste por enquanto, deve ser
                            mallocado */
    usize tile_count;    /* Tamanho da janela (width * height) */
    u8    radius;        /* Notei que não precisa disso, remover depois */
} render_buffer_t;

/*
 ***********************************************************
 *                                                         *
 *                 funções públicas                        *
 *                                                         *
 ***********************************************************
 */

void
game_init(game_t* game);

void
game_destroy(game_t* game);

void
game_client_run(kermit_context_t* ctx);

void
game_server_run(game_t* game);

void
game_send_visualization(game_t* game);

void
game_render_buffer_init(render_buffer_t* render);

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
