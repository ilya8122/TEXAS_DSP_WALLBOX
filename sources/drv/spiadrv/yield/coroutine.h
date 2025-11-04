/*
 * coroutine.h
 *
 *  Created on: 30 apr 2021
 *      Author: giulio.marescotti
 */

#ifndef SOURCES_DRV_SPIADRV_COROUTINE_H_
#define SOURCES_DRV_SPIADRV_COROUTINE_H_

#include <setjmp.h>
#include <stdbool.h>


//
// Yield COROUTINES
//
struct _yield_state {
    jmp_buf buf;
    bool yielded;
};
#if 0
#define yieldable  static struct _yield_state _state={{0}, false}; \
                   if (_state.yielded) longjmp(_state.buf, 1); else {}


//#define yield(x)  if (setjmp(_state.buf)) { _state.yielded = false;          }\
//                  else                    { _state.yielded = true;  return x }

#define yield()  if (setjmp(_state.buf)) { _state.yielded = false;          }\
                  else                    { _state.yielded = true;  return true; }
#else
#define yieldable


static inline void yield() {
    extern volatile uint32_t task_counter;
    static uint32_t static_task_counter=0;
    if (static_task_counter == 0) static_task_counter = task_counter;
    while (task_counter==static_task_counter);
}
#endif
/**
 * example:
 *
 * int func(int a, int b)
 * {
 *     yieldable;
 *
 *     if (a > b)
 *         yield(0);
 *
 *     return a + b;
 * }
 *
 */



#endif /* SOURCES_DRV_SPIADRV_COROUTINE_H_ */
