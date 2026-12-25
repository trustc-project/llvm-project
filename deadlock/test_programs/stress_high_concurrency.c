/*
 * High-concurrency stress test for deadlock detection.
 *
 * Generates a synthetic program with many locks and threads forming
 * multiple potential deadlock cycles. Designed to expose O(V+E) and
 * O(C^2) complexity bottlenecks in cycle detection and refinement.
 *
 * Layout (NUM_PAIRS=24 by default):
 *   - 2*NUM_PAIRS mutexes: m0_0,m0_1, m1_0,m1_1, ... m{N-1}_0,m{N-1}_1
 *   - For each pair i, two threads acquire (m{i}_0 -> m{i}_1) and
 *     (m{i}_1 -> m{i}_0) respectively  -> NUM_PAIRS real 2-cycles.
 *   - A 3-thread ring over extra locks rA,rB,rC forms one 3-cycle.
 *   - Several "gate-locked" pairs share a common protector lock to
 *     exercise gate-lock refinement (should be filtered as false pos).
 *   - Several "orderly" pairs acquire locks in the same order (no cycle).
 *
 * Tune via -DNUM_PAIRS=<n> at compile time.
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef NUM_PAIRS
#define NUM_PAIRS 24
#endif

/* Real 2-cycle locks */
static pthread_mutex_t m[NUM_PAIRS][2];
/* 3-cycle ring locks */
static pthread_mutex_t rA, rB, rC;
/* Gate lock protecting some acquisitions */
static pthread_mutex_t gate;
/* Orderly (no-cycle) locks */
static pthread_mutex_t o[4];

#define INIT(P) pthread_mutex_init(&(P), NULL)

static void init_all(void) {
  for (int i = 0; i < NUM_PAIRS; ++i) { INIT(m[i][0]); INIT(m[i][1]); }
  INIT(rA); INIT(rB); INIT(rC); INIT(gate);
  for (int i = 0; i < 4; ++i) INIT(o[i]);
}

/* Thread A for pair i: m[i][0] -> m[i][1] */
static void *ta(void *arg) {
  long i = (long)arg;
  pthread_mutex_lock(&m[i][0]);
  pthread_mutex_lock(&m[i][1]);
  pthread_mutex_unlock(&m[i][1]);
  pthread_mutex_unlock(&m[i][0]);
  return NULL;
}
/* Thread B for pair i: m[i][1] -> m[i][0]  (deadlock with ta) */
static void *tb(void *arg) {
  long i = (long)arg;
  pthread_mutex_lock(&m[i][1]);
  pthread_mutex_lock(&m[i][0]);
  pthread_mutex_unlock(&m[i][0]);
  pthread_mutex_unlock(&m[i][1]);
  return NULL;
}

/* 3-thread ring: rA->rB, rB->rC, rC->rA */
static void *ring_ab(void *a) {
  (void)a;
  pthread_mutex_lock(&rA); pthread_mutex_lock(&rB);
  pthread_mutex_unlock(&rB); pthread_mutex_unlock(&rA);
  return NULL;
}
static void *ring_bc(void *a) {
  (void)a;
  pthread_mutex_lock(&rB); pthread_mutex_lock(&rC);
  pthread_mutex_unlock(&rC); pthread_mutex_unlock(&rB);
  return NULL;
}
static void *ring_ca(void *a) {
  (void)a;
  pthread_mutex_lock(&rC); pthread_mutex_lock(&rA);
  pthread_mutex_unlock(&rA); pthread_mutex_unlock(&rC);
  return NULL;
}

/* Gate-locked pair: both acquire under common 'gate' lock.
 * Without gate-lock refinement this would be a false positive. */
static void *gpair_a(void *a) {
  (void)a;
  pthread_mutex_lock(&gate);
  pthread_mutex_lock(&o[0]); pthread_mutex_lock(&o[1]);
  pthread_mutex_unlock(&o[1]); pthread_mutex_unlock(&o[0]);
  pthread_mutex_unlock(&gate);
  return NULL;
}
static void *gpair_b(void *a) {
  (void)a;
  pthread_mutex_lock(&gate);
  pthread_mutex_lock(&o[1]); pthread_mutex_lock(&o[0]);
  pthread_mutex_unlock(&o[0]); pthread_mutex_unlock(&o[1]);
  pthread_mutex_unlock(&gate);
  return NULL;
}

/* Orderly pair: same order, no cycle */
static void *ord_a(void *a) {
  (void)a;
  pthread_mutex_lock(&o[2]); pthread_mutex_lock(&o[3]);
  pthread_mutex_unlock(&o[3]); pthread_mutex_unlock(&o[2]);
  return NULL;
}
static void *ord_b(void *a) {
  (void)a;
  pthread_mutex_lock(&o[2]); pthread_mutex_lock(&o[3]);
  pthread_mutex_unlock(&o[3]); pthread_mutex_unlock(&o[2]);
  return NULL;
}

int main(void) {
  init_all();
  pthread_t th[2 * NUM_PAIRS + 8];
  int idx = 0;

  for (long i = 0; i < NUM_PAIRS; ++i) {
    pthread_create(&th[idx++], NULL, ta, (void *)i);
    pthread_create(&th[idx++], NULL, tb, (void *)i);
  }
  pthread_create(&th[idx++], NULL, ring_ab, NULL);
  pthread_create(&th[idx++], NULL, ring_bc, NULL);
  pthread_create(&th[idx++], NULL, ring_ca, NULL);
  pthread_create(&th[idx++], NULL, gpair_a, NULL);
  pthread_create(&th[idx++], NULL, gpair_b, NULL);
  pthread_create(&th[idx++], NULL, ord_a, NULL);
  pthread_create(&th[idx++], NULL, ord_b, NULL);

  for (int i = 0; i < idx; ++i) pthread_join(th[i], NULL);

  for (int i = 0; i < NUM_PAIRS; ++i) {
    pthread_mutex_destroy(&m[i][0]); pthread_mutex_destroy(&m[i][1]);
  }
  pthread_mutex_destroy(&rA); pthread_mutex_destroy(&rB); pthread_mutex_destroy(&rC);
  pthread_mutex_destroy(&gate);
  for (int i = 0; i < 4; ++i) pthread_mutex_destroy(&o[i]);
  printf("stress test done, %d pairs\n", NUM_PAIRS);
  return 0;
}
