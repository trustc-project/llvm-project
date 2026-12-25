// Copyright (c) 2002-2014 JavaMOP Team. All Rights Reserved.
package javamop.output.combinedaspect;

import java.lang.ref.SoftReference;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

import javamop.parser.ast.mopspec.EventDefinition;
import javamop.parser.ast.mopspec.Formula;
import javamop.parser.ast.mopspec.MOPParameter;
import javamop.parser.ast.mopspec.MOPParameters;
import javamop.parser.ast.mopspec.PropertyAndHandlers;
import javamop.util.MOPException;
import javamop.output.MOPVariable;
import javamop.output.combinedaspect.event.EventManager;
import javamop.parser.ast.MOPSpecFile;
import javamop.parser.ast.mopspec.JavaMOPSpec;

/**
 * The combined aspects of all the properties in a specification file.
 */
public class CombinedAspect {
    private final String name;
    private final MOPVariable mapManager;
    private final boolean versionedStack;

    private final List<JavaMOPSpec> specs;
    public final MOPStatManager statManager;
    public final LockManager lockManager;
    private final EventManager eventManager;

    /** Built-in events available without declaration in pattern formulas. */
    private static final Set<String> BUILTIN_EVENTS = new HashSet<String>(Arrays.asList(
            "lock", "unlock", "read", "write",
            "signal", "wait", "thread_create", "thread_join"));

    /**
     * Pointcut and position for each built-in event.
     * NOTE: lock/unlock/wait/signal are handled by KnitC concurrent mode
     * automatically, so they should NOT have .ah advice. Only events
     * that concurrent mode does NOT handle need .ah advice.
     */
    private static String[][] BUILTIN_POINTCUTS = {
        /* write  */ {"assign(\"key\")", "before"},
    };
    private static String[] BUILTIN_NAMES = {"write"};

    /**
     * Construct the combined aspect.
     * @param name The name of the combined monitoring aspects.
     * @param mopSpecFile The specifications to monitor.
     * @param versionedStack Whether or not to maintain extra information about the call stack.
     */
    public CombinedAspect(final String name, final MOPSpecFile mopSpecFile,
                          final boolean versionedStack) throws MOPException {
        this.name = name + "MonitorAspect";
        this.versionedStack = versionedStack;
        
        this.specs = mopSpecFile.getSpecs();
        this.statManager = new MOPStatManager(name, this.specs);
        this.lockManager = new LockManager(name, this.specs);

        this.eventManager = new EventManager(name, this.specs, this);
        
        this.mapManager = new MOPVariable(name + "MapManager");

    }
    
    /**
     * The name of the combined aspect.
     * @return The name.
     */
    public String getAspectName() {
        return name;
    }
    
    /**
     * The name of the file to put the combined aspect in.
     * @return The file name.
     */
    public String getFileName() {
        return name.substring(0, name.length() - "MonitorAspect".length());
    }
    
    /**
     * Code to use the combined aspect with the backing of RV-Montior.
     * @return The generated code.
     */
    public class Stack{
        private char[] s;
        private int len;
        public Stack(){
            s=new char[50];
            len=0;
        }
        public char pop(){
            len--;
            if(len>=0)
                return s[len];
            else
                return '0';
        }
        public int push(char c){
            if(len==50){
                return 0;
            }
            s[len]=c;
            len++;
            return 1;
        }
        public int getLen(){
            return len;
        }
    }
    /**
     * Generate advice blocks for built-in events referenced in the pattern formula
     * but not declared in the .mop file.
     */
    private String generateBuiltinEventAdvice(JavaMOPSpec sp) {
        String ret = "";
        String aspectName = sp.getName();

        // Collect declared event names
        Set<String> declared = new HashSet<String>();
        for (EventDefinition e : sp.getEvents()) {
            declared.add(e.getId());
        }

        // Collect built-in events referenced in pattern formula
        Set<String> needed = new HashSet<String>();
        for (PropertyAndHandlers prop : sp.getPropertiesAndHandlers()) {
            if (prop.getProperty() instanceof Formula) {
                String formula = ((Formula) prop.getProperty()).getFormula();
                if (formula != null) {
                    for (String token : formula.trim().split("\\s+")) {
                        token = token.trim();
                        if (BUILTIN_EVENTS.contains(token) && !declared.contains(token)) {
                            needed.add(token);
                        }
                    }
                }
            }
        }

        // Generate advice for each needed built-in event
        for (int i = 0; i < BUILTIN_NAMES.length; i++) {
            String evtName = BUILTIN_NAMES[i];
            if (!needed.contains(evtName)) continue;

            String pointcut = BUILTIN_POINTCUTS[i][0];
            String pos = BUILTIN_POINTCUTS[i][1];

            // Directly generate the advice block using the pre-formatted pointcut string
            ret += "\tadvice " + pointcut + " : " + pos + "(void* key){\n";
            ret += "\t\t__RVC_" + aspectName + "_" + evtName + "();\n";
            ret += "\t}\n\n";
        }

        return ret;
    }

    public String[] sortAndPointCuts(String[] pointCuts,MOPParameters mps)
    {
        ArrayList<Integer> list = new ArrayList<Integer>();
        String[] newPointCuts = new String[pointCuts.length];
        newPointCuts[0]=pointCuts[0];
        list.add(0);
        int index=1;
        for(int i=0;i<mps.size();i++)
        {
            MOPParameter mp= mps.get(i);
            String name=mp.getName();
            for(int j=1;j<pointCuts.length;j++)
            {
                if(pointCuts[j].indexOf("within")!=-1)
                    continue;
                String content=pointCuts[j].substring(pointCuts[j].indexOf('('),pointCuts[j].length());
                if(content.contains(name))
                {
                    /*newPointCuts[index]=pointCuts[j];
                    list.add(index);
                    index++;
                    break;*/

                }
            }

        }
        for(int j=1;j< pointCuts.length;j++)
        {
            if(!list.contains(j)) {
                newPointCuts[index] = pointCuts[j];
                list.add(index);
                index++;
            }
        }
        return newPointCuts;
    }
    @Override
    public String toString() {
        String ret = "";
        String AspectName="";
        List<EventDefinition> events;
        for(JavaMOPSpec sp:specs){
            AspectName=sp.getName();
        }
        //ret += this.statManager.statClass();
//        ret += "public aspect " + this.name +
//        " implements com.runtimeverification.rvmonitor.java.rt.RVMObject {\n";
        //ret +="#include \"__RVC_"+AspectName+"_Monitor.c\"\n";
        ret +="aspect "+AspectName+"{\n";
        // Constructor
//        ret += "public " + this.name + "(){\n";
//
//        ret += this.eventManager.printConstructor();
//
//        //ret += mapManager + " = " + "new javamoprt.map.MOPMapManager();\n";
//        //ret += mapManager + ".start();\n";
//
//        //ret += this.statManager.constructor();
//
//        //ret += constructor();
//        //ret += initCache();
//
//        ret += "}\n";
        ret += "\n";
        
        //ret += this.statManager.advice();
        
        //ret += this.lockManager.decl();
        
        //ret += this.eventManager.advices();
//        ret +="advice execution(\"% main(...)\") : after() {\n" +
//                "  for(int i=0;i<list->current_index;i++){\n" +
//                "    if(list->data[i]->monitor->__RVC_state>0)\n" +
//                "    {\n" +
//                "      printf(\"memleak!\\n\");\n" +
//                "    }\n" +
//                "  }\n" +
//                "}\n";
        for(JavaMOPSpec sp:specs){
            events=sp.getEvents();
            for(EventDefinition event:events){

                MOPParameters mp=event.getParameters();
                ret+="advice ";
                //ret+=event.getPurePointCutString();
                String fullPointcut=event.getPointCutString();
                //System.out.println(fullPointcut);
                //String fp=event.getPurePointCutString();
                String pointcut=event.getPointCut().getType();
                if(fullPointcut.indexOf("condition")!=-1) {
                    int conditionStart=fullPointcut.indexOf("condition");
                    Stack st=new Stack();
                    int conditionEnd=conditionStart;
                    for(int i=conditionStart;i<=fullPointcut.length();i++){
                        if(fullPointcut.charAt(i)=='(')
                        {
                            st.push('c');
                        }else if(fullPointcut.charAt(i)==')'){
                            st.pop();
                            if(st.getLen()==0){
                                conditionEnd=i;
                                break;
                            }
                        }
                    }
                    for(int i=conditionEnd;i<fullPointcut.length();i++) {
                        if(fullPointcut.charAt(i)==')'||fullPointcut.charAt(i)==' '|| fullPointcut.charAt(i)=='&')
                            continue;
                        else {
                            conditionEnd = i;
                            break;
                        }
                    }
                    if(conditionEnd+1==fullPointcut.length())
                        conditionEnd++;
                    String conditionString = fullPointcut.substring(conditionStart,conditionEnd);
                    fullPointcut=fullPointcut.replace(conditionString," ");
                }
                fullPointcut=fullPointcut.trim();
                if(fullPointcut.endsWith("&&"))
                    fullPointcut=fullPointcut.substring(0,fullPointcut.lastIndexOf("&&"));
                String[] andPointcuts=fullPointcut.split("&&");
                String[] basePointCuts=andPointcuts[0].split("\\|\\|");

                int start,end,type;
                for(int j=0;j<basePointCuts.length;j++)
                {
                    Stack st=new Stack();
                    String basePointcut=basePointCuts[j];
                    start=0;
                    end=0;
                    type=0;
                    start=basePointcut.indexOf("call");
                    type=1;
                    if(start==-1||start>2){
                        start=basePointcut.indexOf("ud");
                        type=7;
                    }
                    if(start==-1||start>2){
                        start=basePointcut.indexOf("execution");
                        type=2;
                    }
                    if(start==-1||start>2)
                    {
                        start=basePointcut.indexOf("endProgram");
                        type=3;
                    }
                    if (start==-1||start>2)
                    {
                        start=basePointcut.indexOf("derefPointer");
                        type=4;
                    }
                    if(start==-1||start>2)
                    {
                        start=basePointcut.indexOf("expr");
                        type=5;
                    }
                    if(start==-1||start>2){
                        start=basePointcut.indexOf("assign");
                        type=6;
                    }
                    if(start==-1||start>2){
                        start=basePointcut.indexOf("ud");
                        type=7;
                    }

                    if(type==1||start>2){
                        start+=5;
                    }else if(type==2){
                        start+=10;
                    }else if(type==3)
                    {
                        start+=11;
                    }else if (type==4)
                    {
                        start+=13;
                    }else if(type==5)
                    {
                        start+=5;
                    }else if(type==6)
                    {
                        start+=7;
                    }
                    else if(type==7){
                        start+=3;
                    }
                    end = basePointcut.length()-2;
                    st.push('(');
                    for(int i=start;i<basePointcut.length();i++){
                        if(basePointcut.charAt(i)=='(')
                        {
                            st.push('c');
                        }else if(basePointcut.charAt(i)==')'){
                            st.pop();
                            if(st.getLen()==0){
                                end=i;
                                break;
                            }
                        }
                    }
                    if (type==3)
                    {
                        ret+="endProgram()";
                    }else if(type==4) {
                        ret+="deref(";
                        ret+="\"";
                        ret+=basePointcut.substring(start,end);
                        ret+="\"";
                        ret+=basePointcut.substring(end);
                        //ret+="deref()";
                    }
                    else if(type==6){
                        ret+="assign(";
                        ret+="\"";
                        ret+=basePointcut.substring(start,end);
                        ret+="\"";
                        ret+=basePointcut.substring(end);
                    }
                    else if(type==7){
                        ret+="ud(";
                        ret+="\"";
                        ret+=basePointcut.substring(start,end);
                        ret+="\"";
                        ret+=basePointcut.substring(end);
                    }
                    else{
                        ret+=basePointcut.substring(0,start);
                        ret+="\"";
                        ret+=basePointcut.substring(start,end);
                        //ret+=res;
                        ret+="\"";
                        ret+=basePointcut.substring(end);
                    }
                    if (j!=basePointCuts.length-1)
                        ret+="||";
                }

                if (andPointcuts.length>1)
                {
                    andPointcuts=sortAndPointCuts(andPointcuts,mp);
                    for(int i=1;i<andPointcuts.length;i++)
                    {
                        if(andPointcuts[i].indexOf("thread")!=-1||andPointcuts[i].indexOf("condition")!=-1)
                            continue;

                        ret+="&&";
                        if(andPointcuts[i].indexOf("within")!=-1)
                        {
                            andPointcuts[i].trim();
                            ret+="within(";
                            ret+="\"";
                            ret+=andPointcuts[i].substring(8,andPointcuts[i].length()-1);
                            ret+="\"";
                            ret+=")";
                        }else if(andPointcuts[i].indexOf("holdLock")!=-1)
                        {
                            ret+=andPointcuts[i];
                        }else
                            ret+=andPointcuts[i];
                    }
                }
                ret+=" : ";
                ret+=event.getPos();
                ret+="(";
                ret+=mp.toString().substring(1,mp.toString().length()-1);
//                if(fullPointcut.indexOf("args")>0||fullPointcut.indexOf("result")>0){
//                    ret+="void* key";
//                }
                ret+=")";
                String text=event.getAction();
                //System.out.println(text+"123");
                ret+="{\n";
//                if(fullPointcut.indexOf("args")<0&&fullPointcut.indexOf("result")<0){
                    //ret+="void* key=tjp->target();\n";
                if(fullPointcut.indexOf("endProgram")>=0){
                    ret+="__RVC_"+AspectName+"_"+event.getId()+"();";
                }
                else
                    ret+="__RVC_"+AspectName+"_"+event.getId()+"();";
                //System.out.println(123);
//                if(fullPointcut.indexOf("args")>=0){
//                    int index=fullPointcut.indexOf("args");
//                    String temp=fullPointcut.substring(index);
//                    //System.out.println(temp);
//                    int startIndex=temp.indexOf("(");
//                    int endIndex=temp.indexOf(")");
//                    ret+=temp.substring(startIndex+1,endIndex);
//                }
//                if(fullPointcut.indexOf("result")>=0){
//                    int index=fullPointcut.indexOf("result");
//                    String temp=fullPointcut.substring(index);
//                    //System.out.println(temp);
//                    int startIndex=temp.indexOf("(");
//                    int endIndex=temp.indexOf(")");
//                    ret+=temp.substring(startIndex+1,endIndex);
//                }

                //ret+=text;
                //System.out.println(text.length());
                if(text.length()>1){
                    ret+="\n}\n";
                }
                ret+="\n";
            }

            // Add advice for built-in events referenced in pattern but not declared
            ret += generateBuiltinEventAdvice(sp);
        }

        ret += "};\n";
        return ret;
    }
}
