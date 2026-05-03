#include "kermit.h"
#include <stdio.h>

int
main(int argc, char* argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <interface name>", argv[0]);
        return 1;
    }
    kermit_context_t ctx = {0};
    kermit_context_init(&ctx, argv[1]);

    /* Aqui deve ser um loop será? */
    send_initialization(&ctx);
    if (!wait_ack_or_nack(&ctx)) {
        return 1;
    }
    increment_send_sequence(&ctx);

    NEW_PACKET(msg);
    time_t timeout = 2000;
    while (1) {
        if (receive_packet(ctx.socket_fd, msg, timeout) < 0) {
            continue;
        }

        if (!is_crc_correct(msg)) {
            send_nack(&ctx);
            continue;
        }

        if (KERMIT_GET_SEQ(msg) != ctx.recv_seq) {
            continue;
        }

        if (KERMIT_GET_TYPE(msg) < 10 || KERMIT_GET_TYPE(msg) > 13) {
            continue;
        }
        ctx.recv_seq = (ctx.recv_seq + 1) % 32;
        send_ack(&ctx);
        ctx.send_seq = (ctx.send_seq + 1) % 32;

        log_debug("[server receive] Recebido move %s",
                  type_to_string(KERMIT_GET_TYPE(msg)));
        debug_packet_header(msg);
    }
    kermit_context_destroy(&ctx);
    return 0;
}
