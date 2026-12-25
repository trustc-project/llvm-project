#include"nullnullMonitor.h"
/* %%_%_CFG_%_%% */ArrayList<IntStack> $stacks$ = new ArrayList<IntStack>();
static int[][] $gt$ = { { 0, 4,  }, { 0, -1,  }, { 0, 3,  }, { 0, -1,  }, { 0, -1,  }, { 0, -1,  }, { 0, -1,  }, { 0, -1,  }, { 0, 1,  }, { 0, -1,  },  };
;
static int[][][][] $at$ = { { {  }, { { 8,  },  }, {  },  }, { {  }, {  }, { { 9,  },  },  }, { {  }, { { 2,  },  }, { { 6,  },  },  }, { {  }, {  }, { { 7,  },  },  }, { { { -4,  },  }, {  }, {  },  }, { { { 1, 2,  },  }, {  }, {  },  }, { {  }, {  }, { { 1, 2,  },  },  }, { {  }, {  }, { { 1, 3,  },  },  }, { {  }, { { 2,  },  }, { { 5,  },  },  }, { { { 1, 3,  },  }, {  }, {  },  },  };
;
static boolean[] $acc$ = { -1, -1, -1, -1, 1, -1, -1, -1, -1, -1, };
int $cat$; // ACCEPT = 0, UNKNOWN = 1, FAIL = 2
int $event$ = -1;

class IntStack implements java.io.Serializable {
    int[] data;
    int curr_index = 0;
    public IntStack(){
        data = new int[32];
    }
    public String toString(){
        String ret = "[";
        for (int i = curr_index; i>=0; i--){
            ret += Integer.toString(data[i])+",";
        }
        return ret+"]";
    }
    public int hashCode() {
        return curr_index^peek();
    }
    public boolean equals(Object o) {
        if (o == null) return false;
        if (!(o instanceof IntStack)) return false;
        IntStack s = (IntStack)o;
        if(curr_index != s.curr_index) return false;
        for(int i = 0; i < curr_index; i++){
            if(data[i] != s.data[i]) return false;
        }
        return true;
    }
    public IntStack(int size){
        data = new int[size];
    }
    public int peek(){
        return data[curr_index - 1];
    }
    public int pop(){
        return data[--curr_index];
    }
    public void pop(int num){
        curr_index -= num;
    }
    public void push(int datum){
        if(curr_index < data.length){
            data[curr_index++] = datum;
        } else{
            int len = data.length;
            int[] old = data;
            data = new int[len * 2];
            for(int i = 0; i < len; ++i){
                data[i] = old[i];
            }
            data[curr_index++] = datum;
        }
    }
    public IntStack fclone(){
        IntStack ret = new IntStack(data.length);
        ret.curr_index = curr_index;
        for(int i = 0; i < curr_index; ++i){
            ret.data[i] = data[i];
        }
        return ret;
    }
    public void clear(){
        curr_index = 0;
    }
}




$stacks$.clear();
IntStack stack = new IntStack();
stack.push(-2);
stack.push(0);
$stacks$.add(stack);
if ($cat$ != 2) {
    $event$--; 
    $cat$ = 1; 
    for (int $i$ = $stacks$.size()-1; $i$ >=0; $i$--) {
        IntStack stack = $stacks$.get($i$); 
        $stacks$.set($i$,null); 
        while (stack != null) { 
            int s = stack.peek();
            if (s >= 0 && $at$[s][$event$].length >= 0) { 
                /* not in an error state and something to do? */
                for (int j = 0; j < $at$[s][$event$].length; j++) { 
                    IntStack tstack; 
                    if ($at$[s][$event$].length > 1){
                        tstack = stack.fclone(); 
                    } else{ 
                        tstack = stack; 
                    } 
                    switch ($at$[s][$event$][j].length) { 
                        case 1:/* Shift */
                            tstack.push($at$[s][$event$][j][0]); 
                            $stacks$.add(tstack); 
                            if ($acc$[$at$[s][$event$][j][0]]) $cat$ = 0; 
                            break;
                        case 2: /* Reduce */ 
                            tstack.pop($at$[s][$event$][j][1]); 
                            int $old$ = tstack.peek();
                            tstack.push($gt$[$old$][$at$[s][$event$][j][0]]); 
                            $stacks$.add($i$,tstack); 
                            break; 
                    } 
                } 
            }
            stack = $stacks$.get($i$); 
            $stacks$.remove($i$); 
        }
    } 
    if ($stacks$.isEmpty()) 
        $cat$ = 2; 
};



