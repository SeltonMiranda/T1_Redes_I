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

    NEW_PACKET(msg);
    u8     attempt = 1;
    time_t timeout = 1000;
    // espera handshake
    while (attempt <= 5) {
        if (receive_packet(ctx.socket_fd, msg, timeout) < 0) {
            log_debug("[handshake] Timeout, retransmitindo (tentativa "
                      "%d/%d, esperou por %ld segundos\n",
                      attempt,
                      5,
                      timeout / 1000);
            send_nack(&ctx);
            attempt++;
            timeout *= 2;
            continue;
        }

        if (!is_crc_correct(msg)) {
            send_nack(&ctx);
            continue;
        }

        if (KERMIT_GET_SEQ(msg) != ctx.recv_seq) {
            continue;
        }

        if (KERMIT_GET_TYPE(msg) != MSG_INITIALIZATION) {
            continue;
        }
        ctx.recv_seq = (ctx.recv_seq + 1) % 32;

        send_ack(&ctx);
        ctx.send_seq = (ctx.send_seq + 1) % 32;

        log_debug("[server] Recebido INITIALIZATION");
        debug_packet_header(msg);
        break;
    }

    if (attempt > 5) {
        log_panic("ERRO! TIMEOUT servidor após %d tentivas, esperou por %ld "
                  "segundos\n",
                  5,
                  timeout / 1000);
    }

    timeout = 2000;
    while (1) {
        if (receive_packet(ctx.socket_fd, msg, timeout) < 0) {
            send_nack(&ctx);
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
    return 0;
}
