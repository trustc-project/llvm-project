//
// Created by yjq on 24-7-7.
//
#include"__RVC_Stackp_Monitor.h"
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
//__RV_stacks *__RV_stacks_inst = NULL;
static int __RV_gt[12][2] = { { 0, 7,  }, { 0, 8,  }, { 0, 8,  }, { 0, 2,  }, { 0, -1,  }, { 0, -1,  }, { 0, 1,  }, { 0, 11,  }, { 0, 8,  }, { 0, -1,  }, { 0, -1,  }, { 0, 11,  },  };
static int __RV_at[12][3][2][3] = { { { { 1, -1,  },  }, { { 1, 6,  },  }, { { 1, -1,  },  },  }, { { { 1, -1,  },  }, { { 1, 3,  },  }, { { 1, 9,  },  },  }, { { { 1, -1,  },  }, { { 1, 3,  },  }, { { 1, 5,  },  },  }, { { { 1, -1,  },  }, { { 1, 3,  },  }, { { 1, 10,  },  },  }, { { { 2, 1, 2,  },  }, { { 2, 1, 2,  },  }, { { 1, -1,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  },  }, { { { 1, -1,  },  }, { { 1, 3,  },  }, { { 1, 4,  },  },  }, { { { 3,  },  }, { { 1, 6,  },  }, { { 1, -1,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 2,  }, { 1, 3,  },  }, { { 2, 1, 2,  },  },  }, { { { 2, 1, 3,  },  }, { { 2, 1, 3,  },  }, { { 1, -1,  },  },  }, { { { 1, -1,  },  }, { { 2, 1, 2,  },  }, { { 2, 1, 2,  },  },  }, { { { 2, 1, 2,  },  }, { { 2, 1, 2,  }, { 1, 6,  },  }, { { 1, -1,  },  },  },  };
static int __RV_acc[12] = { 0, 0, 0, 0, -1, 0, 0, 1, 0, -1, 0, -1, };
static int __RV_dis[12] = { 1, 2, 2, 4, 3, 1, 3, 1, 1, 1, 1, 1, };
//static int __RV_cat=1; //ACCEPT = 0, UNKNOWN = 1, FAIL = 2
static int __RV_event = -1;
static int Len = 2;

#define AFL_SERVER 19
typedef struct monitor{
    int RVC_state=0;
    std::vector<std::pair<std::string,char*>> Trace;
    bool isComplete=false;
    int __RVC_Stackp_fail=0;
    int __RVC_Stackp_match=0;
    void* key=NULL;
    __RV_stacks *__RV_stacks_inst = NULL;
    int __RV_cat=1;

} __RV_monitor;

int isMatch=0;
int monitorNums=0;
int monitorSteps=0;
bool printFirst=true;
struct key_KeyHash {
    std::size_t operator()(const void* ptr) const {
        return reinterpret_cast<size_t>(ptr);
    }
};
struct key_Equal {
    bool operator()(const void* lhs, const void* rhs) const {
        return lhs==rhs;
    }
};
static std::unordered_map<void*, std::vector<__RV_monitor*>*, key_KeyHash, key_Equal> *key_map;
bool isCombine(void* key, __RV_monitor* pM)
{
    if(pM->key!=key&&pM->key!=NULL&&key!=NULL)
        return false;
    if((pM->key==NULL||key==NULL))
        return false;
    if((key!=NULL&&pM->key!=key))
        return true;
    return false;
}
bool isInclusion(void* key, __RV_monitor* pM)
{
    if(pM->key!=key&&key!=NULL)
        return false;
    return true;
}
bool isUseful(void* key, __RV_monitor* pM, bool inclusion)
{
    if(inclusion)
        return isCombine(key, pM);
    else
        return isInclusion(key, pM);
}
std::vector<__RV_monitor*> results;
void* lastKey=NULL;
void getMonitors(void* key, std::vector<__RV_monitor*>* results, bool inclusion)
{
    if(key_map==NULL)
    {
        key_map=new std::unordered_map<void*, std::vector<__RV_monitor*>*, key_KeyHash, key_Equal> ;
    }
    if(key==lastKey)
        return;
    results->clear();
    if(key!=NULL)
    {
        auto iter=key_map->find(key);
        if(iter!=key_map->end())
        {
            auto key_vec=(*iter).second;
            for(auto monitor:*key_vec)
            {
                if(isUseful(key, monitor, inclusion))
                {
                    results->push_back(monitor);
                }
            }
        }
    }
    lastKey=key;
}
void combineMonitor(__RV_monitor* cloneMonitor,__RV_monitor* targetMonitor)
{
    if(cloneMonitor->key!=NULL)
        targetMonitor->key=cloneMonitor->key;
}
void updateMap(__RV_monitor* pM)
{
    if(pM->key!=NULL)
    {
        auto iter=key_map->find(pM->key);
        if(pM->key==lastKey)
            lastKey=NULL;
        monitorNums++;
        if(iter!=key_map->end())
        {
            iter->second->push_back(pM);
        }
        else
        {
            auto temp=new std::vector<__RV_monitor*>;
            temp->push_back(pM);
            (*key_map)[pM->key]=temp;
        }
    }
}
void try_to_clone(void* key, std::vector<__RV_monitor*>* res)
{
    for(auto monitor:*res)
    {
        if(isCombine(key, monitor))
        {
            auto pM=new __RV_monitor;
            pM->Trace=monitor->Trace;
            pM->RVC_state=monitor->RVC_state;
            pM->key=key;
            pM->__RVC_Stackp_fail=monitor->__RVC_Stackp_fail;
            combineMonitor(monitor,pM);
            if(pM->key!=NULL)
                pM->isComplete=true;
            updateMap(pM);
        }
    }
}
void printOut(__RV_monitor* monitor)
{
    isMatch=1;
    if(printFirst){
        printFirst=false;
        std::cout<<"======================================"<<std::endl;}
    if(monitor->key!=NULL)
        std::cout<<"key address:"<<monitor->key<<std::endl;
    for(auto path:monitor->Trace)
    {
        std::cout<<path.first<<" "<<path.second<<std::endl;
        std::cout<<"|"<<std::endl;
    }
}
void defineNew(void* key)
{
    auto pM=new __RV_monitor;
    pM->RVC_state=0;
    pM->__RV_cat=1;
    pM->key=key;
    pM->__RVC_Stackp_fail=0;
    if(pM->key!=NULL)
        pM->isComplete=true;
    updateMap(pM);
}


void
__RVC_Stackp_reset(__RV_monitor* pM,__RV_stacks *__RV_stacks_inst){
    __RV_clear(__RV_stacks_inst);
    __RV_stack  *stack = __RV_new_RV_stack(10);
    __RV_push(stack, -2);
    __RV_push(stack, 0);
    __RV_add(__RV_stacks_inst, stack);
    if(pM != NULL)
    {
        pM -> RVC_state = 0;
        pM -> Trace.clear();
        pM ->__RV_cat = 1;
    }
}
void
__RV_init(__RV_stacks *__RV_stacks_inst){
    __RV_stack  *stack = __RV_new_RV_stack(10);
    __RV_push(stack, -2);
    __RV_push(stack, 0);
    __RV_add(__RV_stacks_inst, stack);
}

static void Monitor(int event,__RV_monitor* monitor) {
    if (monitor->__RV_cat != 2) {
        int i,j, old, s;
        //event--;
        // __RV_cat = 1;
        /* currently ignoring GLR */
        for(int j = monitor->__RV_stacks_inst->current_index-1;j>=0;j--) {
            __RV_stack *stack = __RV_get(monitor->__RV_stacks_inst, j);
            __RV_remove(monitor->__RV_stacks_inst,j);
            while (stack!=NULL) {
                s = __RV_peek(stack);
                if (s >= 0 ) {
                    /* not in an error state and something to do? */
                    for (int i = 0; i < Len; i++) {
                        __RV_stack *tstack =  __RV_clone(stack);
                        if (__RV_at[s][event][i][0] == 1) {/* Shift */
                            __RV_push(tstack, __RV_at[s][event][i][1]);
                            __RV_add(monitor->__RV_stacks_inst,tstack);
                        } else if (__RV_at[s][event][i][0] == 2) { /* Reduce */
                            __RV_pop_n(tstack, __RV_at[s][event][i][2]);
                            old = __RV_peek(tstack);
                            __RV_push(tstack, __RV_gt[old][__RV_at[s][event][i][1]]);
                            __RV_add_i(monitor->__RV_stacks_inst,j,tstack);
                        } else if (__RV_at[s][event][i][0] == 3) {/*Accept*/
                            monitor->__RV_cat = 0;
                            return;
                        }
                    }
                }
                stack = __RV_get(monitor->__RV_stacks_inst,j);
                __RV_remove(monitor->__RV_stacks_inst,j);
            }
        }
        if(isempty(monitor->__RV_stacks_inst)){
            monitor->__RV_cat=2;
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
__RVC_Stackp_push(void* key,char* loc)
{
    {}
    if(loc==NULL||key==NULL)
    {
        return;
    }
    if(!exitFlag)
    {
        signal(SIGTERM, signal_handler);
        exitFlag=1;
    }
    getMonitors(key,&results,false);
    if(results.empty()){
        defineNew(key);
        getMonitors(key,&results,false);
    }
    if(results.empty()){
        return;
    }
    for(auto monitor:results){
        monitorSteps++;
        if(monitor->__RV_stacks_inst == NULL){
            monitor->__RV_stacks_inst = __RV_new_RV_stacks(5);
            __RV_init(monitor->__RV_stacks_inst);
        }
        int old_state2 = monitor->__RV_cat;
        Monitor(1, monitor);
        std::string eventname="push";
        monitor->Trace.push_back(std::move(std::pair<std::string ,char*>(eventname,loc)));
        monitor->__RVC_Stackp_match = monitor->__RV_cat == 0;
        monitor->__RVC_Stackp_fail = monitor->__RV_cat == 2;
        if(monitor->__RVC_Stackp_fail)
        {
            {
                printf("Stack hava errs at %p!\n",key);
                printOut(monitor);
                __RVC_Stackp_reset(monitor,monitor->__RV_stacks_inst)
                        ;
            }}
    }
}

void
__RVC_Stackp_pop(void* key,char* loc)
{
    {}
    if(loc==NULL||key==NULL)
    {
        return;
    }
    if(!exitFlag)
    {
        signal(SIGTERM, signal_handler);
        exitFlag=1;
    }
    getMonitors(key,&results,false);
    if(results.empty()){
        defineNew(key);
        getMonitors(key,&results,false);
    }
    if(results.empty()){
        return;
    }
    for(auto monitor:results){
        monitorSteps++;
        if(monitor->__RV_stacks_inst == NULL){
            monitor->__RV_stacks_inst = __RV_new_RV_stacks(5);
            __RV_init(monitor->__RV_stacks_inst);
        }
        int old_state2 = monitor->__RV_cat;
        Monitor(2, monitor);
        std::string eventname="pop";
        monitor->Trace.push_back(std::move(std::pair<std::string ,char*>(eventname,loc)));
        monitor->__RVC_Stackp_match = monitor->__RV_cat == 0;
        monitor->__RVC_Stackp_fail = monitor->__RV_cat == 2;
        if(monitor->__RVC_Stackp_fail)
        {
            {
                printf("Stack hava errs at %p!\n",key);
                printOut(monitor);
                __RVC_Stackp_reset(monitor,monitor->__RV_stacks_inst)
                        ;
            }}
    }
}

typedef struct conditionInfo
{
    int blockId=0;
    uint8_t taken=0;
    uint8_t currentMonitors=0;
    uint8_t monitorStates[64]={0};
    uint32_t op=0;
    double difOp=0;
} cdInfo;
static cdInfo infos[1024];
static int currentIndex=0;
static int switchBlockId=0;
static int switchVar=0;
cdInfo *shmaddr;
int * intshmaddr;
int initShmFlag=0;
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
        if(key_map==NULL)
            return;
        for(auto node:*key_map){
            for(auto monitor:*(node.second)){
                __RV_stack *stack = __RV_get(monitor->__RV_stacks_inst, 0);
                int state = __RV_peek(stack);
                infos[currentIndex].monitorStates[infos[currentIndex].currentMonitors]=state;
                infos[currentIndex].currentMonitors=infos[currentIndex].currentMonitors==63?0:infos[currentIndex].currentMonitors+1;
            }}
    }
    currentIndex=currentIndex==1024?0:currentIndex+1;
}void
getRVCConidtionInfo(int blockId,uint8_t taken,uint32_t op,int64_t lop,int64_t rop){
    if(key_map==NULL)
        return;
    infos[currentIndex].blockId=blockId;
    infos[currentIndex].taken=taken;
    infos[currentIndex].op=op;
    infos[currentIndex].difOp=lop-rop;
    for(auto node:*key_map){
        for(auto monitor:*(node.second)){
            __RV_stack *stack = __RV_get(monitor->__RV_stacks_inst, 0);
            int state = __RV_peek(stack);
            infos[currentIndex].monitorStates[infos[currentIndex].currentMonitors]=state;
            infos[currentIndex].currentMonitors=infos[currentIndex].currentMonitors==63?0:infos[currentIndex].currentMonitors+1;
        }}
    currentIndex=currentIndex==1024?0:currentIndex+1;
}
void
RVC_dump(){
    if(key_map==NULL)
        return;
    for (auto it = key_map->begin(); it != key_map->end(); ++it) {
        void* key = it->first;
        getMonitors(key,&results,false);
        if(results.empty()){
            continue;
        }
        for(auto monitor:results){
            monitorSteps++;
            if(monitor->__RV_stacks_inst == NULL){
                monitor->__RV_stacks_inst = __RV_new_RV_stacks(5);
                __RV_init(monitor->__RV_stacks_inst);
            }
            int old_state2 = monitor->__RV_cat;
            Monitor(0, monitor);
            monitor->__RVC_Stackp_match = monitor->__RV_cat == 0;
            monitor->__RVC_Stackp_fail = monitor->__RV_cat == 2;
            if(monitor->__RVC_Stackp_fail|| !monitor->__RVC_Stackp_match)
            {
                {
                    printf("Stack hava errs at %p!\n",key);
                    printOut(monitor);
                    __RVC_Stackp_reset(monitor,monitor->__RV_stacks_inst)
                            ;
                }}
        }
    }
    int temp[5]={0};
    temp[0]=isMatch;
    temp[1]=monitorNums;
    temp[2]=monitorSteps;
    temp[4]=currentIndex;
    if(key_map==NULL)
        return;
    temp[3]=2147483647;
    for (auto node: *key_map) {
        for (auto monitor: *(node.second)) {
            for (int i = monitor->__RV_stacks_inst->current_index - 1; i >= 0; i--) {
                if (monitor->__RV_cat != 1) {
                    temp[3] = 0;
                } else {
                    __RV_stack *stack = __RV_get(monitor->__RV_stacks_inst, 0);
                    int state = __RV_peek(stack);
                    if (state < 0)
                        temp[3] = 0;
                    temp[3] = __RV_dis[state];
                }
            }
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
    }}




int main(){
    char* s1="111";
    char* s2="222";
   __RVC_Stackp_push(s1,"10");
//    __RVC_Stackp_push(s1,"11");
//    __RVC_Stackp_push(s1,"12");
//    __RVC_Stackp_pop(s1,"13");
//    __RVC_Stackp_pop(s1,"14");
  __RVC_Stackp_push(s2,"15");
  //  __RVC_Stackp_pop(s2,"16");
   // __RVC_Stackp_pop(s2,"117");
//    __RVC_Stackp_pop(s1,"16");
    __RVC_Stackp_pop(s1,"17");
   __RVC_Stackp_pop(s1,"18");
     RVC_dump();
}



