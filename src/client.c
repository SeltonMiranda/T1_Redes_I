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
        u8 direction = rand() % 4 + 10;
        log_debug("Direção enviada: %s", type_to_string(direction));
        send_move(&ctx, direction);
        if (!wait_ack_or_nack(&ctx)) {
            return 1;
        }
        increment_send_sequence(&ctx);
        sleep(2);
    }

    kermit_context_destroy(&ctx);
    return 0;
}
