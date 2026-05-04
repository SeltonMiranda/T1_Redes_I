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

    send_file(&ctx,
              (const u8*) "/home/gabriel/Área de "
                          "Trabalho/Redes/trab1/T1_Redes_I/SEND/1.txt",
              MSG_FILE_TYPE_TEXT,
              '1');
    kermit_context_destroy(&ctx);
    return 0;
}
