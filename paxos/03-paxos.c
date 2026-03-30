#include <stdio.h>
#include <assert.h>

#include "serv-impls.h"
#define DEBUG_MODE

static void on_prepare(ctx_t ctx, server_t *serv, msg_t msg);
static void on_accept(ctx_t ctx, server_t *serv, msg_t msg);
static void on_response(ctx_t ctx, server_t *serv, msg_t msg);
static void on_prepare_response(ctx_t ctx, server_t *serv, msg_t msg);
static void on_timeout(ctx_t ctx, server_t *serv, msg_t msg);

void paxos_on_client(ctx_t ctx, msg_t msg) {
    if (!ctx.env_ctx || !ctx.serv_ctx) return;

    server_t *serv = (server_t *)ctx.serv_ctx;

    if (serv->status != ST_IDLE) {
        // previous one has not finished
        // re-inserting it to the network for now
#ifdef DEBUG_MODE
        printf("[SERVER #%d] received client msg with val=%d when prev transactions has not commited, delaying message\n", 
                msg.dst_id, msg.val);
#endif
        serv_set_timeout(ctx, msg);
        return;
    }
  
    msg_t prep_msg = (msg_t) { 
        .src_id = 0,  // will be filled upstream.
        .dst_id = 0,  // no node-level abstraction here
        
        .val = msg.val,
        .proposed_n = ++serv->proposed_N, 

        .op = MSG_OPPREPARE, // try to ask if it prepares this one
        .src = MSG_SRCNODE,
    };
    
    serv->num_accepted = 1; // re-used, taken as num_commited for now
    serv->num_declined = 0;
    serv->num_retries = 0;
    serv->accepted_val = 0;
    serv->accepted_N = 0;

    serv->status = ST_PREPARING; 

    serv_send(ctx, prep_msg, 1);
   
    // TODO: timeout probably also need state keeping
    msg_t timeout_msg = (msg_t) {
        .val = msg.val,
        .proposed_n = serv->proposed_N,
        .op = MSG_OPTIMEOUT,
        .src = MSG_SRCNODE,
        .serv_status = serv->status,
    };

    serv_set_timeout(ctx, timeout_msg);
#ifdef DEBUG_MODE
    printf("[SERVER #%d] proposed val=%d at xid=%d\n",
        msg.dst_id, msg.val, msg.proposed_n);
#endif
}

void paxos_on_node(ctx_t ctx, msg_t msg) {

    if (!ctx.env_ctx || !ctx.serv_ctx) return;
    server_t *serv = (server_t *)ctx.serv_ctx;

    switch (msg.op) {
        case MSG_OPPREPARE:
            on_prepare(ctx, serv, msg);
            break;

        case MSG_OPPROMISE:
        case MSG_OPPREPREJ:
            on_prepare_response(ctx, serv, msg);
            break;

        case MSG_OPACCEPT: 
            on_accept(ctx, serv, msg);
            break;
        
        case MSG_OPACCEPTED:
        case MSG_OPACCREJ:
            on_response(ctx, serv, msg);
            break;

        case MSG_OPTIMEOUT: 
            on_timeout(ctx, serv, msg);
            break;

        default:
#ifdef DEBUG_MODE
            printf("[SERVER #%d] receive packet [%d->%d] with OP %d\n",
                    msg.dst_id, msg.src_id, msg.dst_id, msg.op);
#endif
            break;
    }
}

static void on_prepare(ctx_t ctx, server_t *serv, msg_t msg) {
    msg_t reprep_msg = (msg_t) {
        .src_id = msg.dst_id,
        .dst_id = msg.src_id,
        .val = msg.val,
        .proposed_n = msg.proposed_n,

        .src = MSG_SRCNODE,
    };

    if (msg.proposed_n <= serv->promised_N) {
        reprep_msg.op = MSG_OPPREPREJ;
        serv_send(ctx, reprep_msg, 0);
    }
    else {
        reprep_msg.op = MSG_OPPROMISE;
        reprep_msg.accepted_val = serv->accepted_val;
        reprep_msg.accepted_n = serv->accepted_N; 
        serv->promised_N = msg.proposed_n;
        serv_send(ctx, reprep_msg, 0);
    }
}

static void on_prepare_response(ctx_t ctx, server_t *serv, msg_t msg) {
    if (msg.proposed_n != serv->proposed_N) return;
    if (serv->status != ST_PREPARING) return;

    if (msg.op == MSG_OPPROMISE) {
        serv->num_accepted++;
        if (serv->accepted_N < msg.accepted_n) {
            serv->accepted_val = msg.accepted_val;
            serv->accepted_N = msg.accepted_n;
        }

            uint32_t chosen_val = (serv->accepted_N > 0) ? serv->accepted_val : msg.val;

#ifdef DEBUG_MODE
        printf("[SERVER #%d] received PROMISE from nid=%d, accept hist=%d at xid=%d [%d/%d accepted]\n",
                msg.dst_id, msg.src_id, msg.accepted_val, 
                msg.accepted_n, serv->num_accepted, serv->server_total);
#endif

        if (serv->num_accepted >= serv->server_maj) {
            
#ifdef DEBUG_MODE
            printf("[SERVER #%d] reached majority, start ACCEPTED PHASE\n",
                msg.dst_id);
#endif
            msg_t accepted_msg = (msg_t) {
                .src_id = 0,
                .dst_id = 0,

                .val = chosen_val,
                .proposed_n = serv->proposed_N,

                .op = MSG_OPACCEPT,
                .src = MSG_SRCNODE,
            };
            serv_send(ctx, accepted_msg, 1); // broadcast accepted
             
            // reset for commit phase
            serv->num_accepted = 1;
            serv->num_declined = 0;
 
            serv->accepted_N = serv->proposed_N;
            serv->decided_vals[serv->accepted_N-1] = chosen_val;
            serv->accepted_val = chosen_val;
            serv->num_retries = 0; // reset retries
            serv->status = ST_ACCEPTING;
            
            msg_t timeout_msg = (msg_t) {
                .val = chosen_val,
                .proposed_n = serv->proposed_N,
                .op = MSG_OPTIMEOUT,
                .src = MSG_SRCNODE,
                .serv_status = serv->status,
            };

            serv_set_timeout(ctx, timeout_msg);
#ifdef DEBUG_MODE
            printf("[SERVER #%d] ACCEPT val=%d at xid=%d\n",
                msg.dst_id, chosen_val, msg.proposed_n);
#endif
        }
    }
    else {
        serv->num_declined++;
#ifdef DEBUG_MODE
        printf("[SERVER #%d] received REJECT from nid=%d, proposal val=%d at xid=%d [%d/%d declined]\n",
            msg.dst_id, msg.src_id, msg.val, 
            msg.proposed_n, serv->num_declined, serv->server_total);
#endif
        // received a decline majority
        if (serv->num_declined >= serv->server_maj) {
#ifdef DEBUG_MODE
            printf("[SERVER #%d] majority declined, retrying with higher proposed_N\n", msg.dst_id);
#endif

            msg_t prepare_msg = (msg_t) {
                .src_id = 0,  // will be filled upstream.
                .dst_id = 0,  // no node-level abstraction here

                .val = msg.val,
                .proposed_n = ++serv->proposed_N, 

                .op = MSG_OPPREPARE,
                .src = MSG_SRCNODE,
            };

            serv->num_accepted = 1; // counting themselves
            serv->num_declined = 0;
            serv->num_retries = 0;
            serv_send(ctx, prepare_msg, 1);

            msg_t timeout_msg = (msg_t) {
                .val = msg.val,
                .proposed_n = serv->proposed_N,
                .op = MSG_OPTIMEOUT,
                .src = MSG_SRCNODE,
                .serv_status = serv->status,
            };

            serv_set_timeout(ctx, timeout_msg);
#ifdef DEBUG_MODE
            printf("[SERVER #%d] request commit for val=%d at xid=%d\n",
                msg.dst_id, msg.val, 
                msg.proposed_n);
#endif
        }
    }
}

static void on_accept(ctx_t ctx, server_t *serv, msg_t msg) {
    msg_t recom_msg = (msg_t) {
        .src_id = msg.dst_id,
        .dst_id = msg.src_id,
        .val = msg.val,
        .proposed_n = msg.proposed_n,

        .src = MSG_SRCNODE,
    };
    
    if (msg.proposed_n >= serv->promised_N) {
        recom_msg.op = MSG_OPACCEPTED;
#ifdef DEBUG_MODE
        printf("[SERVER #%d] received ACCEPT from nid=%d, proposal val=%d at promised xid=%d [server promised %d accepted %d]. ACCEPTED\n",
        msg.dst_id, msg.src_id, msg.val, msg.proposed_n, 
        serv->promised_N, serv->accepted_N);
#endif
        serv->accepted_val = msg.val;
        serv->promised_N = msg.proposed_n;
        serv->accepted_N = msg.proposed_n;
        serv->decided_vals[serv->accepted_N - 1] = msg.val;
        serv_send(ctx, recom_msg, 0);

    } else { 
        recom_msg.op = MSG_OPACCREJ;
#ifdef DEBUG_MODE
        printf("[SERVER #%d] received ACCEPT from nid=%d, proposal val=%d at xid=%d [server promised %d accepted %d], REJECTED\n",
        msg.dst_id, msg.src_id, msg.val, 
        msg.proposed_n, 
        serv->promised_N, serv->accepted_N);
#endif
    serv_send(ctx, recom_msg, 0);
    }
}

static void on_response(ctx_t ctx, server_t *serv, msg_t msg) {
    if (msg.proposed_n != serv->proposed_N) return;
    if (serv->status != ST_ACCEPTING) return;

    if (msg.op == MSG_OPACCEPTED) {

            serv->num_accepted++;
#ifdef DEBUG_MODE
            printf("[SERVER #%d] received ACCEPTED from nid=%d, proposal val=%d at xid=%d [%d/%d accepted]\n",
                msg.dst_id, msg.src_id, msg.val, msg.proposed_n, 
                serv->num_accepted, serv->server_total);
#endif

            if (serv->num_accepted >= serv->server_maj) {
                serv->status = ST_IDLE;
                
#ifdef DEBUG_MODE
                printf("[SERVER #%d] reached majority, accepted\n", msg.dst_id);
#endif
            }
    }
    else
    {
        serv->num_declined++;
#ifdef DEBUG_MODE
        printf("[SERVER #%d] received REJECT from nid=%d, proposal val=%d at xid=%d [%d/%d declined]\n",
            msg.dst_id, msg.src_id, msg.val, msg.proposed_n, serv->num_declined, serv->server_total);
#endif
        // received a decline majority, move up the proposed id
        if (serv->num_declined >= serv->server_maj) {
#ifdef DEBUG_MODE
        printf("[SERVER #%d] majority declined, retrying with higher proposed_N\n",
                msg.dst_id);
#endif
        msg_t propose_msg = (msg_t) {
        .src_id = 0,  // will be filled upstream.
        .dst_id = 0,  // no node-level abstraction here

        .val = msg.val,
        .proposed_n = ++serv->proposed_N, 

        .op = MSG_OPPREPARE,
        .src = MSG_SRCNODE,
    };
    
    serv->accepted_val = 0;
    serv->accepted_N = 0;
    serv->num_accepted = 1; // counting themselves
    serv->num_declined = 0;
    serv->is_decided = 0;  // not decided yet
    serv->num_retries = 0; // reset retries
    serv->status = ST_PREPARING;
    serv_send(ctx, propose_msg, 1);

    msg_t timeout_msg = (msg_t) {
        .val = msg.val,
        .proposed_n = serv->proposed_N,
        .op = MSG_OPTIMEOUT,
        .src = MSG_SRCNODE,
        .serv_status = serv->status,
    };

    serv_set_timeout(ctx, timeout_msg);
#ifdef DEBUG_MODE
    printf("[SERVER #%d] request commit for val=%d at xid=%d\n",
        msg.dst_id, msg.val, msg.proposed_n);
#endif
        }
    }
}

static void on_timeout(ctx_t ctx, server_t *serv, msg_t msg) {
    assert (msg.serv_status == ST_ACCEPTING || msg.serv_status == ST_PREPARING);
    if (msg.proposed_n != serv->proposed_N) return;
    if (serv->status != msg.serv_status) return; // passed

    printf("[SERVER #%d] recieved timeout on nid=%d phase_id=%d\n",
            msg.dst_id, msg.proposed_n, serv->status);

        ++serv->num_retries;
        if (serv->num_retries <= serv->max_retries) {
#ifdef DEBUG_MODE
            printf("[SERVER #%d] phase_id=%d request timeout. Retry [%d/%d]\n",
                msg.dst_id, msg.serv_status, serv->num_retries, serv->max_retries);
#endif
            msg_t resend_msg = (msg_t) {
            .src_id = 0,  // will be filled upstream.
            .dst_id = 0,  // no node-level abstraction here

            .val = msg.val,
            .proposed_n = serv->proposed_N, 

            .op = (serv->status == ST_ACCEPTING) ? MSG_OPACCEPT : MSG_OPPREPARE,
            .src = MSG_SRCNODE,
            };

            serv->num_accepted = 1;
            serv->num_declined = 0;
            serv_send(ctx, resend_msg, 1);

            msg_t timeout_msg = (msg_t) {
                .val = msg.val,
                .proposed_n = serv->proposed_N,
                .op = MSG_OPTIMEOUT,
                .src = MSG_SRCNODE,
                .serv_status = serv->status,
            };

            serv_set_timeout(ctx, timeout_msg);
        } 
        else {
#ifdef DEBUG_MODE
            printf("[SERVER #%d] request timeout with maximal retry. discard.\n",
                    msg.dst_id);
#endif
            serv->status = ST_IDLE;
        }     
}
