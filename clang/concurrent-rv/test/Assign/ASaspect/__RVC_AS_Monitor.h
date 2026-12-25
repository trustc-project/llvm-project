#include <stdio.h>

#include <unistd.h>
#include <pthread.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <stdbool.h>
#ifdef __cplusplus
#include <unordered_map>
#include <cstring>
#include <map>
#include <vector>
#include <iostream>
#include <fstream>
#include <vector>
#include <set>
#include <mutex>
#include <condition_variable>
#include <thread>
#endif
#ifdef __cplusplus
extern "C" {
#endif
void
 RVC_dump();
void
__RVC_AS_Assignx(void* key,char* loc);
void
__RVC_AS_Assigny(void* key,char* loc);
void
__RVC_AS_endProg(char *loc);

#ifdef __cplusplus
}
#endif
