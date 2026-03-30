#include <stdio.h>
#include "serv-impls.h"

#define DEBUG_MODE

static void on_propose(ctx_t ctx, server_t *serv, msg_t msg);
static void on_response(ctx_t ctx, server_t *serv, msg_t msg);
static void on_timeout(ctx_t ctx, server_t *serv, msg_t msg);

void naive_maj_on_client(ctx_t ctx, msg_t msg) {
    // for now: just take whatever 
    // value client has and starts proposing
    // assuming now we only send one request 
    // (i.e. no problem of client sending during one round of 
    // consensus

    if (!ctx.env_ctx || !ctx.serv_ctx) return;
    server_t *serv = (server_t *)ctx.serv_ctx;

   msg_t propose_msg = (msg_t) {
       .src_id = 0,  // will be filled upstream.
       .dst_id = 0,  // no node-level abstraction here
        
       .val = msg.val,
       .proposed_n = ++serv->proposed_N, 

       .op = MSG_OPPROPOSE,
       .src = MSG_SRCNODE,
   };
    
    serv->accepted_val = msg.val;

    serv->accepted_N = serv->proposed_N;
    serv->decided_vals[serv->accepted_N-1] = msg.val;
    serv->num_accepted = 1; // counting themselves
    serv->num_declined = 0;
    serv->is_decided = 0;  // not decided yet
    serv->num_retries = 0; // reset retries
    serv_send(ctx, propose_msg, 1);
    
    msg_t timeout_msg = (msg_t) {
        .val = msg.val,
       .proposed_n = serv->proposed_N,
       .op = MSG_OPTIMEOUT,
       .src = MSG_SRCNODE,
   };

   serv_set_timeout(ctx, timeout_msg);
#ifdef DEBUG_MODE
   printf("[PROPOSE SERVER] proposed val=%d at xid=%d\n",
           msg.val, msg.proposed_n);
#endif
}

void naive_maj_on_node(ctx_t ctx, msg_t msg) {

    if (!ctx.env_ctx || !ctx.serv_ctx) return;
    server_t *serv = (server_t *)ctx.serv_ctx;

    switch (msg.op) {
        case MSG_OPPROPOSE: 
            on_propose(ctx, serv, msg);
            break;

        case MSG_OPACCEPT:
        case MSG_OPDECLINE:
            on_response(ctx, serv, msg);
            break;

        case MSG_OPTIMEOUT: 
            on_timeout(ctx, serv, msg);
            break;

        default:
#ifdef DEBUG_MODE
            printf("received packet [%d->%d] with opcode %d\n",
                    msg.src_id, msg.dst_id, msg.op);
#endif
            break;
    }
}

static void on_propose(ctx_t ctx, server_t *serv, msg_t msg) {
    msg_t repro_msg = (msg_t) {
        .src_id = msg.dst_id,
        .dst_id = msg.src_id,
        .val = msg.val,
        .proposed_n = msg.proposed_n,

        .src = MSG_SRCNODE,
    };

    if (msg.proposed_n > serv->accepted_N) {
        repro_msg.op = MSG_OPACCEPT;
#ifdef DEBUG_MODE
        printf("[RECV SERVER] received PROPOSE from nid=%d, proposal val=%d at xid=%d larger than present xid=%d, ACCEPT\n",
        msg.src_id, msg.val, msg.proposed_n, serv->accepted_N);
#endif
        serv->accepted_val = msg.val;
        serv->accepted_N = msg.proposed_n;
        serv->decided_vals[serv->accepted_N-1] = msg.val;
        serv_send(ctx, repro_msg, 0);

    } else if (msg.proposed_n != serv->accepted_N || msg.val != serv->accepted_val) { 
        repro_msg.op = MSG_OPDECLINE;
#ifdef DEBUG_MODE
        printf("[RECV SERVER] received DECLINE from nid=%d, proposal val=%d at xid=%d smaller than xid=%d, DECLINE\n",
        msg.src_id, msg.val, msg.proposed_n, serv->accepted_N);
#endif
    serv_send(ctx, repro_msg, 0);
    }
}

static void on_response(ctx_t ctx, server_t *serv, msg_t msg) {
    if (msg.proposed_n != serv->proposed_N) return;

    if (msg.op == MSG_OPACCEPT)
    {
        if (serv->is_decided) {
#ifdef DEBUG_MODE
            printf("[PROPOSE SERVER] received ACCEPT from nid=%d, proposal val=%d at xid=%d, discard\n",
            msg.src_id, msg.val, msg.proposed_n); 
#endif
        }
        else {
            serv->num_accepted++;
#ifdef DEBUG_MODE
            printf("[PROPOSE SERVER] received ACCEPT from nid=%d, proposal val=%d at xid=%d [%d/%d accepted]\n",
                msg.src_id, msg.val, msg.proposed_n, 
                serv->num_accepted, serv->server_total);
#endif

            if (serv->num_accepted >= serv->server_maj) {
                serv->is_decided = 1;
#ifdef DEBUG_MODE
                printf("[PROPOSE SERVER] reached majority, proposal accepted\n");
#endif
            }
        }
    }
    else
    {
        serv->num_declined++;
#ifdef DEBUG_MODE
        printf("[PROPOSE SERVER] received DECLINE from nid=%d, proposal val=%d at xid=%d [%d/%d declined]\n",
            msg.src_id, msg.val, msg.proposed_n, serv->num_declined, serv->server_total);
#endif
        // received a decline majority, move up the proposed id
        if (serv->num_declined >= serv->server_maj) {
#ifdef DEBUG_MODE
        printf("[PROPOSE SERVER] majority declined, retrying with higher proposed_N\n");
#endif

        msg_t propose_msg = (msg_t) {
        .src_id = 0,  // will be filled upstream.
        .dst_id = 0,  // no node-level abstraction here

        .val = msg.val,
        .proposed_n = ++serv->proposed_N, 

        .op = MSG_OPPROPOSE,
        .src = MSG_SRCNODE,
    };

        serv->accepted_val = msg.val;
        serv->accepted_N = serv->proposed_N;
        serv->num_accepted = 1; // counting themselves
        serv->num_declined = 0;
        serv->is_decided = 0;  // not decided yet
        serv->num_retries = 0; // reset retries
        serv_send(ctx, propose_msg, 1);

        msg_t timeout_msg = (msg_t) {
            .val = msg.val,
            .proposed_n = serv->proposed_N,
            .op = MSG_OPTIMEOUT,
            .src = MSG_SRCNODE,
        };

        serv_set_timeout(ctx, timeout_msg);
#ifdef DEBUG_MODE
        printf("[PROPOSE SERVER] proposed val=%d at xid=%d\n",
            msg.val, msg.proposed_n);
#endif
        }
    }
}

static void on_timeout(ctx_t ctx, server_t *serv, msg_t msg) 
{
    if (msg.proposed_n == serv->proposed_N 
            && msg.val == serv->accepted_val 
            && !serv->is_decided) {
        ++serv->num_retries;
        if (serv->num_retries <= serv->max_retries) {
#ifdef DEBUG_MODE
    printf("[PROPOSE SERVER] proposal timeout. Retry [%d/%d]\n",
            serv->num_retries, serv->max_retries);

#endif
    msg_t propose_msg = (msg_t) {
    .src_id = 0,  // will be filled upstream.
    .dst_id = 0,  // no node-level abstraction here

    .val = msg.val,
    .proposed_n = serv->proposed_N, 

    .op = MSG_OPPROPOSE,
    .src = MSG_SRCNODE,
    };

    serv->accepted_val = msg.val;
    serv->accepted_N = serv->proposed_N;
    serv->is_decided = 0;  // not decided yet
    serv->num_declined = 0;
    serv_send(ctx, propose_msg, 1);

    msg_t timeout_msg = (msg_t) {
        .val = msg.val,
        .proposed_n = serv->proposed_N,
        .op = MSG_OPTIMEOUT,
        .src = MSG_SRCNODE,
    };

    serv_set_timeout(ctx, timeout_msg);
#ifdef DEBUG_MODE
    printf("[PROPOSE SERVER] proposed val=%d at xid=%d\n",
        msg.val, msg.proposed_n);
#endif
        } else {
#ifdef DEBUG_MODE
    printf("[PROPOSE SERVER] proposal timeout with maximal retry. discard.\n");

#endif
        }

    }
}

