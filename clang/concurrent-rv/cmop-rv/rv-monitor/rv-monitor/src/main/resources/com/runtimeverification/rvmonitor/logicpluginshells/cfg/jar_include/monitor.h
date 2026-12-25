static void monitor(int event) {
    if (__RV_cat != 2) {
        int i,j, old, s=-1;
        //event--;
        // __RV_cat = 1;
        /* currently ignoring GLR */
        //CleanStacks(__RV_stacks_inst);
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
        CleanStacks(__RV_stacks_inst);
        if(isempty(__RV_stacks_inst)){
            __RV_cat=2;
            return;
        }
    }
}

static void monitor2(int event,__RV_stacks* __RV_stacks) {
    if (__RV_stacks!=NULL) {
        int i,j, old, s=-1;
        //event--;
        // __RV_cat = 1;
        /* currently ignoring GLR */
        //CleanStacks(__RV_stacks_inst);
        for(int j = __RV_stacks->current_index-1;j>=0;j--) {
            __RV_stack *stack = __RV_get(__RV_stacks, j);
            __RV_remove(__RV_stacks,j);
            while (stack!=NULL) {
                s = __RV_peek(stack);
                if (s >= 0 ) {
                    /* not in an error state and something to do? */
                    for (int i = 0; i < Len; i++) {
                        __RV_stack *tstack =  __RV_clone(stack);
                        if (__RV_at[s][event][i][0] == 1) {/* Shift */
                            __RV_push(tstack, __RV_at[s][event][i][1]);
                            __RV_add(__RV_stacks,tstack);
                        } else if (__RV_at[s][event][i][0] == 2) { /* Reduce */
                            __RV_pop_n(tstack, __RV_at[s][event][i][2]);
                            old = __RV_peek(tstack);
                            __RV_push(tstack, __RV_gt[old][__RV_at[s][event][i][1]]);
                            __RV_add_i(__RV_stacks,j,tstack);
                        } else if (__RV_at[s][event][i][0] == 3) {/*Accept*/
                            //__RV_cat = 0;
                            return;
                        }
                    }
                }
                stack = __RV_get(__RV_stacks,j);
                __RV_remove(__RV_stacks,j);
            }
        }
        CleanStacks(__RV_stacks);
        if(isempty(__RV_stacks)){
           // __RV_cat=2;
            return;
        }
    }
}
