#pragma once
/* A thread with a stack of its own size: the console's default thread stack is only 64 KB (strongt1me's finding),
 * too little for the bigger jobs. HH_STACK_BIG (4 MB) for the big jobs, HH_STACK_MID (512 KB) for the small ones. */
#include <pthread.h>
#include <stddef.h>

#define HH_STACK_BIG (4u * 1024 * 1024)
#define HH_STACK_MID (512u * 1024)

static inline int hh_thread(pthread_t *th, void *(*fn)(void *), void *arg, size_t stack) {
  pthread_attr_t at;
  pthread_attr_init(&at);
  pthread_attr_setstacksize(&at, stack);
  int rc = pthread_create(th, &at, fn, arg);
  pthread_attr_destroy(&at);
  return rc;
}
