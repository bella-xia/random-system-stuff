#ifndef __NODE_H__
#define __NODE_H__

#include "server.h" // isolate node-level abstraction and server-level
#include "message.h"
#include "network.h"

typedef void (*on_msg_fn)(uint32_t n_id, msg_t msg);  // TODO: assuming msg is a uint32_t val for now
typedef void (*on_timeout_fn)(uint32_t n_id);


typedef struct node {
    uint32_t n_id;
    uint32_t total_n;
    server_t *serv;
    network_t *net;
} node_t;

void node_init(node_t *n, uint32_t n_id, uint32_t total_n,
        server_t *serv, network_t *net);
void node_recv(node_t *n, msg_t msg);
void node_send(node_t *n, msg_t msg);
void node_set_timeout(node_t *n, msg_t msg);
void node_broadcast(node_t *n, msg_t msg);
#endif
