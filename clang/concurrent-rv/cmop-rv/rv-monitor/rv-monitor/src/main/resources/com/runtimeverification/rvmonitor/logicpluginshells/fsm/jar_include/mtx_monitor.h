#include<pthread.h>

std::unordered_map<std::mutex*,unsigned long int > mtxTabel;
#ifdef __cplusplus
rv_mutex::rv_mutex(std::mutex* mtxIn):rv_mtx(mtxIn){
        __RVC_update(mtxIn,1);
}
rv_mutex::~rv_mutex(){
        __RVC_update(rv_mtx,0);
}
#endif
void __RVC_update(std::mutex* mtx,int lock)
{
    if(lock)
        mtxTabel[mtx]=static_cast<unsigned long int>(pthread_self());
    else
        mtxTabel[mtx]=0;
}
bool __RVC_holdLock(std::mutex* mtx)
{
    return mtxTabel[mtx]==static_cast<unsigned long int>(pthread_self());
}
