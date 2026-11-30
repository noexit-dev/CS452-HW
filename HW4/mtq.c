#include <pthread.h>

#include "deq.h"
#include "mtq.h"

static pthread_mutex_t lock;
static pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;

Mtq mtq_new(){
    pthread_mutex_init(&lock,0);
    
    Deq mtq;

    pthread_mutex_lock(&lock);
    mtq = deq_new();
    pthread_mutex_unlock(&lock);

    return (Mtq)mtq;
}

/**
 * @brief Returns length of MT-safe deq
 * 
 * @param q - MT-safe deq
 * @return int - length of MT-safe deq
 */
int mtq_len(Mtq q){
    return deq_len((Deq)q);
}

void mtq_del(Mtq q, DeqMapF f){
    pthread_mutex_lock(&lock);
    deq_del((Deq)q,f);
    pthread_mutex_unlock(&lock);
}

/**
 * @brief 
 * 
 * @param q 
 * @param d 
 */
void mtq_head_put(Mtq q, Data d) {        
    pthread_mutex_lock(&lock);
    deq_head_put((Deq)q, d);
    pthread_cond_signal(&not_empty);
    pthread_mutex_unlock(&lock);
}

Data mtq_head_get(Mtq q){
    Data data;
    pthread_mutex_lock(&lock);
    // Producers may still be creating moles when consumers arrive.
    while (deq_len((Deq)q) == 0)
        pthread_cond_wait(&not_empty, &lock);
    data = deq_head_get((Deq)q);
    pthread_mutex_unlock(&lock);
    return data;
}


Data mtq_head_ith(Mtq q, int i){
    Data data;
    pthread_mutex_lock(&lock);
    data = deq_head_ith((Deq)q, i);
    pthread_mutex_unlock(&lock);
    return data;
}

Data mtq_head_rem(Mtq q, Data d){
    Data data;
    pthread_mutex_lock(&lock);
    data = deq_head_rem((Deq)q, d);
    pthread_mutex_unlock(&lock);
    return data;
}

void mtq_tail_put(Mtq q, Data d){
    pthread_mutex_lock(&lock);
    deq_tail_put((Deq)q, d);
    pthread_cond_signal(&not_empty);
    pthread_mutex_unlock(&lock);
}

Data mtq_tail_get(Mtq q){
    Data data;
    pthread_mutex_lock(&lock);
    while (deq_len((Deq)q) == 0)
        pthread_cond_wait(&not_empty, &lock);
    data = deq_tail_get((Deq)q);
    pthread_mutex_unlock(&lock); 
    return data;
}

Data mtq_tail_ith(Mtq q, int i){ 
    Data data;
    pthread_mutex_lock(&lock);
    data = deq_tail_ith((Deq)q, i);
    pthread_mutex_unlock(&lock);
    return data;
}

Data mtq_tail_rem(Mtq q, Data d){ 
    Data data;
    pthread_mutex_lock(&lock);
    data = deq_tail_rem((Deq)q, d);
    pthread_mutex_unlock(&lock);
    return data;
}


