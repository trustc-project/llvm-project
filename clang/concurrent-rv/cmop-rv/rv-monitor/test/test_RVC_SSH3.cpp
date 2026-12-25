//
// Created by yjq on 24-7-4.
//
#include"__RVC_SSH3_Monitor.h"

#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <stdbool.h>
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
__RVC_SSH3_reset(void);
void
__RVC_SSH3_Slen_A(char* loc);
void
__RVC_SSH3_Slen_U(char* loc);
void
__RVC_SSH3_Sig_A(char* loc);
void
__RVC_SSH3_Sig_U(char* loc);

#ifdef __cplusplus
}
#endif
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
static int __RV_gt[39][3] = { { 0, 37, -1,  }, { 0, -1, -1,  }, { 0, -1, -1,  }, { 0, 35, -1,  }, { 0, 15, -1,  }, { 0, 18, -1,  }, { 0, 25, -1,  }, { 0, 15, -1,  }, { 0, 22, -1,  }, { 0, 22, -1,  }, { 0, 23, -1,  }, { 0, -1, -1,  }, { 0, 32, -1,  }, { 0, -1, -1,  }, { 0, -1, -1,  }, { 0, -1, -1,  }, { 0, 26, 2,  }, { 0, 13, -1,  }, { 0, -1, -1,  }, { 0, 22, -1,  }, { 0, -1, -1,  }, { 0, -1, -1,  }, { 0, -1, -1,  }, { 0, -1, -1,  }, { 0, 30, -1,  }, { 0, -1, -1,  }, { 0, -1, -1,  }, { 0, -1, -1,  }, { 0, -1, -1,  }, { 0, 32, -1,  }, { 0, -1, -1,  }, { 0, 22, -1,  }, { 0, -1, -1,  }, { 0, -1, -1,  }, { 0, 27, -1,  }, { 0, -1, -1,  }, { 0, 20, -1,  }, { 0, -1, -1,  }, { 0, 15, -1,  },  };
static int __RV_at[39][5][3][3] = { { { { 1, -1,  },  }, { { 2, 1, 2,  }, { 1, 38,  },  }, { { 2, 1, 2,  }, { 1, 29,  },  }, { { 2, 1, 2,  }, { 1, 36,  },  }, { { 2, 1, 2,  }, { 1, 24,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  },  }, { { { 3,  },  }, { { 1, -1,  },  }, { { 1, -1,  },  }, { { 1, -1,  },  }, { { 1, -1,  },  },  }, { { { 1, -1,  },  }, { { 1, 10,  },  }, { { 2, 1, 1,  }, { 1, 3,  },  }, { { 2, 1, 1,  }, { 1, 9,  },  }, { { 1, 17,  }, { 2, 1, 1,  },  },  }, { { { 1, -1,  },  }, { { 1, 10,  },  }, { { 1, 3,  }, { 2, 1, 2,  },  }, { { 2, 1, 2,  }, { 1, 8,  },  }, { { 1, 17,  }, { 2, 1, 2,  },  },  }, { { { 1, -1,  },  }, { { 1, 10,  },  }, { { 1, 3,  }, { 2, 1, 2,  },  }, { { 2, 1, 2,  }, { 1, 9,  },  }, { { 1, 17,  }, { 2, 1, 2,  },  },  }, { { { 1, -1,  },  }, { { 1, 10,  },  }, { { 1, 3,  }, { 2, 1, 2,  },  }, { { 2, 1, 2,  }, { 1, 9,  },  }, { { 1, 17,  }, { 2, 1, 2,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 2,  }, { 1, 10,  },  }, { { 1, 3,  }, { 2, 1, 2,  },  }, { { 2, 1, 2,  }, { 1, 8,  },  }, { { 1, 17,  }, { 2, 1, 2,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 2,  }, { 1, 4,  },  }, { { 2, 1, 1,  }, { 2, 1, 2,  }, { 1, 29,  },  }, { { 2, 1, 1,  }, { 2, 1, 2,  }, { 1, 36,  },  }, { { 2, 1, 1,  }, { 2, 1, 2,  }, { 1, 24,  },  },  }, { { { 1, -1,  },  }, { { 1, 4,  },  }, { { 2, 1, 1,  }, { 1, 29,  },  }, { { 2, 1, 1,  }, { 1, 36,  },  }, { { 2, 1, 1,  }, { 1, 24,  },  },  }, { { { 1, -1,  },  }, { { 1, 10,  },  }, { { 1, 3,  },  }, { { 1, 19,  },  }, { { 1, 17,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 1, 14,  },  }, { { 1, -1,  },  }, { { 1, -1,  },  },  }, { { { 2, 2, 2,  },  }, { { 2, 1, 1,  }, { 1, 38,  },  }, { { 2, 1, 1,  }, { 1, 29,  },  }, { { 2, 1, 1,  }, { 1, 36,  },  }, { { 2, 1, 1,  }, { 1, 24,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 2, 1, 2,  }, { 1, 5,  },  }, { { 2, 1, 2,  },  }, { { 2, 1, 2,  }, { 1, 6,  },  },  }, { { { 2, 2, 3,  },  }, { { 1, -1,  },  }, { { 1, -1,  },  }, { { 1, -1,  },  }, { { 1, -1,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 1, 5,  },  }, { { 1, 1,  },  }, { { 1, 6,  },  },  }, { { { 1, -1,  },  }, { { 1, 10,  },  }, { { 1, 3,  },  }, { { 1, 31,  },  }, { { 1, 17,  },  },  }, { { { 1, -1,  },  }, { { 1, 10,  },  }, { { 2, 1, 1,  }, { 1, 3,  },  }, { { 2, 1, 1,  }, { 1, 9,  },  }, { { 1, 17,  }, { 2, 1, 1,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 2, 1, 3,  }, { 1, 5,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  }, { 1, 6,  },  },  }, { { { 1, -1,  },  }, { { 1, 4,  },  }, { { 2, 1, 1,  }, { 2, 1, 2,  }, { 1, 29,  },  }, { { 2, 1, 1,  }, { 2, 1, 2,  }, { 1, 36,  },  }, { { 2, 1, 1,  }, { 2, 1, 2,  }, { 1, 24,  },  },  }, { { { 1, -1,  },  }, { { 1, 33,  }, { 2, 1, 2,  },  }, { { 1, 0,  }, { 2, 1, 2,  },  }, { { 2, 1, 2,  },  }, { { 1, 34,  }, { 2, 1, 2,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  },  }, { { { 1, -1,  },  }, { { 1, 21,  },  }, { { 1, 0,  }, { 2, 1, 2,  },  }, { { 2, 1, 2,  },  }, { { 1, 34,  }, { 2, 1, 2,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 1, 5,  },  }, { { 1, 28,  },  }, { { 1, 6,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 1,  }, { 1, 38,  },  }, { { 2, 1, 1,  }, { 1, 29,  },  }, { { 2, 1, 1,  }, { 1, 36,  },  }, { { 2, 1, 1,  }, { 1, 24,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 2, 1, 3,  }, { 1, 5,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  }, { 1, 6,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 1, 5,  },  }, { { 1, 11,  },  }, { { 1, 6,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 3,  },  }, { { 1, 0,  }, { 2, 1, 3,  },  }, { { 2, 1, 3,  },  }, { { 1, 34,  }, { 2, 1, 3,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 1,  }, { 1, 38,  },  }, { { 2, 1, 1,  }, { 1, 29,  },  }, { { 2, 1, 1,  }, { 1, 36,  },  }, { { 2, 1, 1,  }, { 1, 24,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 2,  },  }, { { 1, 0,  }, { 2, 1, 2,  },  }, { { 2, 1, 2,  },  }, { { 1, 34,  }, { 2, 1, 2,  },  },  }, { { { 1, -1,  },  }, { { 1, 4,  },  }, { { 2, 1, 1,  }, { 1, 12,  },  }, { { 2, 1, 1,  }, { 1, 36,  },  }, { { 2, 1, 1,  }, { 1, 24,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 2,  },  }, { { 1, 0,  }, { 2, 1, 2,  },  }, { { 2, 1, 2,  },  }, { { 1, 34,  }, { 2, 1, 2,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 2,  }, { 1, 38,  },  }, { { 2, 1, 2,  }, { 1, 29,  },  }, { { 2, 1, 2,  }, { 1, 36,  },  }, { { 2, 1, 2,  }, { 1, 24,  },  },  }, { { { 1, -1,  },  }, { { 1, -1,  },  }, { { 2, 1, 2,  }, { 1, 5,  },  }, { { 2, 1, 2,  },  }, { { 2, 1, 2,  }, { 1, 6,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 1,  }, { 1, 7,  },  }, { { 2, 1, 1,  }, { 1, 29,  },  }, { { 2, 1, 1,  }, { 1, 36,  },  }, { { 2, 1, 1,  }, { 1, 24,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 3,  },  }, { { 1, 0,  }, { 2, 1, 3,  },  }, { { 2, 1, 3,  },  }, { { 1, 34,  }, { 2, 1, 3,  },  },  }, { { { 1, -1,  },  }, { { 1, 10,  },  }, { { 1, 3,  },  }, { { 1, 8,  },  }, { { 1, 17,  },  },  },  };
static int __RV_acc[39] = { 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, };
static int __RV_dis[39] = { 78, 78, 0, 78, 78, 78, 78, 79, 78, 78, 78, 3, 1, 79, 1, 78, 3, 78, 79, 78, 79, 78, 78, 79, 78, 79, 3, 79, 2147483647, 78, 79, 2, 79, 2147483647, 78, 79, 78, 78, 78, };
static int __RV_cat=1; //ACCEPT = 0, UNKNOWN = 1, FAIL = 2
static int __RV_event = -1;
static int Len = 3;

#include<stdbool.h>



int __RVC_SSH3_match = 0;
int __RVC_SSH3_fail = 0;

void
__RVC_SSH3_reset(void){
    __RV_clear(__RV_stacks_inst);
    __RV_stack  *stack = __RV_new_RV_stack(10);
    __RV_push(stack, -2);
    __RV_push(stack, 16);
    __RV_add(__RV_stacks_inst, stack);
}
void
__RV_init(void){
    __RV_stack  *stack = __RV_new_RV_stack(10);
    __RV_push(stack, -2);
    __RV_push(stack, 16);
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

void
RVC_dump(){
    if(__RV_stacks_inst == NULL){
        __RV_stacks_inst = __RV_new_RV_stacks(5);
        __RV_init();
    }
    monitor(0);
    __RVC_SSH3_match = __RV_cat == 0;
    __RVC_SSH3_fail = __RV_cat == 2;
    if(__RVC_SSH3_match)
    {
        {
            std::cout<<"error occurs!"<<std::endl;

        }
    }
}

void
__RVC_SSH3_Slen_A()
{
    {}
    if(__RV_stacks_inst == NULL){
        __RV_stacks_inst = __RV_new_RV_stacks(5);
        __RV_init();
    }
    monitor(1);
    __RVC_SSH3_match = __RV_cat == 0;
    __RVC_SSH3_fail = __RV_cat == 2;
    if(__RVC_SSH3_match)
    {
        {
            std::cout<<"error occurs!"<<std::endl;

        }
    }
}

void
__RVC_SSH3_Slen_U()
{
    {}
    if(__RV_stacks_inst == NULL){
        __RV_stacks_inst = __RV_new_RV_stacks(5);
        __RV_init();
    }
    monitor(2);
    __RVC_SSH3_match = __RV_cat == 0;
    __RVC_SSH3_fail = __RV_cat == 2;
    if(__RVC_SSH3_match)
    {
        {
            std::cout<<"error occurs!"<<std::endl;

        }
    }
}

void
__RVC_SSH3_Sig_A()
{
    {}
    if(__RV_stacks_inst == NULL){
        __RV_stacks_inst = __RV_new_RV_stacks(5);
        __RV_init();
    }
    monitor(3);
    __RVC_SSH3_match = __RV_cat == 0;
    __RVC_SSH3_fail = __RV_cat == 2;
    if(__RVC_SSH3_match)
    {
        {
            std::cout<<"error occurs!"<<std::endl;

        }
    }
}

void
__RVC_SSH3_Sig_U()
{
    {}
    if(__RV_stacks_inst == NULL){
        __RV_stacks_inst = __RV_new_RV_stacks(5);
        __RV_init();
    }
    monitor(4);
    __RVC_SSH3_match = __RV_cat == 0;
    __RVC_SSH3_fail = __RV_cat == 2;
    if(__RVC_SSH3_match)
    {
        {
            std::cout<<"error occurs!"<<std::endl;

        }
    }
}




//static int __RV_at[39][5][3][3]
using namespace std;
int main(){
 /*   for(int i=0;i<39;i++){
        cout<<i<<" : ";
        for(int i2=0;i2<5;i2++){
            cout<<" [";
            for(int j=0;j<3;j++){
                cout<<" (";
                for(int p=0;p<3;p++){
                    cout<<__RV_at[i][i2][j][p]<<",";
                }
                cout<<") ";
            }
            cout<<"] ";
        }
        cout<<endl;
    }*/
    __RVC_SSH3_Slen_A();
    __RVC_SSH3_Slen_A();
    __RVC_SSH3_Sig_A();
    //__RVC_SSH3_Sig_A();
    __RVC_SSH3_Sig_U();
    __RVC_SSH3_Sig_A();
    __RVC_SSH3_Slen_U();
    RVC_dump();
}


