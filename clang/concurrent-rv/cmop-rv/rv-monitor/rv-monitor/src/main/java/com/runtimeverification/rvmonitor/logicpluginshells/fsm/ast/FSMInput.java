package com.runtimeverification.rvmonitor.logicpluginshells.fsm.ast;

import java.util.Collections;
import java.util.Comparator;
import java.util.List;

import com.runtimeverification.rvmonitor.logicpluginshells.fsm.visitor.GenericVisitor;
import com.runtimeverification.rvmonitor.logicpluginshells.fsm.visitor.VoidVisitor;

public class FSMInput extends Node {

    List<FSMItem> Items;
    List<FSMAlias> Aliases;

    public FSMInput(int line, int column, List<FSMItem> Items,
            List<FSMAlias> Aliases) {
        super(line, column);
        this.Items = Items;
        this.Aliases = Aliases;
    }

    class ItemComparator implements Comparator<FSMItem> {
        @Override
        public int compare(FSMItem p1, FSMItem p2) {
            int minStateLeft=p1.getState().charAt(1)-'0';
            int minStateRight=p2.getState().charAt(1)-'0';
            if(minStateLeft>9||minStateRight<0)
                return 1;
            String array1[] =p1.getState().split("_");
            if(array1.length>1)
            {
                for(String state:array1)
                {
                    if((state.charAt(1)-'0')<minStateLeft)
                        minStateLeft=state.charAt(1)-'0';
                }
            }
            String array2[] =p2.getState().split("_");
            if(array2.length>1)
            {
                for(String state:array2)
                {
                    if((state.charAt(1)-'0')<minStateLeft)
                        minStateRight=state.charAt(1)-'0';
                }
            }

            return minStateLeft-minStateRight;
        }
    }
    public void  sortItems()
    {
        Collections.sort(Items,new ItemComparator());
    }
    public List<FSMItem> getItems() {
        return Items;
    }

    public List<FSMAlias> getAliases() {
        return Aliases;
    }

    @Override
    public <A> void accept(VoidVisitor<A> v, A arg) {
        v.visit(this, arg);
    }

    @Override
    public <R, A> R accept(GenericVisitor<R, A> v, A arg) {
        return v.visit(this, arg);
    }

}
