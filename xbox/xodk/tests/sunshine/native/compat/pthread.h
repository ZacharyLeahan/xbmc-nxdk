#pragma once
#include <threads.h>
#include <stdlib.h>
typedef mtx_t pthread_mutex_t;
typedef cnd_t pthread_cond_t;
typedef thrd_t pthread_t;
typedef int pthread_attr_t;
#define pthread_mutex_init(m,a) mtx_init(m,mtx_plain)
#define pthread_mutex_lock mtx_lock
#define pthread_mutex_trylock mtx_trylock
#define pthread_mutex_unlock mtx_unlock
#define pthread_mutex_destroy mtx_destroy
#define pthread_cond_init(c,a) cnd_init(c)
#define pthread_cond_signal cnd_signal
#define pthread_cond_broadcast cnd_broadcast
#define pthread_cond_wait cnd_wait
#define pthread_cond_destroy cnd_destroy
#define pthread_attr_init(a) (*(a)=0)
#define pthread_attr_setstacksize(a,s) ((void)0)
#define pthread_attr_destroy(a) ((void)0)
#define pthread_detach thrd_detach
#define pthread_join thrd_join
typedef struct { void *(*start)(void*); void *context; } OmegaThread;
static int omega_entry(void *arg){
    OmegaThread job=*(OmegaThread*)arg;
    free(arg);
    job.start(job.context);
    return 0;
}
static int pthread_create(thrd_t *id,const int *a,void *(*f)(void*),void *ctx){
    OmegaThread *t=malloc(sizeof(*t));
    if (!t) return thrd_nomem;
    *t=(OmegaThread){f,ctx};
    int rc=thrd_create(id,omega_entry,t);
    if (rc) free(t);
    return rc;
}
