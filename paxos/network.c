#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include "network.h"

#define DROP_PROB 33  // used to simulate lossy network, 1/3 can be lost
#define MAX_DELAY 10
// #define DEBUG_MODE

static int event_cmp(const void *d1, const void *d2) {
    const event_t *ev1 = (const event_t *)d1;
    const event_t *ev2 = (const event_t *)d2;
    if (ev1->recv_ts < ev2->recv_ts) return 1; // avoid overflow / underflow
    if (ev1->recv_ts > ev2->recv_ts) return -1;
    return 0;
}

network_t *network_new(net_on_msg_fn on_msg) {
    network_t *net = malloc(sizeof(network_t));
    net->events = pq_new(event_cmp, PQ_CAPACITY);
    net->curr_ts = 0;
    net->on_msg = on_msg;
    return net; 
}

void network_delete(network_t *net) {
    if (!net) return;

    event_t *ev;
    while (pq_deq(net->events, (void **)&ev)) free(ev);
    pq_del(net->events);
    free(net);
}

uint8_t network_send(network_t *net, msg_t msg) {
    if (!net || !net->events) return 0;
    if (rand() % 100 < DROP_PROB) {
#ifdef DEBUG_MODE
        printf("NETWORK SEND [%d->%d] packet simulated loss\n",
           msg.src_id, msg.dst_id); 
#endif
        return 1; // simulate packet loss
    }

    uint32_t delay = 1 + rand() % MAX_DELAY;
    event_t *ev = malloc(sizeof(event_t));
    ev->send_ts = net->curr_ts;
    ev->recv_ts = net->curr_ts + delay;
    ev->msg = msg;
#ifdef DEBUG_MODE
    printf("NETWORK SEND [%d->%d] packet to be received at time %d\n",
           msg.src_id, msg.dst_id, ev->recv_ts); 
#endif

    uint8_t status = pq_enq(net->events, ev);
    if (!status) free(ev);
    return status;
}
 
uint8_t network_timeout(network_t *net, msg_t msg) {
    if (!net || !net->events) return 0;

    event_t *ev = malloc(sizeof(event_t));
    ev->send_ts = net->curr_ts;
    ev->recv_ts = net->curr_ts + 2 * MAX_DELAY; // assume now that max latency = rtt = 2 * max single-packet delay
    ev->msg = msg;
#ifdef DEBUG_MODE
    printf("NETWORK SEND [%d->%d] packet to be received at time %d\n",
           msg.src_id, msg.dst_id, ev->recv_ts); 
#endif

    uint8_t status = pq_enq(net->events, ev);
    if (!status) free(ev);
    return status;
}

uint8_t network_broadcast(network_t *net, msg_t msg, uint32_t max_node) {
    uint8_t status, ret_status = 1;
    for (uint32_t dst_id = 0; dst_id < max_node; dst_id++) {
        if (msg.src_id == dst_id) continue; // don't send to self
        msg_t msg_new = msg;
        msg_new.dst_id = dst_id;
        status = network_send(net, msg_new); 
        ret_status &= status;
    }
    return ret_status;
}

uint8_t network_recv(network_t *net) {
    if (!net || !net->events) return 0;
    event_t *ev = NULL;
    uint8_t status = pq_deq(net->events, (void **)&ev);
    if (!status || ev == NULL) return 0; 
    assert(ev->recv_ts >= net->curr_ts);
    net->curr_ts = ev->recv_ts; // increment time this way :)
    msg_t msg = ev->msg;
    free(ev);
#ifdef DEBUG_MODE
    printf("NETWORK RECV [%d->%d] packet at time %d\n",
           msg.src_id, msg.dst_id, net->curr_ts); 
#endif

    net->on_msg(msg);
    return 1;
}
