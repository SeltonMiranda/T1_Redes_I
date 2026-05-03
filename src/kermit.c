#include "kermit.h"

#include <arpa/inet.h>
#include <inttypes.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <unistd.h>

#define MAX_RETRIES    (7)    /* Tentativas para receber um frame */
#define CRC_INIT_VALUE (0xFF) /* Valor inicial do crc. */

static u8 const crc8x_table[] = {
        0x00, 0x31, 0x62, 0x53, 0xc4, 0xf5, 0xa6, 0x97, 0xb9, 0x88, 0xdb, 0xea,
        0x7d, 0x4c, 0x1f, 0x2e, 0x43, 0x72, 0x21, 0x10, 0x87, 0xb6, 0xe5, 0xd4,
        0xfa, 0xcb, 0x98, 0xa9, 0x3e, 0x0f, 0x5c, 0x6d, 0x86, 0xb7, 0xe4, 0xd5,
        0x42, 0x73, 0x20, 0x11, 0x3f, 0x0e, 0x5d, 0x6c, 0xfb, 0xca, 0x99, 0xa8,
        0xc5, 0xf4, 0xa7, 0x96, 0x01, 0x30, 0x63, 0x52, 0x7c, 0x4d, 0x1e, 0x2f,
        0xb8, 0x89, 0xda, 0xeb, 0x3d, 0x0c, 0x5f, 0x6e, 0xf9, 0xc8, 0x9b, 0xaa,
        0x84, 0xb5, 0xe6, 0xd7, 0x40, 0x71, 0x22, 0x13, 0x7e, 0x4f, 0x1c, 0x2d,
        0xba, 0x8b, 0xd8, 0xe9, 0xc7, 0xf6, 0xa5, 0x94, 0x03, 0x32, 0x61, 0x50,
        0xbb, 0x8a, 0xd9, 0xe8, 0x7f, 0x4e, 0x1d, 0x2c, 0x02, 0x33, 0x60, 0x51,
        0xc6, 0xf7, 0xa4, 0x95, 0xf8, 0xc9, 0x9a, 0xab, 0x3c, 0x0d, 0x5e, 0x6f,
        0x41, 0x70, 0x23, 0x12, 0x85, 0xb4, 0xe7, 0xd6, 0x7a, 0x4b, 0x18, 0x29,
        0xbe, 0x8f, 0xdc, 0xed, 0xc3, 0xf2, 0xa1, 0x90, 0x07, 0x36, 0x65, 0x54,
        0x39, 0x08, 0x5b, 0x6a, 0xfd, 0xcc, 0x9f, 0xae, 0x80, 0xb1, 0xe2, 0xd3,
        0x44, 0x75, 0x26, 0x17, 0xfc, 0xcd, 0x9e, 0xaf, 0x38, 0x09, 0x5a, 0x6b,
        0x45, 0x74, 0x27, 0x16, 0x81, 0xb0, 0xe3, 0xd2, 0xbf, 0x8e, 0xdd, 0xec,
        0x7b, 0x4a, 0x19, 0x28, 0x06, 0x37, 0x64, 0x55, 0xc2, 0xf3, 0xa0, 0x91,
        0x47, 0x76, 0x25, 0x14, 0x83, 0xb2, 0xe1, 0xd0, 0xfe, 0xcf, 0x9c, 0xad,
        0x3a, 0x0b, 0x58, 0x69, 0x04, 0x35, 0x66, 0x57, 0xc0, 0xf1, 0xa2, 0x93,
        0xbd, 0x8c, 0xdf, 0xee, 0x79, 0x48, 0x1b, 0x2a, 0xc1, 0xf0, 0xa3, 0x92,
        0x05, 0x34, 0x67, 0x56, 0x78, 0x49, 0x1a, 0x2b, 0xbc, 0x8d, 0xde, 0xef,
        0x82, 0xb3, 0xe0, 0xd1, 0x46, 0x77, 0x24, 0x15, 0x3b, 0x0a, 0x59, 0x68,
        0xff, 0xce, 0x9d, 0xac};

static bool
valid_packet(kermit_message_t pkt, isize bytes_received) {
    if (bytes_received <= 0) {
        return 0;
    }
    return KERMIT_GET_START(pkt) == KERMIT_MARK;
}

static i32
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
    if (setsockopt(socket_fd,
                   SOL_PACKET,
                   PACKET_ADD_MEMBERSHIP,
                   &mr,
                   sizeof(mr)) == -1) {
        fprintf(stderr,
                "Erro ao fazer setsockopt: "
                "Verifique se a interface de rede foi especificada "
                "corretamente.\n");
        exit(-1);
    }

    return socket_fd;
}

bool
is_crc_correct(kermit_message_t msg) {
    return crc8(msg, sizeof(*msg) - 1) == KERMIT_GET_CRC(msg);
}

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

/* https://stackoverflow.com/questions/51752284/how-to-calculate-crc8-in-c */
u8
crc8(const void* mem, usize len) {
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

isize
receive_packet(i32 socket_fd, kermit_message_t pkt, time_t timeoutMillis) {
    time_t         start   = timestamp();
    struct timeval timeout = {.tv_sec  = timeoutMillis / 1000,
                              .tv_usec = (timeoutMillis % 1000) * 1000};
    setsockopt(socket_fd,
               SOL_SOCKET,
               SO_RCVTIMEO,
               (char*) &timeout,
               sizeof(timeout));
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

isize
send_packet(i32 socket_fd, const kermit_message_t pkt) {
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

bool
wait_ack_or_nack(kermit_context_t* ctx) {
    NEW_PACKET(msg);
    u8     attempt = 1;
    time_t timeout = 2000; // em millisegundos

    while (attempt <= MAX_RETRIES) {
        if (receive_packet(ctx->socket_fd, msg, timeout) == -1) {
            log_debug("[wait_ack_or_nack] Timeout, retransmitindo (tentativa "
                      "%d/%d, esperou por %ld ms\n",
                      attempt,
                      MAX_RETRIES,
                      timeout);
            debug_packet_header(ctx->last_msg);
            send_packet(ctx->socket_fd, ctx->last_msg);
            attempt++;
            timeout *= 2; // timeout com backoff exponencial
            continue;
        }

        if (!is_crc_correct(msg)) { // não sei se aqui conta como uma tentativa,
                                    // perguntar
            continue;
        }

        // aqui também não sei se conta como tentativa
        if (KERMIT_GET_SEQ(msg) != ctx->recv_seq) {
            continue;
        }

        if (KERMIT_GET_TYPE(msg) == MSG_NACK) {
            log_debug("[wait_ack_or_nack] Recebido NACK\n");
            debug_packet_header(msg);
            send_packet(ctx->socket_fd, ctx->last_msg);
            continue;
        }

        if (KERMIT_GET_TYPE(msg) != MSG_ACK) {
            continue;
        }
        increment_recv_sequence(ctx);

        log_debug("[wait_ack_or_nack] Recebido ACK");
        debug_packet_header(msg);
        return true;
    }

    // Precisamos saber como vamos tratar isso daqui depois
    log_panic("[wait_ack_or_nack] Conexão encerrada após %d tentativas\n",
              MAX_RETRIES);
    return false;
}

void
send_ack(kermit_context_t* ctx) {
    NEW_PACKET(ack);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_ACK, ack);
    send_packet(ctx->socket_fd, ack);
}

void
send_nack(kermit_context_t* ctx) {
    NEW_PACKET(nack);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_NACK, nack);
    send_packet(ctx->socket_fd, nack);
}

void
send_move(kermit_context_t* ctx, u8 direction) {
    NEW_PACKET(move);
    BUILD_PACKET_NO_DATA(ctx->send_seq, direction, move);
    COPY_PACKET(move, ctx->last_msg);
    send_packet(ctx->socket_fd, move);

    debug_packet_header(move);
}

void
send_file(kermit_context_t* ctx, const u8* file_path, u8 file_type) {
    FILE* file = fopen((const u8*) file_path, "rb");
    if (file == NULL) {
        log_panic("Erro ao abrir o arquivo: %s\n", file_path);
        return;
    }

    u8    buffer[MSG_DATA_SIZE];
    usize bytes_read;
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        NEW_PACKET(data);
        BUILD_PACKET_DATA(
                bytes_read, ctx->send_seq, file_type, buffer, data);
        COPY_PACKET(data, ctx->last_msg);
        send_packet(ctx->socket_fd, data);
        if (!wait_ack_or_nack(ctx)) {
            return;
        }
        increment_send_sequence(ctx);
    }

    send_eof(ctx);
    fclose(file);
}

void
send_eof(kermit_context_t* ctx) {
    NEW_PACKET(eof);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_EOF, eof);
    COPY_PACKET(eof, ctx->last_msg);
    send_packet(ctx->socket_fd, eof);

    debug_packet_header(eof);
}

void
send_initialization(kermit_context_t* ctx) {
    NEW_PACKET(init);
    BUILD_PACKET_NO_DATA(ctx->send_seq, MSG_INITIALIZATION, init);
    COPY_PACKET(init, ctx->last_msg);
    send_packet(ctx->socket_fd, init);

    debug_packet_header(init);
}

void
handshake(kermit_context_t* ctx) {
    NEW_PACKET(msg);
    u8     attempt = 1;
    time_t timeout = 2000;
    while (attempt <= MAX_RETRIES) {
        if (receive_packet(ctx->socket_fd, msg, timeout) == -1) {
            log_debug(
                    "[handshake] Timeout, esperando INITIALIZATION (tentativa "
                    "%d/%d), esperou por %ld segundos\n",
                    attempt,
                    5,
                    timeout / 1000);
            attempt++;
            timeout *= 2;
            continue;
        }

        if (!is_crc_correct(msg)) {
            continue;
        }

        if (KERMIT_GET_SEQ(msg) != ctx->recv_seq) {
            continue;
        }

        if (KERMIT_GET_TYPE(msg) != MSG_INITIALIZATION) {
            continue;
        }
        debug_packet_header(msg);

        increment_recv_sequence(ctx);
        send_ack(ctx);
        increment_send_sequence(ctx);
        return;
    }
    log_panic("ERRO! Não foi possível estabelecer a conexão, TIMEOUT após %d "
              "tentativas",
              MAX_RETRIES);
}

void
send_error(kermit_context_t* ctx, u8 error_type) {
    NEW_PACKET(error);
    BUILD_PACKET_NO_DATA(ctx->send_seq, error_type, error);
    send_packet(ctx->socket_fd, error);
}

char*
type_to_string(u8 type) {
    switch (type) {
    case MSG_ACK:             return "MSG_ACK";
    case MSG_NACK:            return "MSG_NACK";
    case MSG_VISUALIZATION:   return "MSG_VISUALIZATION";
    case MSG_INITIALIZATION:  return "MSG_INITIALIZATION";
    case MSG_DATA:            return "MSG_DATA";
    case MSG_FILE_TYPE_TEXT:  return "MSG_FILE_TEXT";
    case MSG_FILE_TYPE_IMAGE: return "MSG_FILE_IMAGE";
    case MSG_FILE_TYPE_VIDEO: return "MSG_FILE_VIDEO";
    case MSG_MOVE_DOWN:       return "MSG_DOWN";
    case MSG_MOVE_UP:         return "MSG_UP";
    case MSG_MOVE_RIGHT:      return "MSG_RIGHT";
    case MSG_MOVE_LEFT:       return "MSG_LEFT";
    case MSG_EOF:             return "MSG_EOF";
    default:                  return "Unknown";
    }
}

void
debug_packet_header(kermit_message_t pkt) {
    log_debug("Packet Header:\n"
              "Start: %" PRIu8 "\n"
              "Size: %" PRIu8 "\n"
              "Seq: %" PRIu8 "\n"
              "type: %s\n"
              "CRC: %" PRIu8 "\n",
              KERMIT_GET_START(pkt),
              KERMIT_GET_SIZE(pkt),
              KERMIT_GET_SEQ(pkt),
              type_to_string(KERMIT_GET_TYPE(pkt)),
              KERMIT_GET_CRC(pkt));
}

void
debug_kermit_context(kermit_context_t* ctx) {
    printf("send_seq: %" PRIu8 "\n", ctx->send_seq);
    printf("recv_seq: %" PRIu8 "\n", ctx->recv_seq);
    debug_packet_header(ctx->last_msg);
}
