package com.runtimeverification.rvmonitor.logicpluginshells.cfg.util;

import scala.collection.parallel.ParIterableLike;

import java.lang.reflect.Array;
import java.util.*;

// NB this does not generate LR tables in their full generality merely for epsilon free CFGs
public class LR implements java.io.Serializable {
    HashSet<LRAction>[][] at;
    int[][] gt;
    int [][][][] att;
    Integer []ac;
    boolean []accc;
    HashMap<NonTerminal, Integer> nonTermMap = new HashMap<NonTerminal, Integer>();
    int start;
    int q0 = 0;//起始状态
  //  Stack<Integer> stack = new Stack<Integer>();
    LR(LR old) {
        this(old.at, old.gt, old.start, old.q0);
        for (int i = 0; i < at.length; i++) {
            for (int j = 0; j < at[i].length; j++) {
                //ret += " " + at[i][j];
                if(at[i][j].toString().equals("[]")){
                    LRAction s= new Shift(-1);
                    at[i][j].add(s);
                }
            }
        }
    }

    LR(HashSet<LRAction>[][] atold, int[][] gtold, int startold, int qold) {
        at = DeepCopy.copy(atold);
        gt = DeepCopy.copy(gtold);
        start = startold;
        q0 = qold;
        for (int i = 0; i < at.length; i++) {
            for (int j = 0; j < at[i].length; j++) {
                //ret += " " + at[i][j];
                if(at[i][j].toString().equals("[]")){
                    LRAction s= new Shift(-1);
                    at[i][j].add(s);
                }
                }
            }
    }

    @Override
    public int hashCode() {
        return Arrays.deepHashCode(at) + Arrays.deepHashCode(gt);
    }

    @Override
    public boolean equals(Object o) {
        if (o == null)
            return false;
        if (!(o instanceof LR))
            return false;
        return at.equals(((LR) o).at) && gt.equals(((LR) o).gt)
                && start == (((LR) o).start) && q0 == (((LR) o).q0);
    }

    @Override
    public String toString() {
        for (int i = 0; i < at.length; i++) {
            for (int j = 0; j < at[i].length; j++) {
                //ret += " " + at[i][j];
                if(at[i][j].toString().equals("[]")){
                    LRAction s= new Shift(-1);
                    at[i][j].add(s);
                }
            }
        }
        String ret = "Start: " + start + ", " + q0;
        ret += "\nNonTermMap: \n" + nonTermMap.toString();
        ret += "\nAction table:\n";
        for (int i = 0; i < at.length; i++) {
            ret += Integer.toString(i);
            for (int j = 0; j < at[0].length; j++) {
                ret += " " + at[i][j];
            }
            ret += "\n";
        }

        ret += "\nGoto table:\n";
        for (int i = 0; i < gt.length; i++) {
            ret += Integer.toString(i);
            for (int j = 0; j < gt[0].length; j++) {
                ret += " " + gt[i][j];
            }
            ret += "\n";
        }
        return ret;
    }

    // The layout of the ActionTable is as follows all mapped to integers
    // [State][Terminal][ActionSet]
    //
    // The layout of a given ActionSet is [LRAction] where Shift k |-> [k],
    // Reduce x y |-> [x,2*y], Accept |-> []
    public int[][][][] atArray() {
        int[][][][] ret = new int[at.length][at[0].length][][];
        for (int i = 0; i < at.length; i++) {
            for (int j = 0; j < at[0].length; j++) {
                ret[i][j] = new int[at[i][j].size()][];
                int k = 0;
               // LRAction a=at[i][j].
                for (LRAction a : at[i][j]) {
                    switch (a.type()) {
                        case SHIFT:
                            ret[i][j][k] = new int[1];
                            ret[i][j][k][0] = ((Shift) a).target;
                            break;
                        case REDUCE:
                            ret[i][j][k] = new int[2];
                            ret[i][j][k][0] = ((Reduce) a).nt;
                            ret[i][j][k][1] = ((Reduce) a).size;
                            break;
                        case ACCEPT:
                            ret[i][j][k] = new int[1];
                            ret[i][j][k][0] = -4;
                            break;
                    }
                    k++;
                }
            }
        }
        return ret;
    }

    public int[][][][] atArray1() {
        int[][][][] ret = new int[at.length][at[0].length - 1][][];
        for (int i = 0; i < at.length; i++) {
            for (int j = 1; j < at[0].length; j++) {
                ret[i][j - 1] = new int[at[i][j].size()][];
                int k = 0;
                for (LRAction a : at[i][j]) {
                    switch (a.type()) {
                    case SHIFT:
                        ret[i][j - 1][k] = new int[1];
                        ret[i][j - 1][k][0] = ((Shift) a).target;
                        break;
                    case REDUCE:
                        ret[i][j - 1][k] = new int[2];
                        ret[i][j - 1][k][0] = ((Reduce) a).nt;
                        ret[i][j - 1][k][1] = ((Reduce) a).size;
                        break;
                    }
                    k++;
                }
            }
        }
        return ret;
    }

    public boolean[] accArray1() {
        boolean[] ret = new boolean[at.length];
        for (int i = 0; i < at.length; i++) {
            String s = at[i][0].toString();
           /* if (at[i][0].isEmpty())
                ret[i] = false;
            else
                ret[i] = true;*/
            if(s.equals("[Accept]"))
                ret[i] = true;
            else
                ret[i] = false;
        }

        return ret;
    }
    public Integer[] accArray() {
        Integer[] ret = new Integer[at.length];
        for (int i = 0; i < at.length; i++) {
            String s = at[i][0].toString();
           /* if (at[i][0].isEmpty())
                ret[i] = false;
            else
                ret[i] = true;*/
            if(s.equals("[Accept]")) {
                ret[i] = 1;
            }
            else if(s.equals("[Shift -1]")){
                ret[i] = 0;
            }
            else {
                ret[i] = -1;//Reduce
            }
        }

        return ret;
    }

    public String accString1() {
        boolean[] acc = accArray1();
        String ret = "{ ";
        for (int i = 0; i < acc.length; i++)
            ret += Boolean.toString(acc[i]) + ", ";
        return ret + "}";
    }
    public String accString() {
        Integer[] acc = accArray();
        String ret = "{ ";
        for (int i = 0; i < acc.length; i++)
            ret += Integer.toString(acc[i]) + ", ";
        return ret + "}";
    }

    public String caccString() {
        Integer[] acc = accArray();
        ac = accArray();
        accc =accArray1();
        String ret = "static int __RV_acc[" + acc.length + "] = { ";
        for (int i = 0; i < acc.length; i++)
            ret +=Integer.toString(acc[i]) + ", ";
        return ret + "};\n";
    }

    public String atString() {
        int[][][][] ata = atArray();
        String ret = "{ ";
        for (int i = 0; i < ata.length; i++) {
            ret += "{ ";
            for (int j = 0; j < ata[i].length; j++) {
                ret += "{ ";
                for (int k = 0; k < ata[i][j].length; k++) {
                    ret += "{ ";
                    if (ata[i][j][k] != null) {
                        for (int l = 0; l < ata[i][j][k].length; l++) {
                            ret += Integer.toString(ata[i][j][k][l]);
                            ret += ", ";
                        }
                    }
                    ret += " }, ";
                }
                ret += " }, ";
            }
            ret += " }, ";
        }
        ret += " };\n";
        return ret;
    }

    public String catString() {
        att = atArray();
        int[][][][] ata = atArray();
        int l1 = ata.length;
        int l2 = 0;
        int l3 = 0;
        for (int i = 0; i < l1; ++i) {
            l2 = Math.max(l2, ata[i].length);
            for (int j = 0; j < ata[i].length; ++j) {
                l3 = Math.max(l3, ata[i][j].length);
            }
        }
        String ret = "static int __RV_at[" + l1 + "][" + l2 + "][" + l3
                + "][3] = ";
        return ret + catStringAux();
    }
    public String clenString(){
        int[][][][] ata = atArray();
        int l1 = ata.length;
        int l3 = 0;
        for (int i = 0; i < l1; ++i) {
            //l2 = Math.max(l2, ata[i].length);
            for (int j = 0; j < ata[i].length; ++j) {
                l3 = Math.max(l3, ata[i][j].length);
            }
        }
        return "static int Len = "+ Integer.toString(l3)+";\n";
    }


    public String catStringAux() {
        int[][][][] ata = atArray();
        String ret = "{ ";
        for (int i = 0; i < ata.length; i++) {
            ret += "{ ";
            for (int j = 0; j < ata[i].length; j++) {
                ret += "{ ";
                for (int k = 0; k < ata[i][j].length; k++) {
                    ret += "{ ";
                    if (ata[i][j][k] != null) {
//                      att[i][j][k][0]=ata[i][j][k].length;// The length of the storage in the first bit
                       if(Integer.toString(ata[i][j][k][0]).equals("-4")){
                           ret += 3 + ", ";
                        }
                       else {
                           ret += Integer.toString(ata[i][j][k].length) + ", ";
                           for (int l = 0; l < ata[i][j][k].length; l++) {
                               ret += Integer.toString(ata[i][j][k][l]);
                               ret += ", ";
                           }
                       }
                    } else {
                        //att
                        ret += "0,";
                    }
                    ret += " }, ";
                }
                ret += " }, ";
            }
            ret += " }, ";
        }
        ret += " };\n";
//      String s =att.toString();
        return ret;
    }

    public String gtString() {
        String ret = "{ ";
        for (int i = 0; i < gt.length; i++) {
            ret += "{ ";
            for (int j = 0; j < gt[i].length; j++) {
                ret += Integer.toString(gt[i][j]);
                ret += ", ";
            }
            ret += " }, ";
        }
        ret += " };\n";
        return ret;
    }

    public String cgtString() {
        for (int i = 0; i < at.length; i++) {
            for (int j = 0; j < at[i].length; j++) {
                //ret += " " + at[i][j];
                if(at[i][j].toString().equals("[]")){
                    LRAction s= new Shift(-1);
                    at[i][j].add(s);
                }
            }
        }
        String ret = "static int __RV_gt[" + gt.length + "][" + gt[0].length
                + "] = ";
        return ret + gtString();
    }
    public String disString(int flag){
        ////int [] dis =ComputeDis(flag);
        int [] dis =ComputeDis2(flag);
        // String ret = "static int __RV_dis[" + dis.length + "] = ";
        String ret = "static int __RV_dis[" + dis.length + "] = { ";
        for (int i = 0; i < dis.length; i++)
            ret += dis[i] + ", ";
        return ret + "};\n";
    }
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
   void Clean(ArrayList<IntStack> stacks){
       Iterator<IntStack> iterator = stacks.iterator();
       while (iterator.hasNext()) {
           if (iterator.next() == null) {
               iterator.remove();  // 安全移除元素
           }
       }
   }
    void bfsFail(int count,int q0,ArrayList<IntStack> stacks,int []disV,int [][]stateflag){

        int flag=1;
        for(int i=0;i< gt.length;i++){
            if(disV[i]<0){
                flag=0;
            }
        }
        if(count >=9 ||stacks.isEmpty()||flag==1) {
            stacks.clear();
            stacks=null;
            return;
        }
//             ArrayList<IntStack>stacks1 =new ArrayList<IntStack>();
//             ArrayList<IntStack>stacks2 = new ArrayList<IntStack>();
//             ArrayList<IntStack>stacks3 = new ArrayList<IntStack>();
//             for(IntStack stack : stacks){
//                 stacks1.add(stack.fclone());
//                 stacks2.add(stack.fclone());
//                 stacks3.add(stack.fclone());
//             }


        ArrayList<IntStack>stacks1 = new ArrayList<IntStack>();
        for(IntStack stack : stacks){
            stacks1.add(stack.fclone());
        }
        for (int j = stacks1.size() - 1; j >= 0; j--) {
            IntStack stack = stacks1.get(j);
            stacks1.set(j, null);
            //stacks1.remove(j);
            while (stack != null) {
                int state = stack.peek();
                if(state>=0)
                stateflag[count][state] = 1;
                if (state >= 0 && att[state][0].length > 0) {
                    for (int i = 0; i < att[state][0].length; i++) {
                        IntStack tstack;
                        if (att[state][0].length > 1) {
                            tstack = stack.fclone();
                        } else {
                            tstack = stack;
                        }
                        if (att[state][0][i].length > 1) {//Reduce
                            int S = att[state][0][i][0];
                            int num = att[state][0][i][1];
                            tstack.pop(num);
                            tstack.push(gt[tstack.peek()][S]);
                            stacks1.add(j, tstack);
                        } else {
                            if (att[state][0][i][0] != -4) {//shift
                                tstack.push(att[state][0][i][0]);
                                stacks1.add(tstack);
                            }
                            else{
                                stacks1.add(tstack);
                            }
                        }
                    }
                }
                if(stacks1.size()>j) {
                    stack = stacks1.get(j);
                    stacks1.set(j, null);
                    //stacks1.remove(j);
                }
                else{
                    stack=null;
                }
            }
        }
        Clean(stacks1);
        if (stacks1.isEmpty()) {
            for(int i=1;i<=count;i++){
                for(int j=0;j< gt.length;j++){
                    if(stateflag[i][j] == 1){
                        stateflag[i][j] = 0;
                        if(disV[j]>=0)
                            disV[j]=Math.min(disV[j],count-i);
                        else
                            disV[j]=count-i;
                    }
                }
            }
        }
        stacks1.clear();
        stacks1 = null;
        for(int z=1;z<att[0].length;z++) {

            ArrayList<IntStack>stacks2 = new ArrayList<IntStack>();
            for(IntStack stack : stacks){
                stacks2.add(stack.fclone());
            }
            for (int j = stacks2.size() - 1; j >= 0; j--) {
                IntStack stack = stacks2.get(j);
                stacks2.set(j, null);
                //stacks2.remove(j);
                while (stack != null) {
                    int state = stack.peek();
                    if(state>=0)
                    stateflag[count][state] = 1;
                    if (state >= 0 && att[state][z].length > 0) {
                        for (int i = 0; i < att[state][z].length; i++) {
                            IntStack tstack;
                            if (att[state][z].length > 1) {
                                tstack = stack.fclone();
                            } else {
                                tstack = stack;
                            }
                            if (att[state][z][i].length > 1) {//Reduce
                                int S = att[state][z][i][0];
                                int num = att[state][z][i][1];
                                tstack.pop(num);
                                tstack.push(gt[tstack.peek()][S]);
                                stacks2.add(j, tstack);
                            } else {
                                if (att[state][z][i][0] != -4) {//shift
//                                            int tsta = tstack.peek();
//                                            if(att[state][1][i][0]==-1){
//                                                if(disV[tsta]>=0&&disV[state]<=count+1){
//                                                    disV[state]=count+1;
//                                                }
//                                                else if(disV[tsta]<0){
//                                                    disV[state]=count+1;
//                                                }
//                                            }
                                    tstack.push(att[state][z][i][0]);
                                    stacks2.add(tstack);
                                }
                            }
                        }
                    }
                    if(stacks2.size()>j) {
                        stack = stacks2.get(j);
                        //stacks2.remove(j);
                        stacks2.set(j, null);
                    }
                    else{
                        stack=null;
                    }
                }
            }
            Clean(stacks2);
            if (stacks2.isEmpty()) {
                for(int i=1;i<=count;i++){
                    for(int j=0;j< gt.length;j++){
                        if(stateflag[i][j] == 1){
                            stateflag[i][j] = 0;
                            if(disV[j]>=0)
                            disV[j]=Math.min(disV[j],count-i+1);
                            else
                                disV[j]=count-i+1;
                        }
                    }
                }
                stacks2.clear();
                stacks2 = null;
            }
            else{
                ArrayList<IntStack> stacks3 = new ArrayList<>();
                for (IntStack stack : stacks2) {
                    stacks3.add(stack.fclone());  // Assuming IntStack has a clone() method
                }
                stacks2.clear();
                stacks2=null;
                int [][] stateflag2 = new int[32][gt.length+2];
                for(int i=0;i<=count;i++){
                    for(int j=0;j< gt.length;j++){
                        stateflag2[i][j] = stateflag[i][j];
                    }
                }
                bfsFail(count+1,q0,stacks3,disV, stateflag2);
            }
        }






    }
    void bfsAccept(int count,int q0,ArrayList<IntStack> stacks,int []disV,int [][]stateflag){
        int flag=1;
        for(int i=0;i< gt.length;i++){
            if(disV[i]<0){
                flag=0;
            }
        }
        if(count >=9 ||stacks.isEmpty()||flag==1) {
            stacks.clear();
            stacks=null;
            return;
        }
//             ArrayList<IntStack>stacks1 =new ArrayList<IntStack>();
//             ArrayList<IntStack>stacks2 = new ArrayList<IntStack>();
//             ArrayList<IntStack>stacks3 = new ArrayList<IntStack>();
//             for(IntStack stack : stacks){
//                 stacks1.add(stack.fclone());
//                 stacks2.add(stack.fclone());
//                 stacks3.add(stack.fclone());
//             }


        ArrayList<IntStack>stacks1 = new ArrayList<IntStack>();
        for(IntStack stack : stacks){
            stacks1.add(stack.fclone());
        }
        for (int j = stacks1.size() - 1; j >= 0; j--) {
            IntStack stack = stacks1.get(j);
            stacks1.set(j, null);
            //stacks1.remove(j);
            while (stack != null) {
                int state = stack.peek();
                if(state>=0)
                    stateflag[count][state] = 1;
                if (state >= 0 && att[state][0].length > 0) {
                    for (int i = 0; i < att[state][0].length; i++) {
                        IntStack tstack;
                        if (att[state][0].length > 1) {
                            tstack = stack.fclone();
                        } else {
                            tstack = stack;
                        }
                        if (att[state][0][i].length > 1) {//Reduce
                            int S = att[state][0][i][0];
                            int num = att[state][0][i][1];
                            tstack.pop(num);
                            tstack.push(gt[tstack.peek()][S]);
                            stacks1.add(j, tstack);
                            stateflag[count][state]++;
                        } else {
                            if (att[state][0][i][0] != -4) {//shift
                                tstack.push(att[state][0][i][0]);
                                stacks1.add(tstack);
                                stateflag[count][state]++;
                            }
                            else{
                                for(int i1=1;i1<=count;i1++){
                                    for(int j1=0;j1< gt.length;j1++){
                                        if(stateflag[i1][j1]>=1){
                                            if(disV[j1]>=0)
                                                disV[j1]=Math.min(disV[j1],count-i1+ stateflag[i1][j1]);
                                            else
                                                disV[j1]=count-i1+ stateflag[i1][j1];
                                            stateflag[i1][j1] = 0;
                                        }
                                    }
                                }
                                stacks1.add(tstack);
                            }
                        }
                    }
                }
                if(stacks1.size()>j) {
                    stack = stacks1.get(j);
                    stacks1.set(j, null);
                    //stacks1.remove(j);
                }
                else{
                    stack=null;
                }
            }
        }
        Clean(stacks1);
        if (stacks1.isEmpty()) {
            for(int i=1;i<=count;i++){
                for(int j=0;j< gt.length;j++){
                    if(stateflag[i][j] == 1){
                        stateflag[i][j] = 0;
                        if(disV[j]>=0)
                            disV[j]=Math.min(disV[j],Integer.MAX_VALUE);
                        else
                            disV[j]=Integer.MAX_VALUE;
                    }
                }
            }
        }
        stacks1.clear();
        stacks1 = null;
        for(int z=1;z<att[0].length;z++) {

            ArrayList<IntStack>stacks2 = new ArrayList<IntStack>();
            for(IntStack stack : stacks){
                stacks2.add(stack.fclone());
            }
            for (int j = stacks2.size() - 1; j >= 0; j--) {
                IntStack stack = stacks2.get(j);
                stacks2.set(j, null);
                //stacks2.remove(j);
                while (stack != null) {
                    int state = stack.peek();
                    if(state>=0)
                        stateflag[count][state] = 1;
                    if (state >= 0 && att[state][z].length > 0) {
                        for (int i = 0; i < att[state][z].length; i++) {
                            IntStack tstack;
                            if (att[state][z].length > 1) {
                                tstack = stack.fclone();
                            } else {
                                tstack = stack;
                            }
                            if (att[state][z][i].length > 1) {//Reduce
                                int S = att[state][z][i][0];
                                int num = att[state][z][i][1];
                                tstack.pop(num);
                                tstack.push(gt[tstack.peek()][S]);
                                stacks2.add(j, tstack);
                                stateflag[count][state]++;
                            } else {
                                if (att[state][z][i][0] != -4) {//shift
                                    tstack.push(att[state][z][i][0]);
                                    stacks2.add(tstack);
                                    stateflag[count][state]++;
                                    if(att[state][z][i][0]>=0) {
                                        if (accc[att[state][z][i][0]]) {
                                            for (int i1 = 1; i1 <= count; i1++) {
                                                for (int j1 = 0; j1 < gt.length; j1++) {
                                                    if (stateflag[i1][j1] == 1) {
                                                        if (disV[j1] >= 0)
                                                            disV[j1] = Math.min(disV[j1], count - i1+stateflag[i1][j1] + 1);
                                                        else
                                                            disV[j1] = count - i1 + stateflag[i1][j1] + 1;
                                                        stateflag[i1][j1] = 0;
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    if(stacks2.size()>j) {
                        stack = stacks2.get(j);
                        //stacks2.remove(j);
                        stacks2.set(j, null);
                    }
                    else{
                        stack=null;
                    }
                }
            }
            Clean(stacks2);
            if (stacks2.isEmpty()) {
                for(int i=1;i<=count;i++){
                    for(int j=0;j< gt.length;j++){
                        if(stateflag[i][j] == 1){
                            stateflag[i][j] = 0;
                            if(disV[j]>=0)
                                disV[j]=Math.min(disV[j],Integer.MAX_VALUE);
                            else
                                disV[j]=Integer.MAX_VALUE;
                        }
                    }
                }
                stacks2.clear();
                stacks2 = null;
            }
            else{
                ArrayList<IntStack> stacks3 = new ArrayList<>();
                for (IntStack stack : stacks2) {
                    stacks3.add(stack.fclone());  // Assuming IntStack has a clone() method
                }
                stacks2.clear();
                stacks2=null;
                int [][] stateflag2 = new int[32][gt.length+2];
                for(int i=0;i<=count;i++){
                    for(int j=0;j< gt.length;j++){
                        stateflag2[i][j] = stateflag[i][j];
                    }
                }
                bfsAccept(count+1,q0,stacks3,disV, stateflag2);
            }
        }

    }
    public int [] ComputeDis2(int flag){
        ArrayList<IntStack> stacks = new ArrayList<IntStack>();
        IntStack stack = new IntStack();
        stack.push(-2);
        stack.push(q0);
        stacks.add(stack);
        int [] dis = new int[gt.length];
        for(int i=0;i<dis.length;i++){
            dis[i] = -1;
        }
        int Mindis=Integer.MAX_VALUE;
        int [][] stateflag = new int[32][gt.length+2];
       if(flag == 1){
           bfsFail(1, q0, stacks,dis,stateflag);
       }
       else{
           bfsAccept(1, q0, stacks,dis,stateflag);
       }
        for(int i=0;i<dis.length;i++){
           if(dis[i]<0){
               dis[i]=Integer.MAX_VALUE;
           }
        }
        return dis;
    }



    public int[] ComputeDis(int flag){
        int [] dis = new int[gt.length];
        for(int i=0;i<dis.length;i++){
            dis[i] = -1;
        }
        for(int i=dis.length-1;i>=0;i--){
       //for(int i = 0;i<dis.length; i++){
            Stack<Integer> stack = new Stack<Integer>();
            stack.push(i);
            int Mindis = Integer.MAX_VALUE;
            if(flag==1) {
                dis[i] = bfsfail(0, i, stack,dis,Mindis);
            }
            else {
                dis[i] =bfsaccept(0, i, stack,dis,Mindis);
            }
        }
        return dis;
    }
    public int bfsfail(int count,int t,Stack<Integer> stack,int []disV,int Mindis){
        if(count>=att.length*2||count>= Mindis||stack.empty()){
            return count;

        }
        int dis = count;
        if(stack.peek()<0){
            return count;
        }
        if(disV[t]>=0){
            return disV[t]+count;
        }
        int mindis =Mindis;
        int i=stack.peek();

        for(int j=1;j<att[i].length;j++){// only action
            for(int k=0;k<att[i][j].length;k++){
                if(att[i][j][k].length==1){//Shift
                    //Stack<Integer>stack1 = stack;
                    Stack<Integer>stack1 = copyStack(stack);
                    stack1.push(att[i][j][k][0]);
                   mindis=Math.min(mindis,bfsfail(count+1,att[i][j][k][0],stack1,disV,mindis));
                }
                else if (att[i][j][k].length==2){//Reduce
                    //Stack<Integer>stack2 = stack;
                    Stack<Integer> stack2 = copyStack(stack);
                    for(int m=0;m<att[i][j][k][1];m++){
                        if(stack2.empty()) {
                            mindis = Math.min(mindis, dis + 1);
                            break;
                        }
                        stack2.pop();
                    }
                    if(!stack2.empty()) {
                        int old = stack2.peek();
                        stack2.push(gt[old][att[i][j][k][0]]);
                        // return bfsfail(count+1,gt[old][att[i][j][k][0]],stack,disV);
                        mindis = Math.min(mindis, bfsfail(count + 1, gt[old][att[i][j][k][0]], stack2, disV, mindis));
                    }

                }
                else{
                        mindis=dis;
                }

            }
        }
        if(disV[t]<0)
            disV[t]=mindis;
        else
            disV[t]=Math.min(mindis,disV[t]);
        return mindis;
    }
    public int bfsaccept(int count,int t,Stack<Integer> stack,int []disV,int Mindis){
        if(stack.peek()<0){
            return Integer.MAX_VALUE;
        }
        if(ac[stack.peek()]==1){
            return count;
        }
        int dis = count;
        if(disV[t]>=0){
            if(disV[t]<Integer.MAX_VALUE-dis)
                 return disV[t]+dis;
            else
                return Integer.MAX_VALUE;
        }
        if(ac[stack.peek()]==-1) {//
            return count+1;
            /*int len = 0;
            Stack<Integer> stack0 = copyStack(stack);
            for (int m = 0; m < att[stack.peek()][0][0][1]; m++) {
                if (stack0.empty()) {
                    len = Integer.MAX_VALUE;
                    break;
                }
                stack0.pop();
            }
            if (!stack0.empty()) {
                int old = stack0.peek();
                stack0.push(gt[old][att[stack.peek()][0][0][0]]);
                int to = stack0.peek();
                if (ac[to] == 1) {
                    len = count;
                }
                if (len == count)
                    return len;
            }*/
        }
        if(count>=att.length*2||count>= Mindis){
            return count;
        }
        int mindis =Mindis;
        int i=stack.peek();
        for(int j=1;j<att[i].length;j++) {
            if (att[i][j] != null) {//not accept
                for (int k = 0; k < att[i][j].length; k++) {
                    if (att[i][j][k] != null) {
                        if (att[i][j][k].length == 1) {//Shift
                            Stack<Integer> stack1 = copyStack(stack);
                            stack1.push(att[i][j][k][0]);
                            mindis = Math.min(mindis, bfsaccept(count + 1, att[i][j][k][0], stack1, disV, mindis));
                        } else if (att[i][j][k].length == 2) {//Reduce
                            //Stack<Integer>stack2 = stack;
                            Stack<Integer> stack2 = copyStack(stack);
                            for (int m = 0; m < att[i][j][k][1]; m++) {
                                if (stack2.empty()) {
                                    mindis = Math.min(mindis, Integer.MAX_VALUE);
                                    break;
                                }
                                stack2.pop();
                            }
                            if (!stack2.empty()) {
                                int old = stack2.peek();
                                stack2.push(gt[old][att[i][j][k][0]]);
                                // return bfsfail(count+1,gt[old][att[i][j][k][0]],stack,disV);
                                mindis = Math.min(mindis, bfsaccept(count + 1, gt[old][att[i][j][k][0]], stack2, disV, mindis));
                            }

                        } else {
                               mindis = dis;
                        }
                    }

                }
            }
        }
        if(disV[t]<0)
            disV[t]=mindis;
        else
            disV[t]=Math.min(mindis,disV[t]);
        return mindis;
    }
    public static Stack<Integer> copyStack(Stack<Integer> originalStack) {
        Stack<Integer> copy = new Stack<>();
        // 遍历原始栈中的元素，并将它们添加到副本中
        for (Integer item : originalStack) {
            copy.push(item);
        }
        return copy;
    }

    // CT p128
    public LR(CFG g, HashMap<Terminal, Integer> termMap) {
        HashMap<HashSet<LRPair>, HashMap<Terminal, HashSet<LRAction>>> atsparse = new HashMap<HashSet<LRPair>, HashMap<Terminal, HashSet<LRAction>>>();
        HashMap<HashSet<LRPair>, HashMap<NonTerminal, HashSet<LRPair>>> gtsparse = new HashMap<HashSet<LRPair>, HashMap<NonTerminal, HashSet<LRPair>>>();
        HashMap<HashSet<LRPair>, Integer> ccMap = new HashMap<HashSet<LRPair>, Integer>();
        HashSet<HashSet<LRPair>> ccSet = mkCC(g);
        Terminal t;
        NonTerminal nt;
        HashSet<NonTerminal> safents = g.nonTerminals();
        safents.remove(g.start);

        // Populate the integer maps
        // NB -1 indicates errors
        int hashint = 0;
        for (HashSet<LRPair> cc : ccSet)
            ccMap.put(cc, hashint++);
        hashint = 0;
        for (NonTerminal nont : g.nonTerminals())
            nonTermMap.put(nont, hashint++);
        termMap.put(new EOF(), 0);

        // Calculate the goal production
        Production goalprod = new Production(g.start, new ArrayList<Symbol>());
        HashSet<LRPair> goallrps = new HashSet<LRPair>();
        HashSet<LRPair> temp;
        for (Production p : g.prodsOf(g.start))
            goalprod = p.clone();
        goalprod.rhs.add(0, new Cursor());
        goallrps.add(new LRPair(goalprod, new EOF()));

        q0 = ccMap.get(closure(goallrps, g));

        // Initialze the action table to be empty
        for (HashSet<LRPair> cc : ccSet) {
            atsparse.put(cc, new HashMap<Terminal, HashSet<LRAction>>());
            for (Terminal terminal : termMap.keySet()) {
                atsparse.get(cc).put(terminal, new HashSet<LRAction>());
            }
        }

        // the production to accept on
        Production accprod = null;
        for (Production p : g.prodsOf(g.start))
            accprod = p.clone();
        accprod.rhs.add(new Cursor());
        LRPair acclrp = new LRPair(accprod, new EOF());

        // Fill the action table
        for (HashSet<LRPair> cc : ccSet) {
            for (LRPair lrp : cc) {
                if (lrp.isTAfterCursor()) {
                    t = (Terminal) lrp.getAfterCursor();
                    Shift ss = new Shift(ccMap.get(gotoS(cc, t, g)));
                    atsparse.get(cc).get(t).add(ss);
                } else if (lrp.equals(acclrp)) {
                    atsparse.get(cc).get(new EOF()).add(new Accept());
                } else if (!lrp.isAnyAfterCursor()) {
                    Production tempp = lrp.prodWithoutCursor();
                    Reduce r = new Reduce(nonTermMap.get(tempp.lhs),
                            tempp.rhs.size());
                    atsparse.get(cc).get(lrp.look).add(r);
                }
            }
        }

        // Initialize the goto table
        for (HashSet<LRPair> cc : ccSet)
            for (NonTerminal nont : safents) {
                gtsparse.put(cc, new HashMap<NonTerminal, HashSet<LRPair>>());
            }

        // Fill the goto table
        for (NonTerminal nont : safents) {
            for (HashSet<LRPair> cc : ccSet) {
                gtsparse.get(cc).put(nont, gotoS(cc, nont, g));
            }
        }

        // fill the packed array versions
        int[] packedATSizes = new int[2];
        packedATSizes[0] = ccMap.size();
        packedATSizes[1] = termMap.size();
        Class atclasstype = (new HashSet<LRPair>()).getClass();
        at = (HashSet<LRAction>[][]) Array.newInstance(atclasstype,
                packedATSizes);
        gt = new int[ccMap.size()][nonTermMap.size()];
        for (HashSet<LRPair> cc : ccSet) {
            for (Terminal term : termMap.keySet()) {
                at[ccMap.get(cc)][termMap.get(term)] = atsparse.get(cc).get(
                        term);
            }
            for (NonTerminal nont : safents) {
                if (gtsparse.get(cc).get(nont).isEmpty()) {
                    gt[ccMap.get(cc)][nonTermMap.get(nont)] = -1;
                } else {
                    gt[ccMap.get(cc)][nonTermMap.get(nont)] = ccMap
                            .get(gtsparse.get(cc).get(nont));
                }
            }
        }
    }

    static HashSet<HashSet<LRPair>> mkCC(CFG g) {
        LinkedList<HashSet<LRPair>> work = new LinkedList<HashSet<LRPair>>();
        HashSet<HashSet<LRPair>> ret = new HashSet<HashSet<LRPair>>();
        boolean changed = true;
        Production goalprod = new Production(g.start, new ArrayList<Symbol>());
        HashSet<LRPair> goallrps = new HashSet<LRPair>();
        HashSet<LRPair> temp;
        for (Production p : g.prodsOf(g.start))
            goalprod = p.clone();
        goalprod.rhs.add(0, new Cursor());
        goallrps.add(new LRPair(goalprod, new EOF()));
        work.offer(closure(goallrps, g));
        ret.add(closure(goallrps, g));
        while (changed) {
            changed = false;
            while (!work.isEmpty()) {
                HashSet<LRPair> currentCC = work.remove();
                for (LRPair lrp : currentCC) {
                    if (lrp.isAnyAfterCursor()) {
                        temp = gotoS(currentCC, lrp.getAfterCursor(), g);
                        if (ret.add(temp))
                            work.offer(temp);
                    }
                }
            }
        }
        return ret;
    }

    // Note this should have the cursor exactly once in each pair
    static HashSet<LRPair> closure(HashSet<LRPair> s, CFG g) {
        HashSet<LRPair> ret = DeepCopy.copy(s);
        HashSet<LRPair> old = null;
        HashSet<LRPair> temp;
        while (!ret.equals(old)) {
            old = DeepCopy.copy(ret);
            temp = DeepCopy.copy(ret);
            for (LRPair lrp : ret) {
                if (lrp.isNTAfterCursor()) {
                    for (Production p : g.prodsOf((NonTerminal) lrp
                            .getAfterCursor())) {
                        Production cprod = DeepCopy.copy(p);
                        cprod.rhs.add(0, new Cursor());
                        if (lrp.isTwoAfterCursor()) {
                            int cursor = lrp.indexOfCursor();
                            for (Terminal t : g.first(lrp.prod.rhs
                                    .get(cursor + 2))) {
                                temp.add(new LRPair(cprod, t));
                            }
                        } else {
                            temp.add(new LRPair(cprod, lrp.look));
                        }
                    }
                }
            }
            ret = temp;
        }
        return ret;
    }

    private static HashSet<LRPair> gotoS(HashSet<LRPair> s, Symbol t, CFG g) {
        HashSet<LRPair> moved = new HashSet<LRPair>();
        LRPair nlrp;
        int cursor;
        for (LRPair i : s) {
            if (i.isAfterCursor(t)) {
                nlrp = new LRPair(i);
                cursor = nlrp.indexOfCursor();
                nlrp.prod.rhs.remove(cursor);
                nlrp.prod.rhs.add(cursor + 1, new Cursor());
                moved.add(nlrp);
            }
        }
        return closure(moved, g);
    }
}
