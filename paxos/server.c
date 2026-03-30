#include "server.h"
#include "node.h"


void serv_init(server_t *serv,
        uint32_t server_total,
        on_client_msg_fn on_client_msg,
        on_node_msg_fn on_node_msg) {

    serv->accepted_val = 0;
    serv->accepted_N = 0;
    serv->promised_N = 0;
    serv->proposed_N = 0;
    serv->num_accepted = 0;
    serv->max_retries = 3;
    serv->is_decided = 1;

    serv->server_total = server_total;
    serv->server_maj = (server_total/2) + 1;

    serv->status = ST_IDLE;

    serv->on_client_msg = on_client_msg;
    serv->on_node_msg = on_node_msg;

    for (unsigned i = 0; i < MAX_DECIDED; i++) serv->decided_vals[i] = '_';
}

/* RPC handler that receive a msg and 
 * updates the state accordingly */
void serv_recv(ctx_t ctx, msg_t msg) {

    if (!ctx.env_ctx || !ctx.serv_ctx) 
        return;
   
    server_t *serv = (server_t *) ctx.serv_ctx;

    if (msg.src == MSG_SRCCLIENT) serv->on_client_msg(ctx, msg);
    else serv->on_node_msg(ctx, msg);
}

void serv_send(ctx_t ctx, msg_t msg, uint8_t is_broadcast) {

    if (!ctx.env_ctx || !ctx.serv_ctx) 
        return;
   
    node_t *n = (node_t *) ctx.env_ctx;

    if (is_broadcast) node_broadcast(n, msg);
    else node_send(n, msg);
}


void serv_set_timeout(ctx_t ctx, msg_t msg) {

    if (!ctx.env_ctx || !ctx.serv_ctx) 
        return;
    
    node_t *n = (node_t *) ctx.env_ctx;

    node_set_timeout(n, msg);
}
