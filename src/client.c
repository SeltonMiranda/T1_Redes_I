#include "kermit.h"
#include <stdio.h>

int
main(int argc, char* argv[]) {
    srand(time(NULL));
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <interface name>", argv[0]);
        return 1;
    }
    kermit_context_t ctx;
    kermit_context_init(&ctx, argv[1]);

    log_debug("[client] Enviando INITIALIZATION");
    send_initialization(&ctx);
    wait_ack_or_nack(&ctx);
    ctx.send_seq = (ctx.send_seq + 1) % 32;

    while (1) {
        u8 direction = rand() % 4 + 10;
        log_debug("Direção enviada: %s", type_to_string(direction));
        send_move(&ctx, direction);
        wait_ack_or_nack(&ctx);
        ctx.send_seq = (ctx.send_seq + 1) % 32;
    }
    return 0;
}
