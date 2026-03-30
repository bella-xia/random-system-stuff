#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "pqueue.h"

#define LCHILD(x) (2 * (x) + 1)   // lhs child
#define RCHILD(x) (2 * (x) + 2)
#define PARENT(x) (((x) - 1) / 2)

static void pq_heapify(pq_t *q, uint32_t idx);

static void pq_swap(pq_t *q, uint32_t idx1, uint32_t idx2) {
    NP_CHECK(q);

    if (idx1 >= q->size || idx2 >= q->size) {
        DEBUG("[ERROR] swap idx overflows\n");
        return;
    }

    void *tmp = q->data[idx1];
    q->data[idx1] = q->data[idx2];
    q->data[idx2] = tmp;
}

// used as constructor for pq_t
pq_t *pq_new(pq_cmp_fn cmp,
        uint32_t capacity) {
    pq_t *q = NULL;
    NP_CHECK(cmp);

    q = malloc(sizeof(pq_t));
    NP_CHECK(q);

    q->cmp = cmp;
    q->data = malloc(capacity * sizeof(void *));
    NP_CHECK(q->data);

    q->size = 0, q->capacity = capacity;
    return q;
}

uint32_t pq_size(pq_t *q) {
    return q->size;
}

// used as destructor for pq_t
void pq_del(pq_t *q) {
    if (q == NULL) return;

    free(q->data);
    free(q);
}

uint8_t pq_enq(pq_t *q, const void *data) {
    NP_CHECK(q);
    NP_CHECK(data);

    if (q->size >= q->capacity) {
        DEBUG("[WARN] priority queue is full\n");
        return 0;
    }
    
    uint32_t idx = q->size;
    q->data[idx] = (void *)data;
    q->size++;

    // bubble up
    while (idx > 0) {
        uint32_t p = PARENT(idx);
        if (q->cmp(q->data[idx], q->data[p]) <= 0)
            break;
    
        pq_swap(q, idx, p);
        idx = p;
    }
    return 1;
}

uint8_t pq_deq(pq_t *q, void **data) {
    NP_CHECK(q);
    

    if (q->size == 0) {
        // DEBUG("[WARN] priority queue underflows\n");
        *data = NULL;
        return 0;
    }

    if (data == NULL) {
        DEBUG("[ERROR] provided pointer not valid for holding dequeued data\n");
        return 0;
    }
    
    *data = q->data[0];

    q->data[0] = q->data[q->size - 1];
    q->size--;
    pq_heapify(q, 0);

    return 1;
}

void pq_heapify(pq_t *q, uint32_t idx) {
    NP_CHECK(q);
    
    uint32_t l, r, largest;
    while (1) {
        l = LCHILD(idx), r = RCHILD(idx), largest = idx;

        if (l < q->size 
                && q->cmp(q->data[l], q->data[largest]) > 0) {
            largest = l;
        }

        if (r < q->size && 
                q->cmp(q->data[r], q->data[largest]) > 0) {
            largest = r;
        }

        if (largest == idx) 
            break;
    
        pq_swap(q, idx, largest);
        idx = largest;
    }
}
