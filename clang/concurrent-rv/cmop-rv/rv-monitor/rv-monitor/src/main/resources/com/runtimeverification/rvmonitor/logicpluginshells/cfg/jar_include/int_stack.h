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
static __RV_stacks* clone(__RV_stacks *stacks) {
    if (stacks == NULL) {
        return NULL;
    }

    // 分配新的 __RV_stacks
    __RV_stacks *cloned_stacks = (__RV_stacks *) malloc(sizeof(__RV_stacks));
    cloned_stacks->current_index = stacks->current_index;
    cloned_stacks->length = stacks->length;
    cloned_stacks->data = (__RV_stack **) malloc(sizeof(__RV_stack *) * stacks->length);

    // 深度克隆每个 __RV_stack
    for (int i = 0; i < stacks->current_index; ++i) {
        if (stacks->data[i] != NULL) {
            cloned_stacks->data[i] = __RV_clone(stacks->data[i]); // 调用 __RV_clone 克隆每个栈
        } else {
            cloned_stacks->data[i] = NULL;  // 保留空位
        }
    }

    return cloned_stacks;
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
int Equal(__RV_stack* a,__RV_stack* b){
    if(b==NULL){
        return 0;
    }
    if(a->current_index!=b->current_index){
        return 0;
    }
    for(int i=0;i<a->current_index;i++){
        if(a->data[i]!=b->data[i]){
            return 0;
        }
        else
            continue;
    }
    return 1;

}
static void CleanStacks(__RV_stacks *stacks){
 for(int j=0;j<stacks->current_index;j++){
        if(stacks->data[j]==NULL)
            continue;
        for(int i=j+1;i<stacks->current_index;i++){
            if(Equal(stacks->data[j],stacks->data[i])){
                stacks->data[i]=NULL;
            }
        }
    }
    int Nulli=0;
    int j=0;
    for(int i=0;i<=stacks->current_index-1;i++){
        if(stacks->data[i]==NULL){
            Nulli++;
        }
        else{
            stacks->data[j]=stacks->data[i];
            j++;
        }
    }
    stacks->current_index=stacks->current_index-Nulli;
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
int isreturn =0;
