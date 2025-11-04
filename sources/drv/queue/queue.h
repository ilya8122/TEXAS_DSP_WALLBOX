/*
 * queue.h
 *
 *  Created on: 08 set 2021
 *      Author: giulio.marescotti
 *
 * A simple fifo queue (or ring buffer) in c.
 * This implementation \should be\ "thread safe" for single producer/consumer with atomic writes of size_t.
 * This is because the head and tail "pointers" are only written by the producer and consumer respectively.
 * Demonstrated with void pointers and no memory management.
 * Note that empty is head==tail, thus only QUEUE_SIZE-1 entries may be used.
 *
 */

#pragma once

#include <stdlib.h>
#include <assert.h>

#ifndef QUEUE_DATA_TYPE
#define QUEUE_DATA_TYPE void*
#endif

typedef struct {
    size_t head;
    size_t tail;
    size_t size;
    QUEUE_DATA_TYPE *data;
} queue_t;

//void* queue_read(queue_t *queue);
//int queue_write(queue_t *queue, QUEUE_DATA_TYPE handle);

static inline QUEUE_DATA_TYPE queue_read(queue_t *queue) {
    if (queue->tail == queue->head) {
        return NULL;
    }
    QUEUE_DATA_TYPE handle = queue->data[queue->tail];
    queue->data[queue->tail] = NULL;
    queue->tail = (queue->tail + 1) % queue->size;
    return handle;
}

static inline int queue_write(queue_t *queue, QUEUE_DATA_TYPE handle) {
    if (((queue->head + 1) % queue->size) == queue->tail) {
        return -1;
    }
    queue->data[queue->head] = handle;
    queue->head = (queue->head + 1) % queue->size;
    return 0;
}

static inline bool queue_empty(queue_t *queue) {
    return queue->tail == queue->head;
}

static inline bool queue_full(queue_t *queue) {
    return ((queue->head + 1) % queue->size) == queue->tail;
}

static inline int queue_write_multi(queue_t *queue, QUEUE_DATA_TYPE *handles, int length) {
    int ret = 0;
#ifndef WITHOUT_MUTEX
    DINT;
#endif

    for (; length>0; length--) {
        queue->data[queue->head] = *handles++;
        queue->head = (queue->head + 1) % queue->size;
        if (queue_full(queue)) {
            ret = -1;
            break;
        }
    }

#ifndef WITHOUT_MUTEX
//    mutex = false;
    EINT;
#endif
    return ret;
}
