#ifndef __MESSAGE_H__
#define __MESSAGE_H__

#include <stdint.h>

typedef enum {
    // naive majority implementation 
    MSG_OPPROPOSE,
    MSG_OPACCEPT,
    MSG_OPACCEPTED,
    MSG_OPDECLINE,
    MSG_OPTIMEOUT,
    
    // naive 1PC + leader
    MSG_OPCOMMIT,
    MSG_OPCOMMITED,
    MSG_OPABORT,
    MSG_OPACK,
    MSG_OPNAK,

    // 2PC

    // paxos
    MSG_OPPREPARE,
    MSG_OPPROMISE,
    MSG_OPPREPREJ,
    MSG_OPACCREJ,
} msgop_t;

typedef enum {
    MSG_SRCCLIENT,
    MSG_SRCNODE,
} msgsrc_t;

typedef struct {
    uint32_t src_id, dst_id;
    uint32_t proposed_n, accepted_n;
    uint8_t val, accepted_val;
    uint32_t serv_status; // unused except for PAXOS timeout
    msgop_t op;
    msgsrc_t src;
} msg_t;

#endif
