#ifndef __SERV_IMPLS_H__
#define __SERV_IMPLS_H__

#include "server.h"

void naive_maj_on_client(ctx_t ctx, msg_t msg);
void naive_maj_on_node(ctx_t ctx, msg_t msg);

void leader_1pc_on_client(ctx_t ctx, msg_t msg);
void nonleader_1pc_on_client(ctx_t ctx, msg_t msg);
void combined_1pc_on_node(ctx_t ctx, msg_t msg);

void twopc_on_client(ctx_t ctx, msg_t msg);
void twopc_on_node(ctx_t ctx, msg_t msg);

void paxos_on_client(ctx_t ctx, msg_t msg);
void paxos_on_node(ctx_t ctx, msg_t msg);

#endif
