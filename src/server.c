#include "game.h"

int
main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    game_t game                 = {0};
    game.network_interface_name = argv[1];
    game.file_map               = argv[2] ? argv[2] : DEFAULT_MAP;

    game_init(&game);
    game_server_run(&game);
    game_destroy(&game);

    return EXIT_SUCCESS;
}
