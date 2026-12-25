static void Monitor(int event,__RV_monitor* monitor) {
    if (monitor->__RV_cat != 2) {
        int i,j, old, s=-1;
        //event--;
        // __RV_cat = 1;
        /* currently ignoring GLR */
        //CleanStacks(__RV_stacks_inst);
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
        CleanStacks(monitor->__RV_stacks_inst);
        if(isempty(monitor->__RV_stacks_inst)){
            monitor->__RV_cat=2;
            return;
        }
    }
}
