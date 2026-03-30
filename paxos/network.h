#ifndef __NETWORK_H__
#define __NETWORK_H__

#include "message.h"
#include "lib/pqueue.h"

#define PQ_CAPACITY 128 // needs to be larger than maximum events cause it is a tree

typedef void (*net_on_msg_fn)(msg_t msg);

typedef struct event{
    msg_t msg;
    uint32_t send_ts, recv_ts;
} event_t;

typedef struct {
    pq_t *events;
    uint32_t curr_ts; // not really timestamp, just random integer
    net_on_msg_fn on_msg;
} network_t;

network_t *network_new(net_on_msg_fn on_msg);
void network_delete(network_t *net);
uint8_t network_send(network_t *net, msg_t msg);
uint8_t network_timeout(network_t *net, msg_t msg);
uint8_t network_broadcast(network_t *net, msg_t msg, uint32_t max_node);
uint8_t network_recv(network_t *net);

#endif
