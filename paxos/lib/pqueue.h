#ifndef __PQUEUE_H__
#define __PQUEUE_H__

#include <stdint.h>

#define NP_CHECK(ptr)                               \
    {                                               \
        if (NULL == (ptr)) {                        \
            fprintf(stderr,                         \
                    "%s:%d NULL POINTER: %s n",     \
                    __FILE__, __LINE__, #ptr);      \
            exit(-1);                               \
        }                                           \
    }

#define DEBUG(msg) fprintf(stderr, "%s:%d %s", __FILE__, __LINE__, (msg))
typedef int (*pq_cmp_fn)(const void *d1, const void *d2);

typedef struct pq_s {
    uint32_t size, capacity;
    void **data;
    pq_cmp_fn cmp;
} pq_t;


pq_t *pq_new(pq_cmp_fn cmp,
        uint32_t capacity);

void pq_del(pq_t *q);
uint8_t pq_enq(pq_t *q, const void *data);
uint8_t pq_deq(pq_t *q, void **data);
uint32_t pq_size(pq_t *q);

#endif
