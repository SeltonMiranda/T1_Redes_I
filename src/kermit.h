#ifndef __KERMIT__
#define __KERMIT__

#include "common.h"

#include <stdbool.h>
#include <string.h> // memcpy()
#include <unistd.h>

/**
 * Estrutura do frame kermit:
 * byte 0  (8 bits) -> Start: Início do frame kermit
 * byte 1  (5 bits) -> Size: Relativo à àrea de dados
 * byte 2  (6 bits) -> Sequence: Número de sequência do frame
 * byte 3  (5 bits) -> Type: Tipo da mensagem
 * bytes 4 à 35     -> data: Conteúdo do frame
 * byte 36 (8 bits) -> crc: Verificador de integralidade
 */

#define KERMIT_MARK (0x7E)

/**
 * O campo size permite 2^(5) valores diferentes,
 * sendo de 0 à 31 bytes, logo o total da mensagem é 31,
 */
#define MSG_DATA_SIZE (31)

/**
 * start, size, seq, type, crc = 1 byte cada, total 5 bytes.
 * data = 31 bytes.
 * total da mensagem = 36 bytes.
 */
#define MSG_TOTAL_SIZE (36)

/* Tipos de mensagems */
#define MSG_ACK               (0)
#define MSG_NACK              (1)
#define MSG_VISUALIZATION     (2)
#define MSG_INITIALIZATION    (3)
#define MSG_DATA              (4)
#define MSG_FILE_TYPE_TEXT    (5)
#define MSG_FILE_TYPE_IMAGE   (6)
#define MSG_FILE_TYPE_VIDEO   (7)
#define MSG_MOVE_RIGHT        (10)
#define MSG_MOVE_LEFT         (11)
#define MSG_MOVE_UP           (12)
#define MSG_MOVE_DOWN         (13)
#define MSG_ERROR_WRITE       (14)
#define MSG_ERROR_SPACE       (15)
#define MSG_EOF               (16)
#define MSG_VISUALIZATION_END (18)
#define MSG_NO_FILE           (21)
#define MSG_GAME_RUNNING      (22)
#define MSG_GAME_OVER         (23)
#define MSG_GAME_WIN          (24)

/* Defines para pegar campos da mensagem */
#define KERMIT_GET_START(pkt) (pkt[0])
#define KERMIT_GET_SIZE(pkt)  (pkt[1] & 0x1F)
#define KERMIT_GET_SEQ(pkt)   (pkt[2] & 0x3F)
#define KERMIT_GET_TYPE(pkt)  (pkt[3] & 0x1F)
#define KERMIT_GET_DATA(pkt)  (pkt + 4)
#define KERMIT_GET_CRC(pkt)   (pkt[35])

/* Defines para setar campos da mensagem */
#define KERMIT_SET_START(pkt, start)     (pkt[0] = start & 0xFF)
#define KERMIT_SET_SIZE(pkt, size)       (pkt[1] = size & 0x1F)
#define KERMIT_SET_SEQ(pkt, seq)         (pkt[2] = seq & 0x3F)
#define KERMIT_SET_TYPE(pkt, type)       (pkt[3] = type & 0x1F)
#define KERMIT_SET_CRC(pkt, crc)         (pkt[35] = crc & 0xFF)
#define KERMIT_SET_DATA(pkt, data, size) (memcpy(pkt + 4, data, size))

typedef u8 kermit_message_t[MSG_TOTAL_SIZE];

/* Cria um novo pacote. */
#define NEW_PACKET(name) kermit_message_t name = {0}

/**
 * Defines para criar um pacote sem dados.
 * Seta os campos do pacote o qual é retornado em out.
 */
#define BUILD_PACKET_NO_DATA(seq, type, out)                     \
    do {                                                         \
        KERMIT_SET_START(out, KERMIT_MARK);                      \
        KERMIT_SET_SIZE(out, 0);                                 \
        KERMIT_SET_SEQ(out, seq);                                \
        KERMIT_SET_TYPE(out, type);                              \
        KERMIT_SET_CRC(out, kermit_crc8(out, sizeof(*out) - 1)); \
    } while (0)

/**
 * Defines para criar um pacote com dados.
 * Seta os campos do pacote o qual é retornado em out.
 */
#define BUILD_PACKET_DATA(size, seq, type, data, out)            \
    do {                                                         \
        KERMIT_SET_START(out, KERMIT_MARK);                      \
        KERMIT_SET_SIZE(out, size);                              \
        KERMIT_SET_SEQ(out, seq);                                \
        KERMIT_SET_TYPE(out, type);                              \
        KERMIT_SET_DATA(out, data, size);                        \
        KERMIT_SET_CRC(out, kermit_crc8(out, sizeof(*out) - 1)); \
    } while (0)

/* Use essa macro para copiar um pacote */
#define COPY_PACKET(from, to) memcpy(to, from, MSG_TOTAL_SIZE)

#define TYPE_ERROR (255)

/**
 * Estrutura que representa um contexto que o protocolo está inserido.
 * socket_fd: Socket da interface de rede
 * send_seq: Sequência de envio protocolo num determinado contexto
 * recv_seq: Sequência de recebimento protocolo num determinado contexto
 * last_msg: Buffer útil para enviar a mesma mensagem novamente, se necessário
 */
typedef struct kermit_context_t {
    i32              socket_fd;
    u8               send_seq;
    u8               recv_seq;
    kermit_message_t last_msg;
} kermit_context_t;

/************************** Kermit Setup *********************************/
void
kermit_context_init(kermit_context_t* ctx, char* network_interface_name);

void
kermit_context_destroy(kermit_context_t* ctx);

/*************************************************************************/

/*************** Funções de baixo nível **********************************/
i32
create_raw_socket(char* network_interface_name);

isize
kermit_send_packet(i32 socket_fd, const kermit_message_t pkt);

isize
kermit_receive_packet(i32 socket_fd, kermit_message_t pkt, time_t timeoutMillis);

u8
kermit_crc8(const void* mem, usize length);
/*************************************************************************/

/*************** Funções de alto nível ***********************************/
void
kermit_send_ack(kermit_context_t* ctx);

void
kermit_send_nack(kermit_context_t* ctx);

void
kermit_send_move(kermit_context_t* ctx, u8 direction);

void
kermit_send_eof(kermit_context_t* ctx);

void
kermit_send_initialization(kermit_context_t* ctx);

void
kermit_send_error(kermit_context_t* ctx, u8 error_type);

void
kermit_send_no_file(kermit_context_t* ctx);

void
kermit_send_game_over(kermit_context_t* ctx);

void
kermit_send_game_win(kermit_context_t* ctx);

void
kermit_send_game_running(kermit_context_t* ctx);

void
kermit_increment_send_sequence(kermit_context_t* ctx);

void
kermit_increment_recv_sequence(kermit_context_t* ctx);

bool
kermit_is_crc_correct(kermit_message_t msg);

/**
 * @brief Espera por um ACK/NACK/ERROR. ATENÇÃO: Caso receba um ACK, a função incrementa a
 * sequência de recebimento (recv_seq) e de envio (send_seq). O chamador não precisa chamar
 * por kermit_increment_send_sequence(). Caso receba um NACK, reenvia a última mensagem. Caso
 * receba um ERROR, termina o programa.
 *
 * @param ctx Contexto do protocolo.
 */
void
kermit_wait_ack_nack_error(kermit_context_t* ctx);

/**
 * @brief Espera para receber determinados tipos de mensagens definidos pelo chamador.
 *
 * @param ctx Contexto do protocolo.
 * @param expected Array de tipos de mensagens
 * @param len Tamanho do array.
 * @param timeout Tempo para timeout.
 * @return Um dos tipos de mensagens determinados pelo chamador ou TYPE_ERROR, se não for nenhum.
 */
u8
kermit_recv_expected(kermit_context_t* ctx, u8* expected, usize len, time_t timeout);

/**
 * @brief Confirma o recebimento de uma mensagem e envia ACK.
 *
 * @param ctx Contexto do protocolo.
 */
void
kermit_confirm_message_received(kermit_context_t* ctx);
/*************************************************************************/

/************************ Transferência de Arquivos **********************/
void
kermit_send_file(kermit_context_t* ctx, char* file_path, u8 file_ttype, char* file_name);

void
kermit_receive_file(kermit_context_t* ctx, char* save_path);
/*************************************************************************/

/*
 ***********************************************************
 *                                                         *
 *                        Depuração                        *
 *                                                         *
 ***********************************************************
 */

// #ifdef DEBUG
// #ifdef SERVER_SIDE
// #define DEBUG_PACKET_HEADER(pkt) debug_packet_header(pkt)
// #else
// #define DEBUG_PACKET_HEADER(pkt) ((void) 0)
// #endif

#ifdef DEBUG
#ifdef SERVER_SIDE
#define DEBUG_PACKET_HEADER(pkt) debug_packet_header(pkt)
#else
#define DEBUG_PACKET_HEADER(pkt) ((void) 0)
#endif
#else
#define DEBUG_PACKET_HEADER(pkt) ((void) 0)
#endif

char*
type_to_string(u8 type);

void
debug_packet_header(kermit_message_t pkt);

void
debug_kermit_context(kermit_context_t* ctx);

#endif // __KERMIT__
