//
// Created by yjq on 24-7-5.
//
#include <stdio.h>

#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <stdbool.h>
#include <stdint.h>
#include <signal.h>
#include <cstring>
#include <iostream>
#include <fstream>
#include <unordered_map>
#include <vector>
#include <iostream>
#include <stdio.h>

#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <stdbool.h>
#include <stdint.h>
#include <signal.h>
#ifdef __cplusplus
#include <cstring>
#include <iostream>
#include <fstream>
#include <unordered_map>
#include <vector>
#endif
#ifdef __cplusplus
extern "C" {
#endif
void
__RVC_lock_lock();
void
__RVC_lock_release();

void
RVC_dump();
void
getRVCConidtionInfo(int blockId,uint8_t taken,uint32_t op,int64_t lop,int64_t rop);
void
getRVCSwitchCondInfo(int blockId,int64_t condVar);
void
getRVCSwitchCaseInfo(int blockId,int64_t caseVar);
#ifdef __cplusplus
}
#endif
#include"__RVC_lock_Monitor.h"
typedef struct stack{
    int current_index;
    int length;
    int *data;
} __RV_stack;

typedef struct stacks{
    int current_index;
    int length;
    __RV_stack **data;
} __RV_stacks;

static void __RV_delete_RV_stack(__RV_stack *stack){
    if(stack == NULL) return;
    free(stack->data);
    free(stack);
}

static void __RV_delete_RV_stacks(__RV_stacks *stacks){
    if(stacks == NULL) return;
    free(stacks->data);
    free(stacks);
}

static void __RV_clear(__RV_stacks *stacks){
    if(stacks == NULL) return;
    int i;
    for(i = 0; i < stacks->current_index; ++i){
        __RV_delete_RV_stack(stacks->data[i]);
    }
    stacks->current_index = 0;
}

static void __RV_delete_all_RV_stacks(__RV_stacks *stacks){
    __RV_clear(stacks);
    if(stacks == NULL) return;
    free(stacks->data);
    free(stacks);
}

static __RV_stack* __RV_new_RV_stack(int size){
    __RV_stack *ret = (__RV_stack *) malloc(sizeof(__RV_stack));
    ret->current_index = 0;
    ret->length = size;
    ret->data = (int *) malloc(sizeof(int) * size);
    return ret;
}
static __RV_stack* __RV_clone(__RV_stack *stack){
    int i;
    __RV_stack *ret = (__RV_stack *) malloc(sizeof(__RV_stack));
    ret->current_index = stack->current_index;
    ret->length = stack->length;
    ret->data = (int *) malloc(sizeof(int) * stack->length);
    for(i = 0; i < stack->length; ++i){
        ret->data[i] = stack->data[i];
    }
    return ret;
}

static __RV_stacks* __RV_new_RV_stacks(int size){
    __RV_stacks *ret = (__RV_stacks *) malloc(sizeof(__RV_stacks));
    ret->current_index = 0;
    ret->length = size;
    ret->data = (__RV_stack **) malloc(sizeof(__RV_stack *) * size);
    return ret;
}

static void __RV_add(__RV_stacks *stacks, __RV_stack *elem){
    if(stacks->current_index >= stacks->length) {
        int i;
        __RV_stack **tmp
                = (__RV_stack **) malloc(sizeof(__RV_stack *) * stacks->length * 2);
        for(i = 0; i < stacks->length; ++i){
            tmp[i] = stacks->data[i];
        }
        stacks->length *= 2;
        free(stacks->data);
        stacks->data = tmp;
    }
    stacks->data[(stacks->current_index)++] = elem;
}

static void __RV_add_i(__RV_stacks *stacks, int i, __RV_stack *elem){
    stacks->data[i] = elem;
}

static __RV_stack *__RV_remove(__RV_stacks *stacks, int i){
    __RV_stack *ret = stacks->data[i];
    stacks->data[i] = NULL;
    return ret;
}

static bool isempty(__RV_stacks *stacks){
    for(int i=0;i<stacks->current_index;i++){
        if(stacks->data[i]!=NULL)
            return false;
    }
    return true;
}

static __RV_stack *__RV_get(__RV_stacks *stacks, int i){
    return stacks->data[i];
}

static int __RV_peek(__RV_stack *stack){
    return stack->data[stack->current_index - 1];
}

static int __RV_pop(__RV_stack *stack){
    return stack->data[--(stack->current_index)];
}

static void __RV_pop_n(__RV_stack *stack, int n){
    stack->current_index -= n;
}

static void __RV_push(__RV_stack *stack, int elem){
    if(stack->current_index >= stack->length) {
        int i;
        int *tmp = (int *) malloc(sizeof(int) * stack->length * 2);
        for(i = 0; i < stack->length; ++i){
            tmp[i] = stack->data[i];
        }
        stack->length *= 2;
        free(stack->data);
        stack->data = tmp;
    }
    stack->data[(stack->current_index)++] = elem;
};
__RV_stacks *__RV_stacks_inst = NULL;
static int __RV_gt[10][2] = { { 0, 4,  }, { 0, -1,  }, { 0, 3,  }, { 0, -1,  }, { 0, -1,  }, { 0, -1,  }, { 0, -1,  }, { 0, -1,  }, { 0, 1,  }, { 0, -1,  },  };
static int __RV_at[10][3][1][3] = { { { { 1, -1,  },  }, { { 1, 8,  },  }, { { 1, -1,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 1, 9,  },  },  }, { { { 1, -1,  },  }, { { 1, 2,  },  }, { { 1, 6,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 1, 7,  },  },  }, { { { 3,  },  }, { { 1, -1,  },  }, { { 1, -1,  },  },  }, { { { 2, 1, 2,  },  }, { { 1, -1,  },  }, { { 1, -1,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 2, 1, 2,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 2, 1, 3,  },  },  }, { { { 1, -1,  },  }, { { 1, 2,  },  }, { { 1, 5,  },  },  }, { { { 2, 1, 3,  },  }, { { 1, -1,  },  }, { { 1, -1,  },  },  },  };
static int __RV_acc[10] = { 0, 0, 0, 0, 1, -1, 0, 0, 0, -1, };
static int __RV_dis[10] = { 3, 2, 20, 2147483647, 0, 1, 20, 2147483647, 2, 1, };
static int __RV_cat=1; //ACCEPT = 0, UNKNOWN = 1, FAIL = 2
static int __RV_event = -1;
static int Len = 1;

#include<stdbool.h>
#include<signal.h>
typedef struct conditionInfo
{
    int blockId=0;
    uint8_t taken=0;
    uint8_t currentMonitors=1;
    uint8_t monitorStates[64]={0};
    uint32_t op=0;
    double difOp=0;
} cdInfo;
int isMatch=0;
int monitorNums=0;
int monitorSteps=0;
bool printFirst=true;
static cdInfo infos[1024];
static int currentIndex=0;
static int switchBlockId=0;
static int switchVar=0;
cdInfo *shmaddr;
int * intshmaddr;
int initShmFlag=0;



int __RVC_lock_match = 0;
int __RVC_lock_fail = 0;

void
__RVC_lock_reset(void){
    __RV_clear(__RV_stacks_inst);
    __RV_stack  *stack = __RV_new_RV_stack(10);
    __RV_push(stack, -2);
    __RV_push(stack, 0);
    __RV_add(__RV_stacks_inst, stack);
}
void
__RV_init(void){
    __RV_stack  *stack = __RV_new_RV_stack(10);
    __RV_push(stack, -2);
    __RV_push(stack, 0);
    __RV_add(__RV_stacks_inst, stack);
}

static void monitor(int event) {
    if (__RV_cat != 2) {
        int i,j, old, s;
        //event--;
        // __RV_cat = 1;
        /* currently ignoring GLR */
        for(int j = __RV_stacks_inst->current_index-1;j>=0;j--) {
            __RV_stack *stack = __RV_get(__RV_stacks_inst, j);
            __RV_remove(__RV_stacks_inst,j);
            while (stack!=NULL) {
                s = __RV_peek(stack);
                if (s >= 0 ) {
                    /* not in an error state and something to do? */
                    for (int i = 0; i < Len; i++) {
                        __RV_stack *tstack =  __RV_clone(stack);
                        if (__RV_at[s][event][i][0] == 1) {/* Shift */
                            __RV_push(tstack, __RV_at[s][event][i][1]);
                            __RV_add(__RV_stacks_inst,tstack);
                        } else if (__RV_at[s][event][i][0] == 2) { /* Reduce */
                            __RV_pop_n(tstack, __RV_at[s][event][i][2]);
                            old = __RV_peek(tstack);
                            __RV_push(tstack, __RV_gt[old][__RV_at[s][event][i][1]]);
                            __RV_add_i(__RV_stacks_inst,j,tstack);
                        } else if (__RV_at[s][event][i][0] == 3) {/*Accept*/
                            __RV_cat = 0;
                            return;
                        }
                    }
                }
                stack = __RV_get(__RV_stacks_inst,j);
                __RV_remove(__RV_stacks_inst,j);
            }
        }
        if(isempty(__RV_stacks_inst)){
            __RV_cat=2;
            return;
        }
    }
}

void signal_handler(int signum) {
    if (signum == SIGTERM) {
        printf("Terminal fault occurred\n");
        RVC_dump();
        exit(signum);
    }
}
int exitFlag=0;
void
__RVC_lock_lock()
{
    {}
    if(__RV_stacks_inst == NULL){
        __RV_stacks_inst = __RV_new_RV_stacks(5);
        __RV_init();
    }
    monitorSteps++;
    if(!exitFlag)
    {
        signal(SIGTERM, signal_handler);
        exitFlag=1;
    }
    monitor(1);
    __RVC_lock_match = __RV_cat == 0;
    __RVC_lock_fail = __RV_cat == 2;
    if(__RVC_lock_match)
    {
        {
            printf("lock not release\n");
        }
        isMatch=1;

    }
}

void
__RVC_lock_release()
{
    {}
    if(__RV_stacks_inst == NULL){
        __RV_stacks_inst = __RV_new_RV_stacks(5);
        __RV_init();
    }
    monitorSteps++;
    if(!exitFlag)
    {
        signal(SIGTERM, signal_handler);
        exitFlag=1;
    }
    monitor(2);
    __RVC_lock_match = __RV_cat == 0;
    __RVC_lock_fail = __RV_cat == 2;
    if(__RVC_lock_match)
    {
        {
            printf("lock not release\n");
        }
        isMatch=1;

    }
}

void getRVCSwitchCondInfo(int blockId,int64_t condVar)
{
    switchBlockId=blockId;
    switchVar=condVar;
}
void getRVCSwitchCaseInfo(int blockId,int64_t caseVar)
{
    if(blockId==switchBlockId)
    {
        infos[currentIndex].blockId=blockId;
        infos[currentIndex].taken=0;
        infos[currentIndex].op=0;
        infos[currentIndex].difOp=switchVar-caseVar;
        if(infos[currentIndex].difOp==0)
            infos[currentIndex].taken=1;
    }
    __RV_stack *stack = __RV_get(__RV_stacks_inst, 0);
    int state = __RV_peek(stack);
    infos[currentIndex].monitorStates[0]=state;
    currentIndex=currentIndex==1024?0:currentIndex+1;
}
void
getRVCConidtionInfo(int blockId,uint8_t taken,uint32_t op,int64_t lop,int64_t rop){
    infos[currentIndex].blockId=blockId;
    infos[currentIndex].taken=taken;
    infos[currentIndex].op=op;
    infos[currentIndex].difOp=lop-rop;
    __RV_stack *stack = __RV_get(__RV_stacks_inst, 0);
    int state = __RV_peek(stack);
    infos[currentIndex].monitorStates[0]= state;
    currentIndex=currentIndex==1024?0:currentIndex+1;
}
void
RVC_dump(){
    if(__RV_stacks_inst == NULL){
        __RV_stacks_inst = __RV_new_RV_stacks(5);
        __RV_init();
    }
    monitor(0);
    __RVC_lock_match = __RV_cat == 0;
    __RVC_lock_fail = __RV_cat == 2;
    if(__RVC_lock_match)
    {
        {
            printf("lock not release\n");
        }
        isMatch=1;

    }
    int temp[5]={0};
    temp[0]=isMatch;
    temp[1]=1;
    temp[2]=monitorSteps;
    temp[4]=currentIndex;
    temp[3]=2147483647;
    if(__RV_cat!=1){
        temp[3] = 0;
    }
    else {
        for (int i = __RV_stacks_inst->current_index - 1; i >= 0; i--) {
            __RV_stack *stack = __RV_get(__RV_stacks_inst, i);
            int state = __RV_peek(stack);
            if (state < 0)
                continue;
            temp[3] = __RV_dis[state];
        }
    }
    int shmid;
    key_t key;
    cdInfo *shmaddr;
    key = ftok(".", 'V');
    shmid = shmget(key, sizeof(cdInfo)*1024+sizeof(int)*5, 0666);
    if (shmid == -1) {
        return;
    }
    shmaddr =(cdInfo *)(&((int *)shmat(shmid, NULL, 0))[5]);
    if (shmaddr == (cdInfo *)-1) {
        perror("shmat");
        exit(1);
    }

    memcpy(shmaddr,infos , sizeof(cdInfo)*1024);
    int * intshmaddr = (int *)shmat(shmid, NULL, 0);
    memcpy(intshmaddr,temp , sizeof(int)*5);
    if (shmdt(shmaddr) == -1) {
        perror("shmdt");
        exit(1);
    }
}








//static int __RV_at[10][3][1][3]
using namespace std;
int main(){
    for(int i=0;i<10;i++){
        cout<<i<<" : ";
        for(int i2=0;i2<3;i2++){
            cout<<" [";
            for(int j=0;j<1;j++){
                cout<<" (";
                for(int p=0;p<3;p++){
                    cout<<__RV_at[i][i2][j][p]<<",";
                }
                cout<<") ";
            }
            cout<<"] ";
        }
        cout<<endl;
    }
    __RVC_lock_lock();
    __RVC_lock_lock();
   // __RVC_lock_lock();
  //  __RVC_lock_lock();
   // __RVC_lock_release();
    __RVC_lock_release();
    __RVC_lock_release();
    __RVC_lock_release();
    RVC_dump();
    int x1=-1,x2=0,x3=1;
    if(x1){
        cout<<"-1"<<endl;
    }
    if(x2){
        cout<<"0"<<endl;
    }
    if(x3){
        cout<<"1"<<endl;
    }
}

