#include "kermit.h"
#include <stdio.h>
#include <unistd.h>

int
main(int argc, char* argv[]) {
    srand(time(NULL));
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <interface name>", argv[0]);
        return 1;
    }
    kermit_context_t ctx;
    kermit_context_init(&ctx, argv[1]);

    log_debug("[client] Esperando por INITIALIZATION...");
    handshake(&ctx);

    while (1) {
        receive_file(&ctx,
                     (const u8*) "/home/gabriel/Área de "
                                 "Trabalho/Redes/trab1/T1_Redes_I/RECEIVE");
    }

    kermit_context_destroy(&ctx);
    return 0;
}
