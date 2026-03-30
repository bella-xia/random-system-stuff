#include <stdio.h>
#include "serv-impls.h"
#define DEBUG_MODE

static void on_commit(ctx_t ctx, server_t *serv, msg_t msg);
static void on_result(ctx_t ctx, server_t *serv, msg_t msg);
static void on_response(ctx_t ctx, server_t *serv, msg_t msg);
static void on_timeout(ctx_t ctx, server_t *serv, msg_t msg);

void nonleader_1pc_on_client(ctx_t ctx, msg_t msg) {
  if (!ctx.env_ctx || !ctx.serv_ctx) return;

  msg.dst_id = 0;
  serv_send(ctx, msg, 0);
#ifdef DEBUG_MODE
   printf("[NONLEAD SERVER] received client msg with proposed v=%d, forwarding to leader\n", 
           msg.val);
#endif
}

void leader_1pc_on_client(ctx_t ctx, msg_t msg) {
  if (!ctx.env_ctx || !ctx.serv_ctx) return;

  server_t *serv = (server_t *)ctx.serv_ctx;

  if (!serv->is_decided) {
      // previous one has not finished
      // re-inserting it to the network for now
#ifdef DEBUG_MODE
   printf("[LEADER SERVER] received client msg with val=%d when prev transactions has not commited, delaying message\n",
           msg.val);
#endif
      serv_set_timeout(ctx, msg);
      return;
  }

   msg_t commit_msg = (msg_t) {
       .src_id = 0,  // will be filled upstream.
       .dst_id = 0,  // no node-level abstraction here
        
       .val = msg.val,
       .proposed_n = ++serv->proposed_N, 

       .op = MSG_OPCOMMIT,
       .src = MSG_SRCNODE,
   };
   
   serv->accepted_val = msg.val;
   serv->accepted_N = serv->proposed_N;
   serv->decided_vals[serv->accepted_N-1] = msg.val;
   serv->num_accepted = 1; // re-used, taken as num_commited for now
   serv->num_declined = 0;
   serv->is_decided = 0;  // re-used, taken as is_commited for now
   serv->num_retries = 0; // reset retries
   serv_send(ctx, commit_msg, 1);
    
   msg_t timeout_msg = (msg_t) {
       .val = msg.val,
       .proposed_n = serv->proposed_N,
       .op = MSG_OPTIMEOUT,
       .src = MSG_SRCNODE,
   };

   serv_set_timeout(ctx, timeout_msg);
#ifdef DEBUG_MODE
   printf("[LEADER SERVER] proposed val=%d at xid=%d\n",
           msg.val, msg.proposed_n);
#endif
}
void combined_1pc_on_node(ctx_t ctx, msg_t msg) {

    if (!ctx.env_ctx || !ctx.serv_ctx) return;
    server_t *serv = (server_t *)ctx.serv_ctx;

    switch (msg.op) {
        case MSG_OPCOMMIT: 
            on_commit(ctx, serv, msg);
            break;
        
        case MSG_OPACK:
        case MSG_OPNAK:
            on_response(ctx, serv, msg);
            break;
        
        case MSG_OPCOMMITED:
        case MSG_OPABORT:
            on_result(ctx, serv, msg);
            break;

        case MSG_OPTIMEOUT: 
            on_timeout(ctx, serv, msg);
            break;

        default:
#ifdef DEBUG_MODE
            printf("[SERVER] received packet [%d->%d] with opcode %d\n",
                    msg.src_id, msg.dst_id, msg.op);
#endif
            break;
    }
}


static void on_commit(ctx_t ctx, server_t *serv, msg_t msg) {
    msg_t recom_msg = (msg_t) {
        .src_id = msg.dst_id,
        .dst_id = msg.src_id,
        .val = msg.val,
        .proposed_n = msg.proposed_n,

        .src = MSG_SRCNODE,
    };
    
    // retransmitted / duplicate msg from leader?
    if (msg.proposed_n > serv->accepted_N) {
        recom_msg.op = MSG_OPACK;
#ifdef DEBUG_MODE
        printf("[NONLEAD SERVER] received COMMIT from nid=%d, proposal val=%d at xid=%d larger than present xid=%d, ACK\n",
        msg.src_id, msg.val, msg.proposed_n, serv->accepted_N);
#endif
        serv->accepted_val = msg.val;
        serv->accepted_N = msg.proposed_n;
        serv->decided_vals[serv->accepted_N - 1] = msg.val;
        serv_send(ctx, recom_msg, 0);

    } else if (msg.proposed_n != serv->accepted_N || 
            msg.val != serv->accepted_val) { 
        recom_msg.op = MSG_OPNAK;
#ifdef DEBUG_MODE
        printf("[NONLEAD SERVER] received COMMIT from nid=%d, proposal val=%d at xid=%d smaller than xid=%d, NAK\n",
        msg.src_id, msg.val, msg.proposed_n, serv->accepted_N);
#endif
    serv_send(ctx, recom_msg, 0);
    }
}

static void on_result(ctx_t ctx, server_t *serv, msg_t msg) {
    if (msg.op == MSG_OPCOMMITED) {
#ifdef DEBUG_MODE
    printf("[NONLEADER SERVER] current xid=%d commited\n", msg.proposed_n);
#endif
    }
    else {
#ifdef DEBUG_MODE
    printf("[NONLEADER SERVER] current xid=%d abort, rolling back\n", msg.proposed_n);
#endif
    serv->proposed_N--;
    serv->accepted_N--;
    }
}

static void on_response(ctx_t ctx, server_t *serv, msg_t msg) {
    if (msg.proposed_n != serv->proposed_N) return; // literally just discard it for now

    if (msg.op == MSG_OPACK) {

        if (serv->is_decided) {
#ifdef DEBUG_MODE
            printf("[LEADER SERVER] received ACK from nid=%d, proposal val=%d at xid=%d, discard\n",
            msg.src_id, msg.val, msg.proposed_n); 
#endif
        }
        else {
            serv->num_accepted++;
#ifdef DEBUG_MODE
            printf("[LEADER SERVER] received ACK from nid=%d, proposal val=%d at xid=%d [%d/%d accepted]\n",
                msg.src_id, msg.val, msg.proposed_n, 
                serv->num_accepted, serv->server_total);
#endif

            if (serv->num_accepted >= serv->server_maj) {
                serv->is_decided = 1;
                
#ifdef DEBUG_MODE
                printf("[LEADER SERVER] reached majority, commited\n");
#endif
            msg_t commited_msg = (msg_t) {
                .src_id = 0,
                .dst_id = 0,

                .val = msg.val,
                .proposed_n = msg.proposed_n,

                .op = MSG_OPCOMMITED,
                .src = MSG_SRCNODE,
            };
            serv_send(ctx, commited_msg, 1); // broadcast commited
            serv->is_decided = 1;
            }
        }
    }
    else
    {
        serv->num_declined++;
#ifdef DEBUG_MODE
        printf("[LEADER SERVER] received NAK from nid=%d, proposal val=%d at xid=%d [%d/%d declined]\n",
            msg.src_id, msg.val, msg.proposed_n, serv->num_declined, serv->server_total);
#endif
        // received a decline majority, move up the proposed id
        if (serv->num_declined >= serv->server_maj) {
#ifdef DEBUG_MODE
        printf("[LEADER SERVER] majority declined, retrying with higher proposed_N\n");
#endif

        msg_t propose_msg = (msg_t) {
        .src_id = 0,  // will be filled upstream.
        .dst_id = 0,  // no node-level abstraction here

        .val = msg.val,
        .proposed_n = ++serv->proposed_N, 

        .op = MSG_OPCOMMIT,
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
    printf("[LEADER SERVER] request commit for val=%d at xid=%d\n",
        msg.val, msg.proposed_n);
#endif
        }
    }
}

static void on_timeout(ctx_t ctx, server_t *serv, msg_t msg) {
    if (msg.proposed_n == serv->proposed_N 
            && msg.val == serv->accepted_val 
            && !serv->is_decided) {
        ++serv->num_retries;
        if (serv->num_retries <= serv->max_retries) {
#ifdef DEBUG_MODE
            printf("[LEADER SERVER] commit request timeout. Retry [%d/%d]\n",
                serv->num_retries, serv->max_retries);
#endif
            msg_t propose_msg = (msg_t) {
            .src_id = 0,  // will be filled upstream.
            .dst_id = 0,  // no node-level abstraction here

            .val = msg.val,
            .proposed_n = serv->proposed_N, 

            .op = MSG_OPCOMMIT,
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
            printf("[LEADER SERVER] request commit for val=%d at xid=%d\n",
                msg.val, msg.proposed_n);
#endif
        } 
        else {
#ifdef DEBUG_MODE
            printf("[LEADER SERVER] commit request timeout with maximal retry. discard.\n");
#endif
            msg_t abort_msg = (msg_t) {
            .src_id = 0,  // will be filled upstream.
            .dst_id = 0,  // no node-level abstraction here

            .val = msg.val,
            .proposed_n = serv->proposed_N, 

            .op = MSG_OPABORT,
            .src = MSG_SRCNODE,
            };

            serv_send(ctx, abort_msg, 1);
            serv->is_decided = 1;
        }     
    }
}
