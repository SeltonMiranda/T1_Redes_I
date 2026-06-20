#include "kermit.h"

#include <arpa/inet.h>
#include <inttypes.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <unistd.h>

#define KB(x)          (x * 1024)
#define CRC_INIT_VALUE (0x00) /* Valor inicial do crc. */

/* Define para o tamanho do bucket usado como buffer para arquivos grandes*/
#define BUCKET_SIZE (KB(32))

static u8 const crc8x_table[] = {
        0x00, 0x31, 0x62, 0x53, 0xc4, 0xf5, 0xa6, 0x97, 0xb9, 0x88, 0xdb, 0xea, 0x7d, 0x4c, 0x1f,
        0x2e, 0x43, 0x72, 0x21, 0x10, 0x87, 0xb6, 0xe5, 0xd4, 0xfa, 0xcb, 0x98, 0xa9, 0x3e, 0x0f,
        0x5c, 0x6d, 0x86, 0xb7, 0xe4, 0xd5, 0x42, 0x73, 0x20, 0x11, 0x3f, 0x0e, 0x5d, 0x6c, 0xfb,
        0xca, 0x99, 0xa8, 0xc5, 0xf4, 0xa7, 0x96, 0x01, 0x30, 0x63, 0x52, 0x7c, 0x4d, 0x1e, 0x2f,
        0xb8, 0x89, 0xda, 0xeb, 0x3d, 0x0c, 0x5f, 0x6e, 0xf9, 0xc8, 0x9b, 0xaa, 0x84, 0xb5, 0xe6,
        0xd7, 0x40, 0x71, 0x22, 0x13, 0x7e, 0x4f, 0x1c, 0x2d, 0xba, 0x8b, 0xd8, 0xe9, 0xc7, 0xf6,
        0xa5, 0x94, 0x03, 0x32, 0x61, 0x50, 0xbb, 0x8a, 0xd9, 0xe8, 0x7f, 0x4e, 0x1d, 0x2c, 0x02,
        0x33, 0x60, 0x51, 0xc6, 0xf7, 0xa4, 0x95, 0xf8, 0xc9, 0x9a, 0xab, 0x3c, 0x0d, 0x5e, 0x6f,
        0x41, 0x70, 0x23, 0x12, 0x85, 0xb4, 0xe7, 0xd6, 0x7a, 0x4b, 0x18, 0x29, 0xbe, 0x8f, 0xdc,
        0xed, 0xc3, 0xf2, 0xa1, 0x90, 0x07, 0x36, 0x65, 0x54, 0x39, 0x08, 0x5b, 0x6a, 0xfd, 0xcc,
        0x9f, 0xae, 0x80, 0xb1, 0xe2, 0xd3, 0x44, 0x75, 0x26, 0x17, 0xfc, 0xcd, 0x9e, 0xaf, 0x38,
        0x09, 0x5a, 0x6b, 0x45, 0x74, 0x27, 0x16, 0x81, 0xb0, 0xe3, 0xd2, 0xbf, 0x8e, 0xdd, 0xec,
        0x7b, 0x4a, 0x19, 0x28, 0x06, 0x37, 0x64, 0x55, 0xc2, 0xf3, 0xa0, 0x91, 0x47, 0x76, 0x25,
        0x14, 0x83, 0xb2, 0xe1, 0xd0, 0xfe, 0xcf, 0x9c, 0xad, 0x3a, 0x0b, 0x58, 0x69, 0x04, 0x35,
        0x66, 0x57, 0xc0, 0xf1, 0xa2, 0x93, 0xbd, 0x8c, 0xdf, 0xee, 0x79, 0x48, 0x1b, 0x2a, 0xc1,
        0xf0, 0xa3, 0x92, 0x05, 0x34, 0x67, 0x56, 0x78, 0x49, 0x1a, 0x2b, 0xbc, 0x8d, 0xde, 0xef,
        0x82, 0xb3, 0xe0, 0xd1, 0x46, 0x77, 0x24, 0x15, 0x3b, 0x0a, 0x59, 0x68, 0xff, 0xce, 0x9d,
        0xac};

static void
open_file(const char* path) {
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return;
    }

    if (pid == 0) {
        setsid();
        const char* ext = strrchr(path, '.');

        if (strcmp(ext, ".jpg") == 0) {
            execlp("feh", "feh", path, NULL);
        }

        if (strcmp(ext, ".mp4") == 0) {
            execlp("mpv", "mpv", path, NULL);
        }

        if (strcmp(ext, ".txt") == 0) {
            execlp("libreoffice", "libreoffice", path, NULL);
        }

        perror("execlp");
        exit(EXIT_FAILURE);
    }
}

static bool
is_file(u8 type) {
    return type == MSG_FILE_TYPE_IMAGE || type == MSG_FILE_TYPE_TEXT || type == MSG_FILE_TYPE_VIDEO;
}

static bool
is_duplicate_sequence(u8 expected, u8 received) {
    return received == ((expected + 63) % 64);
}

static bool
valid_packet(kermit_message_t pkt, isize bytes_received) {
    return bytes_received > 0 && KERMIT_GET_START(pkt) == KERMIT_MARK;
}

/************************** Kermit Setup *********************************/
void
kermit_context_init(kermit_context_t* ctx, char* network_interface_name) {
    ctx->socket_fd = create_raw_socket(network_interface_name);
    ctx->send_seq  = 0;
    ctx->recv_seq  = 0;
    memset(ctx->last_msg, 0, MSG_TOTAL_SIZE);
}

void
kermit_context_destroy(kermit_context_t* ctx) {
    close(ctx->socket_fd);
}

i32
create_raw_socket(char* network_interface_name) {
    // Cria arquivo para o socket sem qualquer protocolo
    i32 socket_fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (socket_fd == -1) {
        fprintf(stderr, "Erro ao criar socket: Verifique se você é root!\n");
        exit(-1);
    }

    u32 ifindex = if_nametoindex(network_interface_name);

    struct sockaddr_ll address = {0};
    address.sll_family         = AF_PACKET;
    address.sll_protocol       = htons(ETH_P_ALL);
    address.sll_ifindex        = ifindex;
    // Inicializa socket
    if (bind(socket_fd, (struct sockaddr*) &address, sizeof(address)) == -1) {
        fprintf(stderr, "Erro ao fazer bind no socket\n");
        exit(-1);
    }

    struct packet_mreq mr = {0};
    mr.mr_ifindex         = ifindex;
    mr.mr_type            = PACKET_MR_PROMISC;
    // Não joga fora o que identifica como lixo: Modo promíscuo
    if (setsockopt(socket_fd, SOL_PACKET, PACKET_ADD_MEMBERSHIP, &mr, sizeof(mr)) == -1) {
        fprintf(stderr,
                "Erro ao fazer setsockopt: "
                "Verifique se a interface de rede foi especificada "
                "corretamente.\n");
        exit(-1);
    }

    return socket_fd;
}
/*************************************************************************/

/*************** Funções de baixo nível **********************************/
isize
kermit_send_packet(i32 socket_fd, kermit_message_t pkt) {
    u8    buf[MSG_TOTAL_SIZE * 2];
    usize sendi = 0;

    // Fazendo bit-stuffing da mensagem
    for (usize i = 0; i < MSG_TOTAL_SIZE; i++) {
        buf[sendi] = pkt[i];
        if (pkt[i] == 0x88 || pkt[i] == 0x81) {
            sendi++;
            buf[sendi] = 0xff;
        }
        sendi++;
    }
    return send(socket_fd, buf, sendi, 0);
}

isize
kermit_receive_packet(i32 socket_fd, kermit_message_t pkt, time_t timeoutMillis) {
    time_t         start   = timestamp();
    struct timeval timeout = {
            .tv_sec  = timeoutMillis / 1000,
            .tv_usec = (timeoutMillis % 1000) * 1000,
    };
    setsockopt(socket_fd, SOL_SOCKET, SO_RCVTIMEO, (char*) &timeout, sizeof(timeout));
    do {
        u8    buf[MSG_TOTAL_SIZE * 2];
        isize bytes_received = recv(socket_fd, buf, sizeof(buf), 0);
        if (bytes_received <= 0) {
            continue;
        }

        // Fazendo unstuff da mensagem
        isize i    = 0;
        isize reci = 0;
        while (reci < bytes_received && i < MSG_TOTAL_SIZE) {
            pkt[i] = buf[reci];
            if (buf[reci] == 0x88 || buf[reci] == 0x81) {
                reci += 1;
            }
            reci += 1;
            i += 1;
        }

        if (valid_packet(pkt, i)) {
            return i;
        }
    } while (timestamp() - start <= timeoutMillis);
    return -1;
}

/* https://stackoverflow.com/questions/51752284/how-to-calculate-crc8-in-c */
u8
kermit_crc8(const void* mem, usize len) {
    u8        crc  = CRC_INIT_VALUE;
    const u8* data = mem;
    if (data == NULL) {
        return crc;
    }
    while (len--) {
        crc = crc8x_table[crc ^ *data++];
    }
    return crc;
}
/*************************************************************************/

/*************** Funções de alto nível ***********************************/
void
kermit_send_ack(kermit_context_t* ctx) {
    NEW_PACKET(ack);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_ACK, ack);
    kermit_send_packet(ctx->socket_fd, ack);

#ifdef SERVER
    log_debug("Enviando ACK");
    debug_packet_header(ack);
#endif
}

void
kermit_send_nack(kermit_context_t* ctx) {
    NEW_PACKET(nack);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_NACK, nack);
    kermit_send_packet(ctx->socket_fd, nack);
}

void
kermit_send_move(kermit_context_t* ctx, u8 direction) {
    NEW_PACKET(move);
    BUILD_PACKET_NO_DATA(ctx->send_seq, direction, move);
    COPY_PACKET(move, ctx->last_msg);
    kermit_send_packet(ctx->socket_fd, move);

    // log_debug("[client] enviando MOVE");
    // debug_packet_header(move);
}

void
kermit_send_eof(kermit_context_t* ctx) {
    NEW_PACKET(eof);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_EOF, eof);
    COPY_PACKET(eof, ctx->last_msg);
    kermit_send_packet(ctx->socket_fd, eof);

    log_debug("Enviando MSG_EOF");
    debug_packet_header(eof);
}

void
kermit_send_initialization(kermit_context_t* ctx) {
    NEW_PACKET(init);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_INITIALIZATION, init);
    COPY_PACKET(init, ctx->last_msg);
    kermit_send_packet(ctx->socket_fd, init);
}

void
kermit_send_error(kermit_context_t* ctx, u8 error_type) {
    NEW_PACKET(error);
    BUILD_PACKET_NO_DATA(ctx->send_seq, error_type, error);
    COPY_PACKET(error, ctx->last_msg);
    kermit_send_packet(ctx->socket_fd, error);
}

void
kermit_send_no_file(kermit_context_t* ctx) {
    NEW_PACKET(no_file);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_NO_FILE, no_file);
    COPY_PACKET(no_file, ctx->last_msg);
    kermit_send_packet(ctx->socket_fd, no_file);

    log_debug("[Server] Enviando MSG_NO_FILE");
    debug_packet_header(no_file);
}

void
kermit_send_game_over(kermit_context_t* ctx) {
    NEW_PACKET(msg);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_GAME_OVER, msg);
    COPY_PACKET(msg, ctx->last_msg);
    kermit_send_packet(ctx->socket_fd, msg);

    log_debug("[Server] Enviando MSG_GAME_OVER");
    debug_packet_header(msg);
}

void
kermit_send_game_win(kermit_context_t* ctx) {
    NEW_PACKET(msg);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_GAME_WIN, msg);
    COPY_PACKET(msg, ctx->last_msg);
    kermit_send_packet(ctx->socket_fd, msg);

    log_debug("[Server] Enviando MSG_GAME_WIN");
    debug_packet_header(msg);
}

void
kermit_send_game_running(kermit_context_t* ctx) {
    NEW_PACKET(msg);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_GAME_RUNNING, msg);
    COPY_PACKET(msg, ctx->last_msg);
    kermit_send_packet(ctx->socket_fd, msg);

    log_debug("[Server] Enviando MSG_GAME_RUNNING");
    debug_packet_header(msg);
}

void
kermit_increment_send_sequence(kermit_context_t* ctx) {
    ctx->send_seq = (ctx->send_seq + 1) % 64;
}

void
kermit_increment_recv_sequence(kermit_context_t* ctx) {
    ctx->recv_seq = (ctx->recv_seq + 1) % 64;
}

bool
kermit_is_crc_correct(kermit_message_t msg) {
    u8 size = KERMIT_GET_SIZE(msg);
    return kermit_crc8(msg, 4 + size) == KERMIT_GET_CRC(msg);
}

void
kermit_wait_ack_nack_error(kermit_context_t* ctx) {
    NEW_PACKET(msg);
    u8     attempt = 1;
    time_t timeout = TIMEOUT_MS; // em millisegundos

    while (attempt <= MAX_RETRIES) {
        if (kermit_receive_packet(ctx->socket_fd, msg, timeout) == -1) {
            log_debug("[kermit_wait_ack_nack_error] Timeout, retransmitindo (tentativa "
                      "%d/%d, esperou por %ld ms\n",
                      attempt,
                      MAX_RETRIES,
                      timeout);
            kermit_send_packet(ctx->socket_fd, ctx->last_msg);
            attempt++;
            timeout *= 2; // timeout com backoff exponencial
            continue;
        }

        if (!kermit_is_crc_correct(msg)) {
            kermit_send_nack(ctx);
            attempt++;
            timeout *= 2;
            continue;
        }

        if (KERMIT_GET_SEQ(msg) != ctx->recv_seq) {
            attempt++;
            timeout *= 2;
            continue;
        }

        u8 type = KERMIT_GET_TYPE(msg);
        if (KERMIT_GET_TYPE(msg) == MSG_NACK) {
            log_debug("[kermit_wait_ack_nack_error] Recebido NACK\n");
            kermit_send_packet(ctx->socket_fd, ctx->last_msg);
            continue;
        }

        if (type == MSG_ERROR_SPACE || type == MSG_ERROR_WRITE) {
            log_panic("[kermit_wait_ack_nack_error] ERROR: %s", type_to_string(type));
        }

        if (KERMIT_GET_TYPE(msg) != MSG_ACK) {
            attempt++;
            timeout *= 2;
            continue;
        }

#ifdef SERVER
        log_debug("Recebido ACK");
        debug_packet_header(msg);
#endif

        /* Veio ack passa para próxima sequência */
        kermit_increment_recv_sequence(ctx);
        kermit_increment_send_sequence(ctx);
        return;
    }

    log_panic("[kermit_wait_ack_nack_error] Conexão encerrada após %d tentativas\n", MAX_RETRIES);
}

u8
kermit_recv_expected(kermit_context_t* ctx, u8* expected, usize len, time_t timeout) {
    i8 attempt = 1;
    while (attempt <= MAX_RETRIES) {
        NEW_PACKET(msg);
        if (kermit_receive_packet(ctx->socket_fd, msg, timeout) == -1) {
            log_debug("[recv_expected] Timeout (attempt %d/%d, waited %ld "
                      "seconds)",
                      attempt,
                      MAX_RETRIES,
                      timeout / 1000);
            attempt++;
            timeout *= 2;
            continue;
        }

        if (!kermit_is_crc_correct(msg)) {
            kermit_send_nack(ctx);
            attempt++;
            timeout *= 2;
            continue;
        }

        if (is_duplicate_sequence(ctx->recv_seq, KERMIT_GET_SEQ(msg))) {
            kermit_send_ack(ctx);
            continue;
        }

        if (KERMIT_GET_SEQ(msg) != ctx->recv_seq) {
            continue;
        }

        u8 type = KERMIT_GET_TYPE(msg);
        for (usize i = 0; i < len; i++) {
            if (type == expected[i]) {
#ifdef SERVER
                log_debug("Recebido mensagem:");
                debug_packet_header(msg);
#endif
                kermit_confirm_message_received(ctx);
                return type;
            }
        }
    }
    return TYPE_ERROR;
}

void
kermit_confirm_message_received(kermit_context_t* ctx) {
    kermit_increment_recv_sequence(ctx);
    kermit_send_ack(ctx);
    kermit_increment_send_sequence(ctx);
}

/************************ Transferência de Arquivos **********************/
void
kermit_send_file(kermit_context_t* ctx, char* file_path, u8 file_type, char* file_name) {
    FILE* file = fopen(file_path, "rb");
    if (file == NULL) {
        log_panic("Erro ao abrir o arquivo: %s\n", file_path);
    }

    NEW_PACKET(file_info);
    u64  file_size           = get_file_size(file_path);
    char data[MSG_DATA_SIZE] = {0};

    snprintf(data, sizeof(data), "%s-%ld", file_name, (u64) file_size);
    usize data_size = strlen(data);

    BUILD_PACKET_DATA(data_size, ctx->send_seq, file_type, data, file_info);
    COPY_PACKET(file_info, ctx->last_msg);

    log_debug("[Server] Enviado MSG_FILE_TYPE_*");
    debug_packet_header(file_info);

    kermit_send_packet(ctx->socket_fd, file_info);
    kermit_wait_ack_nack_error(ctx);

    u8    bucket[BUCKET_SIZE];
    usize bytes_in_bucket;

    while ((bytes_in_bucket = fread(bucket, 1, sizeof(bucket), file)) > 0) {
        usize offset = 0;

        while (offset < bytes_in_bucket) {
            usize chunk_size = bytes_in_bucket - offset;
            chunk_size       = chunk_size < MSG_DATA_SIZE ? chunk_size : MSG_DATA_SIZE;

            NEW_PACKET(pkt);
            BUILD_PACKET_DATA(chunk_size, ctx->send_seq, MSG_DATA, bucket + offset, pkt);
            COPY_PACKET(pkt, ctx->last_msg);

            log_debug("[Server] Enviando MSG_DATA");
            debug_packet_header(pkt);

            kermit_send_packet(ctx->socket_fd, pkt);
            kermit_wait_ack_nack_error(ctx);

            offset += chunk_size;
        }
    }

    kermit_send_eof(ctx);
    kermit_wait_ack_nack_error(ctx);

    fclose(file);
}

void
kermit_receive_file(kermit_context_t* ctx, char* save_path) {
    FILE*  file           = NULL;
    char   file_path[256] = {0};
    time_t timeout        = TIMEOUT_MS; // em millisegundos
    u8     attempt        = 1;
    NEW_PACKET(pkt);

    while (attempt <= MAX_RETRIES) {
        if (kermit_receive_packet(ctx->socket_fd, pkt, timeout) == -1) {
            log_debug("[receive_file] Timeout, retransmitindo (tentativa "
                      "%d/%d, esperou por %ld ms\n",
                      attempt,
                      MAX_RETRIES,
                      timeout);
            attempt++;
            timeout *= 2; // timeout com backoff exponencial
            continue;
        }

        if (!kermit_is_crc_correct(pkt)) {
            kermit_send_nack(ctx);
            attempt++;
            timeout *= 2;
            continue;
        }

        if (is_duplicate_sequence(ctx->recv_seq, KERMIT_GET_SEQ(pkt))) {
            kermit_send_ack(ctx);
            continue;
        }

        if (KERMIT_GET_SEQ(pkt) != ctx->recv_seq) {
            continue;
        }

        u8 type = KERMIT_GET_TYPE(pkt);
        if (type == MSG_NO_FILE) {
            // log_debug("[Client] Recebido MSG_NO_FILE");
            // debug_packet_header(pkt);

            kermit_confirm_message_received(ctx);
            return;
        }

        if (type == MSG_EOF) {
            // log_debug("[client] Recebido MSG_EOF");
            // debug_packet_header(pkt);

            kermit_confirm_message_received(ctx);
            if (file != NULL) {
                fclose(file);
                file = NULL;
            }
            open_file(file_path);
            return;
        }

        if (is_file(type)) {
            // log_debug("[Client] Recebido MSG_FILE_TYPE");
            // debug_packet_header(pkt);

            kermit_confirm_message_received(ctx);

            char data[MSG_DATA_SIZE] = {0};
            memcpy(data, KERMIT_GET_DATA(pkt), KERMIT_GET_SIZE(pkt));
            data[KERMIT_GET_SIZE(pkt)] = '\0';

            char* file_name = strtok(data, "-");
            char* file_size = strtok(NULL, "-");

            if (!has_enough_space(save_path, atoll(file_size))) {
                kermit_send_error(ctx, MSG_ERROR_SPACE);
                log_panic("Não há espaço suficiente para salvar o arquivo");
            }

            if (!can_write(save_path)) {
                kermit_send_error(ctx, MSG_ERROR_WRITE);
                log_panic("Sem permissão de escrita na pasta: %s", save_path);
            }

            char* file_extension = NULL;
            switch (KERMIT_GET_TYPE(pkt)) {
            case MSG_FILE_TYPE_TEXT:  file_extension = "txt"; break;
            case MSG_FILE_TYPE_IMAGE: file_extension = "jpg"; break;
            case MSG_FILE_TYPE_VIDEO: file_extension = "mp4"; break;
            }

            snprintf(
                    file_path, sizeof(file_path), "%s/%s.%s", save_path, file_name, file_extension);

            file = fopen(file_path, "wb");
            if (file == NULL) {
                log_panic("Erro ao criar o arquivo: %s", file_path);
            }

            /* Resetando para o próximo pacote */
            timeout = TIMEOUT_MS;
            attempt = 1;
            continue;
        }

        if (type == MSG_DATA) {
            // log_debug("[Client] Recebido MSG_DATA");
            // debug_packet_header(pkt);

            kermit_confirm_message_received(ctx);
            fwrite(KERMIT_GET_DATA(pkt), 1, KERMIT_GET_SIZE(pkt), file);

            /* Resetando para o próximo pacote */
            timeout = TIMEOUT_MS;
            attempt = 1;
            continue;
        }

        /* Não é nenhum esperado, retorna */
        return;
    }
}
/*************************************************************************/

/*
 ***********************************************************
 *                                                         *
 *                        Depuração                        *
 *                                                         *
 ***********************************************************
 */

char*
type_to_string(u8 type) {
    switch (type) {
    case MSG_ACK:               return "MSG_ACK";
    case MSG_NACK:              return "MSG_NACK";
    case MSG_VISUALIZATION:     return "MSG_VISUALIZATION";
    case MSG_INITIALIZATION:    return "MSG_INITIALIZATION";
    case MSG_DATA:              return "MSG_DATA";
    case MSG_FILE_TYPE_TEXT:    return "MSG_FILE_TEXT";
    case MSG_FILE_TYPE_IMAGE:   return "MSG_FILE_IMAGE";
    case MSG_FILE_TYPE_VIDEO:   return "MSG_FILE_VIDEO";
    case MSG_ERROR_WRITE:       return "MSG_ERROR_WRITE";
    case MSG_ERROR_SPACE:       return "MSG_ERROR_SPACE";
    case MSG_MOVE_DOWN:         return "MSG_DOWN";
    case MSG_MOVE_UP:           return "MSG_UP";
    case MSG_MOVE_RIGHT:        return "MSG_RIGHT";
    case MSG_MOVE_LEFT:         return "MSG_LEFT";
    case MSG_EOF:               return "MSG_EOF";
    case MSG_VISUALIZATION_END: return "MSG_VISUALIZATION_END";
    case MSG_GAME_OVER:         return "MSG_GAME_OVER";
    case MSG_GAME_WIN:          return "MSG_GAME_WIN";
    case MSG_GAME_RUNNING:      return "MSG_GAME_RUNNING";
    case MSG_NO_FILE:           return "MSG_NO_FILE";
    default:                    return "Unknown";
    }
}

void
debug_packet_header(kermit_message_t pkt) {
    fprintf(stderr,
            "\npacote->[seq=%" PRIu8 " type=%s size=%" PRIu8 " crc=0x%02X]\n\n",
            KERMIT_GET_SEQ(pkt),
            type_to_string(KERMIT_GET_TYPE(pkt)),
            KERMIT_GET_SIZE(pkt),
            KERMIT_GET_CRC(pkt));
    // fprintf(stderr,
    //         "Packet Header:\n"
    //         "Start: %" PRIu8 "\n"
    //         "Size: %" PRIu8 "\n"
    //         "Seq: %" PRIu8 "\n"
    //         "type: %s\n"
    //         "CRC: %" PRIu8 "\n",
    //         KERMIT_GET_START(pkt),
    //         KERMIT_GET_SIZE(pkt),
    //         KERMIT_GET_SEQ(pkt),
    //         type_to_string(KERMIT_GET_TYPE(pkt)),
    //         KERMIT_GET_CRC(pkt));
}

void
debug_kermit_context(kermit_context_t* ctx) {
    fprintf(stderr, "send_seq: %" PRIu8 "\n", ctx->send_seq);
    fprintf(stderr, "recv_seq: %" PRIu8 "\n", ctx->recv_seq);
    debug_packet_header(ctx->last_msg);
}
