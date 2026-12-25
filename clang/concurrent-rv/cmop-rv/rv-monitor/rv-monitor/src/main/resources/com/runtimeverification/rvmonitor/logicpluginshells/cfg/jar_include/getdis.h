int BfsFail(std::vector<__RV_stacks*> s,int count){
    if(isreturn){
        return count;
    }
     end = time(NULL);
      if(s.size()>=130||count>=8||difftime(end, start) >= 180){
           isreturn = 1;
           return count+1;
       }
    std::vector<__RV_stacks*> s2;
    for(int t=0;t<s.size();t++) {
        __RV_stacks *stacks1 = clone(s[t]);
        int matched = 0;
        for (int j = stacks1->current_index - 1; j >= 0; j--) {
            __RV_stack *stack = __RV_get(stacks1, j);
            __RV_remove(stacks1, j);
            int s, old, event = 0;
            while (stack != NULL&&!matched) {
                s = __RV_peek(stack);
                if (s >= 0) {
                    for (int i = 0; i < Len; i++) {
                        __RV_stack *tstack = __RV_clone(stack);
                        if (__RV_at[s][event][i][0] == 1) {/* Shift */
                            __RV_push(tstack, __RV_at[s][event][i][1]);
                            __RV_add(stacks1, tstack);
                        } else if (__RV_at[s][event][i][0] == 2) { /* Reduce */
                            __RV_pop_n(tstack, __RV_at[s][event][i][2]);
                            old = __RV_peek(tstack);
                            __RV_push(tstack, __RV_gt[old][__RV_at[s][event][i][1]]);
                            __RV_add_i(stacks1, j, tstack);
                        } else if (__RV_at[s][event][i][0] == 3) {/*Accept*/
                            CleanStacks(stacks1);
                            matched = 1;
                            break;
                        }
                    }
                }
                stack = __RV_get(stacks1, j);
                __RV_remove(stacks1, j);
            }
        }
        CleanStacks(stacks1);
        if (isempty(stacks1)&&!matched) {
            isreturn=1;
            return count;
        }
        for (int z = 1; z <= Cnum; z++) {
            __RV_stacks * stacks2 = clone(s[t]);
            for (int j = stacks2->current_index - 1; j >= 0; j--) {
                __RV_stack *stack = __RV_get(stacks2, j);
                __RV_remove(stacks2, j);
                int s, old, event = z;
                while (stack != NULL) {
                    s = __RV_peek(stack);
                    if (s >= 0) {
                        for (int i = 0; i < Len; i++) {
                            __RV_stack *tstack = __RV_clone(stack);
                            if (__RV_at[s][event][i][0] == 1) {/* Shift */
                                __RV_push(tstack, __RV_at[s][event][i][1]);
                                __RV_add(stacks2, tstack);
                            } else if (__RV_at[s][event][i][0] == 2) { /* Reduce */
                                __RV_pop_n(tstack, __RV_at[s][event][i][2]);
                                old = __RV_peek(tstack);
                                __RV_push(tstack, __RV_gt[old][__RV_at[s][event][i][1]]);
                                __RV_add_i(stacks2, j, tstack);
                            } else if (__RV_at[s][event][i][0] == 3) {/*Accept*/
                                CleanStacks(stacks2);
                            }
                        }
                    }
                    stack = __RV_get(stacks2, j);
                    __RV_remove(stacks2, j);
                }
            }
            CleanStacks(stacks2);
            if (isempty(stacks2)) {
                isreturn = 1;
                return count+1;
            }
            else{
                s2.push_back(clone(stacks2));
            }
        }

    }
    return BfsFail(s2,count+1);


}

int BfsAccept(std::vector<__RV_stacks*> s,int count){
    if(isreturn){
        return count;
    }
    end = time(NULL);
    if(s.size()>=130||count>=8||difftime(end, start) >= 180){
        isreturn = 1;
        return count+1;
    }
    std::vector<__RV_stacks*> s2;
    for(int t=0;t<s.size();t++) {
        __RV_stacks *stacks1 = clone(s[t]);
        int matched = 0;
        for (int j = stacks1->current_index - 1; j >= 0; j--) {
            __RV_stack *stack = __RV_get(stacks1, j);
            __RV_remove(stacks1, j);
            int s, old, event = 0;
            while (stack != NULL&&!matched) {
                s = __RV_peek(stack);
                if (s >= 0) {
                    for (int i = 0; i < Len; i++) {
                        __RV_stack *tstack = __RV_clone(stack);
                        if (__RV_at[s][event][i][0] == 1) {/* Shift */
                            __RV_push(tstack, __RV_at[s][event][i][1]);
                            __RV_add(stacks1, tstack);
                        } else if (__RV_at[s][event][i][0] == 2) { /* Reduce */
                            __RV_pop_n(tstack, __RV_at[s][event][i][2]);
                            old = __RV_peek(tstack);
                            __RV_push(tstack, __RV_gt[old][__RV_at[s][event][i][1]]);
                            __RV_add_i(stacks1, j, tstack);
                        } else if (__RV_at[s][event][i][0] == 3) {/*Accept*/
                            CleanStacks(stacks1);
                            isreturn=1;
                            return count;
                        }
                    }
                }
                stack = __RV_get(stacks1, j);
                __RV_remove(stacks1, j);
            }
        }
        CleanStacks(stacks1);
        for (int z = 1; z <= Cnum; z++) {
            __RV_stacks * stacks2 = clone(s[t]);
            for (int j = stacks2->current_index - 1; j >= 0; j--) {
                __RV_stack *stack = __RV_get(stacks2, j);
                __RV_remove(stacks2, j);
                int s, old, event = z;
                while (stack != NULL) {
                    s = __RV_peek(stack);
                    if (s >= 0) {
                        for (int i = 0; i < Len; i++) {
                            __RV_stack *tstack = __RV_clone(stack);
                            if (__RV_at[s][event][i][0] == 1) {/* Shift */
                                __RV_push(tstack, __RV_at[s][event][i][1]);
                                __RV_add(stacks2, tstack);
                                if(__RV_acc[__RV_at[s][event][i][1]]==1){
                                    isreturn=1;
                                    return count+1;
                                }
                            } else if (__RV_at[s][event][i][0] == 2) { /* Reduce */
                                __RV_pop_n(tstack, __RV_at[s][event][i][2]);
                                old = __RV_peek(tstack);
                                __RV_push(tstack, __RV_gt[old][__RV_at[s][event][i][1]]);
                                __RV_add_i(stacks2, j, tstack);
                            } else if (__RV_at[s][event][i][0] == 3) {/*Accept*/
                                CleanStacks(stacks2);
                            }
                        }
                    }
                    stack = __RV_get(stacks2, j);
                    __RV_remove(stacks2, j);
                }
            }
            CleanStacks(stacks2);
            if (!isempty(stacks2)) {
                s2.push_back(clone(stacks2));
            }
        }

    }
    return BfsAccept(s2,count+1);

}
int getDis(__RV_stacks *stacks,int flag) {
    int count = 0;
    std::vector<__RV_stacks*> s ;
    s.push_back(stacks);
    time_t start = time(NULL);
    time_t end;
    if(!flag){
        return BfsAccept(s,count);
    }
    else{
        return BfsFail(s,count);
    }
}