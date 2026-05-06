#include "game.h"

int
main(int argc, char* argv[]) {
    srand(time(NULL));
    if (argc != 2) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    kermit_context_t ctx;
    kermit_context_init(&ctx, argv[1]);

    log_debug("[client] Esperando por INITIALIZATION...");
    handshake(&ctx);

    game_client_run(&ctx);

    kermit_context_destroy(&ctx);
    return EXIT_SUCCESS;
}