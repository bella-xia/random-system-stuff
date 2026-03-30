#ifndef __SERVER_H__
#define __SERVER_H__

#include <stdint.h>
#include "message.h"

#define MAX_DECIDED 64

// used to store node's pointer
typedef struct {
    uint64_t serv_ctx;
    uint64_t env_ctx;
} ctx_t;

typedef enum {
    ST_PREPARING,
    ST_ACCEPTING,
    ST_IDLE
} status_t;

typedef void (*on_client_msg_fn)(ctx_t ctx, msg_t msg);
typedef void (*on_node_msg_fn)(ctx_t ctx, msg_t msg);

typedef struct server {
    // only assigned to any server, no other server should ever assign it a different value
    uint8_t decided_vals[MAX_DECIDED];  
    uint8_t accepted_val; 
    uint32_t accepted_N, promised_N, proposed_N;
    uint32_t num_accepted, num_declined;
    uint32_t server_total, server_maj; // (server_total/2) + 1
       
    uint8_t is_decided;
    uint8_t num_retries, max_retries;
    
    status_t status;
 
    on_client_msg_fn on_client_msg;
    on_node_msg_fn on_node_msg;
} server_t;

void serv_init(server_t *serv,
        uint32_t server_total,
        on_client_msg_fn on_client_msg,
        on_node_msg_fn on_node_msg);

// those functions are the ones that differ per algorithm?
// they should also be the only one exposed to the public?
void serv_send(ctx_t ctx, msg_t msg, uint8_t is_broadcast);
void serv_set_timeout(ctx_t ctx, msg_t msg);
void serv_recv(ctx_t ctx, msg_t msg);

#endif
