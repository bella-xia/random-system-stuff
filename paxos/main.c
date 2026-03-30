#include <stdio.h>
#include <string.h>

#include "network.h"
#include "node.h"
#include "serv-impls.h"

#define MAX_NODE 10
#define LEADER_1PC_IMPL

static server_t servers[MAX_NODE]; // assume as many server as nodes for now
static node_t nodes[MAX_NODE];

static node_t *get_node(uint32_t node_id) {
    if (node_id >= MAX_NODE) return 0;
    return &nodes[node_id];
}


static void net_on_msg(msg_t msg) {
    // printf("[NODE %d] received message %d\n", n_id, msg.val);
    node_t *n = get_node(msg.dst_id);
    node_recv(n, msg);
}

int main(void) {

    network_t *net = network_new(net_on_msg);

    for (uint32_t i = 0; i < MAX_NODE; i++) {
        serv_init(&servers[i], MAX_NODE,
                twopc_on_client,
                twopc_on_node
                );
    }

    for (uint32_t n_id = 0; n_id < MAX_NODE; n_id++) {
        node_init(&nodes[n_id],
                n_id, MAX_NODE, 
                &servers[n_id], net);
    }

    msg_t msg = (msg_t) {
        .val = 'h',
        .src = MSG_SRCCLIENT,

        .src_id = 1,
        .dst_id = 1
    };
    const char *samp_str = "hello world";
    // ello world";

    for (unsigned i = 0; i < strlen(samp_str); i++) {
        msg.val = samp_str[i];
        uint32_t target_node = i % MAX_NODE;
        msg.src_id = target_node;
        msg.dst_id = target_node;
        node_recv(&nodes[target_node], msg);
    }
    /*
    msg_t client_msg1 = (msg_t) {
        .val = 'h',
        .src = MSG_SRCCLIENT,

        .src_id = 1,
        .dst_id = 1
    };
    
    node_recv(&nodes[1], client_msg1);
    msg_t client_msg2 = (msg_t) {
        .val = 'e',
        .src = MSG_SRCCLIENT,

        .src_id = 2,
        .dst_id = 2,
    };

    node_recv(&nodes[2], client_msg2);
    */
    while (network_recv(net)) ;
    network_delete(net);

    for (unsigned i = 0; i < MAX_NODE; i++) {
        servers[i].decided_vals[servers[i].accepted_N] = 0;
        printf("[SERVER %d] received msg %s\n", 
                i, servers[i].decided_vals);
    }
    return 0;
}
