#include <assert.h>
#include "node.h"

void node_init(node_t *n, uint32_t n_id, uint32_t total_n,
        server_t *serv, network_t *net) { 
    n->n_id = n_id;
    n->total_n = total_n;
    n->serv = serv;
    n->net = net;
}


void node_send(node_t *n, msg_t msg) {
    msg.src_id = n->n_id;
    network_send(n->net,msg); 
}

void node_set_timeout(node_t *n, msg_t msg) {
    // assert(msg.op == MSG_OPTIMEOUT);
    msg.src_id = n->n_id;
    msg.dst_id = n->n_id; // timeout should be sent from self to self

    network_timeout(n->net, msg);
}

void node_broadcast(node_t *n, msg_t msg) {
    msg.src_id = n->n_id;
    network_broadcast(n->net, msg, n->total_n); 
}

void node_recv(node_t *n, msg_t msg) {
    assert((msg.src == MSG_SRCCLIENT || 
                msg.op == MSG_OPTIMEOUT ||
                msg.src_id != n->n_id) 
            && msg.dst_id == n->n_id);
    
    ctx_t ctx = (ctx_t) {
        .serv_ctx = (uint64_t)n->serv,
        .env_ctx = (uint64_t)n,
    };

    serv_recv(ctx, msg);
}
