package com.runtimeverification.rvmonitor.logicpluginshells.cfg;

import com.google.gson.Gson;
import com.runtimeverification.rvmonitor.c.rvc.CSpecification;
import com.runtimeverification.rvmonitor.logicpluginshells.LogicPluginShell;
import com.runtimeverification.rvmonitor.logicpluginshells.LogicPluginShellResult;
import com.runtimeverification.rvmonitor.logicpluginshells.cfg.parser.CFGParser;
import com.runtimeverification.rvmonitor.logicpluginshells.cfg.util.CFG;
import com.runtimeverification.rvmonitor.logicpluginshells.cfg.util.GLRGen;
import com.runtimeverification.rvmonitor.logicpluginshells.cfg.util.LR;
import com.runtimeverification.rvmonitor.logicpluginshells.cfg.util.Terminal;
import com.runtimeverification.rvmonitor.logicrepository.parser.logicrepositorysyntax.LogicRepositoryType;
import com.runtimeverification.rvmonitor.util.FileUtils;
import com.runtimeverification.rvmonitor.util.RVMException;

import java.io.ByteArrayInputStream;
import java.util.*;



    public class CPPCFG extends LogicPluginShell {
        private CSpecification cSpec;
        private boolean parametric;

        public CPPCFG() {
            super();
            monitorType = "CFG";
            outputLanguage = "C++";
            this.cSpec = null;
        }

        public CPPCFG(CSpecification cSpec, boolean parametric) {
            super();
            monitorType = "CFG";
            outputLanguage = "C++";
            this.cSpec = cSpec;
            this.parametric = parametric;
        }

        ArrayList<String> allEvents;

        private ArrayList<String> getEvents(String eventStr) {
            ArrayList<String> events = new ArrayList<String>();

            for (String event : eventStr.trim().split(" ")) {
                if (event.trim().length() != 0)
                    events.add(event.trim());
            }

            return events;
        }
        private Properties getMonitorCode(LogicRepositoryType logicOutput, boolean isSync,boolean isAfl)
                throws RVMException {
            if (parametric) {
                return getParametricMonitorCode(logicOutput, isSync, isAfl);
            } else {
                return getNonParametricMonitorCode(logicOutput, isSync,isAfl);
            }
        }

        private Properties getNonParametricMonitorCode(LogicRepositoryType logicOutput, boolean isSync,boolean isAfl)
                throws RVMException {

            String rvcPrefix = "__RVC_";
            Properties result = new Properties();

            String monitor = logicOutput.getProperty().getFormula();
            String specName = logicOutput.getSpecName() + "_";
            String constSpecName = specName.toUpperCase();

            result.setProperty("rvcPrefix", rvcPrefix);
            result.setProperty("specName", specName);
            result.setProperty("constSpecName", constSpecName);

            CFG g = null;
            try {
                g = CFGParser.parse(new ByteArrayInputStream(monitor.getBytes()))
                        .getCFG();
            } catch (Exception e) {
                System.out.println(e.getMessage());
                throw new RVMException("CCFG Shell cannot parse CFG formula");
            }

            if (g == null)
                throw new RVMException("CCFG Shell cannot parse CFG formula");
            g.simplify();

            List<String> monitoredEvents;
            monitoredEvents = allEvents;

            Map<String, String> constEventNames = new HashMap<String, String>();


            for (String event : monitoredEvents) {
                String constEventName = rvcPrefix + constSpecName
                        + event.toUpperCase();
                constEventNames.put(event, constEventName);
            }

            // NB EOF will always be 0
            Map<String, Integer> tsmap = new HashMap<String, Integer>();
            int tnum = 1;

            for (String event : monitoredEvents) {
                tsmap.put(event, new Integer(tnum));

                tnum++;
            }

            HashMap<Terminal, Integer> tmap = new HashMap<Terminal, Integer>();
            for (String event : monitoredEvents) {
                tmap.put(new Terminal(event), tsmap.get(event));
            }

            LR lr = new LR(g, tmap);

            if (!(tmap.keySet().containsAll(g.terminals())))
                throw new RVMException(
                        "Terminals in CFG differ from declared events");

            // result.put("monitored events", monitoredEventsStr);

            /*HashSet<String> cats = new HashSet<String>();
            for (String category : logicOutput.getCategories().split("\\s+")) {
                cats.add(category);
            }
            String lp = this.cSpec.getlParameter();
            addParametricStateDeclaration(result, cats, lp, isSync);*/
            int flag=0;
            for (String category : cSpec.getHandlers().keySet()){
                if(category.equals("fail")){
                    flag=1;
                }
            }
                result.setProperty("state declaration", FileUtils.extractFileFromJar(this, "int_stack.h")
                    + GLRGen.cstate(lr,1,flag) + "\n");

            String resetName = rvcPrefix + specName + "reset";
            if(flag==1) {
                result.setProperty("reset", "int flag = 1;\n"+"int Cnum = "+monitoredEvents.size()+";\n"+"void\n" + resetName + "(void){\n" + GLRGen.creset(lr) + "}\n"
                        + "void\n __RV_init(void){\n" + GLRGen.cinit(lr)
                        + "}\n");
            }
            else{
                result.setProperty("reset", "int flag = 0;\n"+"int Cnum = "+monitoredEvents.size()+";\n"+"void\n" + resetName + "(void){\n" + GLRGen.creset(lr) + "}\n"
                        + "void\n __RV_init(void){\n" + GLRGen.cinit(lr)
                        + "}\n");
            }
            if(parametric){
                result.setProperty("monitoring body", FileUtils.extractFileFromJar(this, "monitorp.h"));
            }
            else
            result.setProperty("monitoring body", FileUtils.extractFileFromJar(this, "monitor.h"));

            String catString = "int " + rvcPrefix + specName + "match = 0;\n"
                    + "int " + rvcPrefix + specName + "fail = 0;\n";

            String condString = rvcPrefix + specName + "match = __RV_cat == 0;\n"
                    + rvcPrefix + specName + "fail = __RV_cat == 2;\n";

            result.setProperty("categories", catString);
           // StringBuilder configString = new StringBuilder();
            Gson gson = new Gson();
            LinkedHashMap<String,String> configArray=new LinkedHashMap<String,String>();
            int indexEvent=1;
            for (String event : cSpec.getEvents().keySet()) {
                configArray.put(rvcPrefix + specName + event,String.valueOf(indexEvent));
                indexEvent++;
            }
            StringBuilder configString = new StringBuilder();
            configString.append("{\n");
            configString.append("\"iscfg\":"+gson.toJson(1)+",\n");
            configString.append("\"event list\":"+gson.toJson(configArray)+",\n");
            configArray.clear();
            String value=lr.disString(flag);
            value =value .substring(value.indexOf('{'),value .indexOf('}')+1);
            configArray.put("Distance",value);
            configString.append("\"Distance\":"+gson.toJson(configArray)+"\n");
            configString.append("}");
            configArray.clear();
            result.setProperty("config",configString.toString());
          /*  configString.append("{\n");//config.json
            configString.append("\"event list\":");
            for (String eventName : monitoredEvents) {
                String funcDecl = rvcPrefix + specName + eventName
                        + cSpec.getParameters().get(eventName);
                configString.append("\""+funcDecl+"\":");
                configString.append("\""+tsmap.get(eventName)+"\",");

            }*/
            // result.put("match condition", "__RV_cat == 0\n");
            // result.put("fail condition", "__RV_cat == 2\n");

            // result.put("nonfail condition", "__RV_cat != 2\n");

            StringBuilder headerDecs = new StringBuilder();
            StringBuilder eventFuncs = new StringBuilder();
            StringBuilder stateDecl=new StringBuilder();
            stateDecl.append("#include<stdbool.h>\n");
            if(isAfl) {
                stateDecl.append("#include<signal.h>\n");
                stateDecl.append("#include <time.h>\n");
            }

/*            headerDecs.append("void\n");
            headerDecs.append(resetName + "(void);\n");*/
            if(isAfl)
            {
                eventFuncs.append("int exitFlag=0;\n");
                eventFuncs.append("void signal_handler(int signum) {\n" +
                        "    if (signum == SIGTERM) {\n" +
                        "        printf(\"Terminal fault occurred\\n\");\n" +
                        "    }\n" +
                        "    if (signum == SIGSEGV) {\n" +
                        "        printf(\"Error: Segmentation fault (SIGSEGV) detected.\\n\");\n" +
                        "    }\n" +
                        "    if (signum == SIGFPE) {\n" +
                        "        printf(\"Error: Floating point exception (SIGFPE) detected.\\n\");\n" +
                        "    }\n" +
                        "    if (signum == SIGINT) {\n" +
                        "        printf(\"Error: Floating point exception (SIGINT) detected.\\n\");\n" +
                        "    }\n" +
                        "    RVC_dump();\n" +
                        "    exit(signum);\n" +
                        "}\n");
            }
            if(isAfl) {
                eventFuncs.append("static stack_t altstack; // 备用信号栈\n" +
                        "\n" +
                        "void init_altstack() {\n" +
                        "    altstack.ss_sp = malloc(SIGSTKSZ); // 分配独立栈空间\n" +
                        "    altstack.ss_size = SIGSTKSZ;\n" +
                        "    altstack.ss_flags = 0;\n" +
                        "    sigaltstack(&altstack, NULL); // 注册备用栈\n" +
                        "}\n" +
                        "\n" +
                        "void setup_sigaction() {\n" +
                        "    struct sigaction sa;\n" +
                        "    sa.sa_handler = signal_handler;\n" +
                        "    sigemptyset(&sa.sa_mask);\n" +
                        "    sa.sa_flags = SA_ONSTACK | SA_RESTART; // 关键标志位\n" +
                        "    sigaction(SIGSEGV, &sa, NULL);\n" +
                        "    sigaction(SIGTERM, &sa, NULL);\n" +
                        "    sigaction(SIGFPE, &sa, NULL);\n" +
                        "    sigaction(SIGINT, &sa, NULL);"+
                        "}\n");
            }
            if(!isAfl) {
                headerDecs.append("void\n");
                headerDecs.append(resetName + "(void);\n");

                headerDecs.append("void\n" +
                        " RVC_dump();\n");
                eventFuncs.append("void\nRVC_dump(){\nif(__RV_stacks_inst == NULL){\n" +
                        "__RV_stacks_inst = __RV_new_RV_stacks(5);\n" +
                        " __RV_init();\n" +
                        "}\n" +
                        "monitor(0);\n");
                eventFuncs.append(condString);
                for (String category : cSpec.getHandlers().keySet()) {
                    if(flag==1) {
                        eventFuncs.append("if(" + rvcPrefix + specName + category
                                + "|| !"+rvcPrefix + specName + "match"+")\n{\n");
                    }
                    else{
                        eventFuncs.append("if(" + rvcPrefix + specName + category
                                + ")\n{\n");
                    }
                    eventFuncs.append(cSpec.getHandlers().get(category)
                            .replaceAll("__RESET", resetName + "()\n"));
                    if (isAfl)
                        eventFuncs.append("\n\tisMatch=1;\n");
                    eventFuncs.append("\n}\n");
                    eventFuncs.append("}\n\n");
                }
            }

            for (String eventName : monitoredEvents) {

                headerDecs.append("void\n");
                eventFuncs.append("void\n");
              /*  String funcDecl = rvcPrefix + specName + eventName
                        + cSpec.getParameters().get(eventName);
              *//*  String funcDecl = rvcPrefix + specName + eventName
                        + cSpec.getParameters().get(eventName).substring(0, cSpec.getParameters().get(eventName).length() - 1) + ",char* loc)";*//*
                headerDecs.append(funcDecl + ";\n");
                eventFuncs.append(funcDecl + "\n");*/
                if(Objects.equals(eventName, "endProg")){
                    String funcDecl = rvcPrefix + specName + eventName
                            + cSpec.getParameters().get(eventName);
                    headerDecs.append(funcDecl + ";\n");
                    eventFuncs.append(funcDecl + "\n");
                }
                else {
                    String parameter = cSpec.getParameters().get(eventName);
                    String[] parameters = parameter.split(", ");
                    String par_point = "";
                    for (int i = 0; i < parameters.length - 1; i++) {
                        String[] parameter2 = parameters[i].split(" ");
                        if (parameter2[0].substring(parameter2[0].length() - 1).equals("*")) {
                            par_point += parameter2[0] + " " + parameter2[1] + ", ";

                        } else if (parameter2[0].substring(parameter2[0].length() - 1).equals("&")) {
                            par_point += parameter2[0] + " " + parameter2[1] + ", ";

                        } else
                            par_point += parameter2[0] + " " + parameter2[1] + ", ";
                    }
                    String[] parameter2 = parameters[parameters.length - 1].split(" ");
                    String symbol = parameter2[0].substring(parameter2[0].length() - 1);
                    if (symbol.equals("*")) {
                        par_point += parameter2[0] + " " + parameter2[1];

                    } else if (symbol.equals(("&"))) {
                        par_point += parameter2[0] + " " + parameter2[1];

                    } else
                        par_point += parameter2[0] + " " + parameter2[1];


                    String funcDecl = rvcPrefix + specName + eventName
                            + par_point.substring(0, par_point.length() - 1) + ",char* loc)";
                    headerDecs.append(funcDecl + ";\n");
                    eventFuncs.append(funcDecl + "\n");
                }
                eventFuncs.append("{\n");
                eventFuncs.append("{\n");
                eventFuncs.append(cSpec.getEvents().get(eventName).getAction() + "\n");
                eventFuncs.append("if(__RV_stacks_inst == NULL){\n");
                eventFuncs
                        .append("__RV_stacks_inst = __RV_new_RV_stacks(5);\n __RV_init();\n}\n");
                if(isAfl)
                    eventFuncs.append("\tmonitorSteps++;\n");
         /*       if(isAfl) {
                    eventFuncs.append("" +
                            "\tif(!exitFlag)\n" +
                            "\t{\n" +
                            "\tsignal(SIGTERM, signal_handler);\n" +
                            "\tsignal(SIGSEGV, signal_handler);\n"+
                            "\tsignal(SIGFPE, signal_handler);\n"+
                            "\tsignal(SIGINT, signal_handler);\n"+
                            "\texitFlag=1;\n" +
                            "\t}\n");
                }*/
                if(isAfl){
                    eventFuncs.append("\tif(!exitFlag)\n" +
                            "\t{\n" +
                            "\tinit_altstack();\n"+
                            "\tsetup_sigaction();\n"+
                            "\texitFlag = 1;\n"+
                            "\t}\n");
                }
                eventFuncs.append("printf(\""+eventName+" at %s\\n\",loc);\n");
                eventFuncs.append("\tmonitor(" + tsmap.get(eventName) + ");\n");
                eventFuncs.append(condString);
                for (String category : cSpec.getHandlers().keySet()) {
                    eventFuncs.append("if(" + rvcPrefix + specName + category
                            + ")\n{\n");
                    eventFuncs.append(cSpec.getHandlers().get(category)
                            .replaceAll("__RESET", resetName + "()\n"));
                    if(isAfl)
                        eventFuncs.append("\n\tisMatch=1;\n");
                    eventFuncs.append("\n}\n");
                }
                eventFuncs.append("}\n\n");
            }
            if(isAfl) {
                stateDecl.append("typedef struct conditionInfo\n" +
                        "{\n" +
                        "int blockId=0;\n" +
                        "uint8_t taken=0;\n" +
                        "uint8_t currentMonitors=1;\n"+
                        "uint8_t monitorStates[64]={0};\n"+
                        "uint32_t op=0;\n" +
                        "double difOp=0;\n" +
                        "uint8_t disflag=1;\n" +
                        "} cdInfo;\n");
                stateDecl.append("int isMatch=0;\n");
                stateDecl.append("int monitorNums=0;\n");
                stateDecl.append("int monitorSteps=0;\n");
                stateDecl.append("bool printFirst=true;\n");
                stateDecl.append("static cdInfo infos[1024];\n");
                stateDecl.append("static int currentIndex=0;\n");
                stateDecl.append("static int switchBlockId=0;\n");
                stateDecl.append("static int switchVar=0;\n");
                eventFuncs.append("time_t start;\n");
                eventFuncs.append("time_t endt;\n");
                eventFuncs.append("int BfsFail(std::vector<__RV_stacks*> s,int count){\n" +
                        "    if(isreturn){\n" +
                        "        return count;\n" +
                        "    }\n" +
                        "     endt = time(NULL);\n" +
                        "      if(s.size()>=130||count>=8||difftime(endt, start) >= 180){\n" +
                        "           isreturn = 1;\n" +
                        "           return count+1;\n" +
                        "       }\n" +
                        "    std::vector<__RV_stacks*> s2;\n" +
                        "    for(int t=0;t<s.size();t++) {\n" +
                        "        __RV_stacks *stacks1 = clone(s[t]);\n" +
                        "        int matched = 0;\n" +
                        "        for (int j = stacks1->current_index - 1; j >= 0; j--) {\n" +
                        "            __RV_stack *stack = __RV_get(stacks1, j);\n" +
                        "            __RV_remove(stacks1, j);\n" +
                        "            int s, old, event = 0;\n" +
                        "            while (stack != NULL&&!matched) {\n" +
                        "                s = __RV_peek(stack);\n" +
                        "                if (s >= 0) {\n" +
                        "                    for (int i = 0; i < Len; i++) {\n" +
                        "                        __RV_stack *tstack = __RV_clone(stack);\n" +
                        "                        if (__RV_at[s][event][i][0] == 1) {/* Shift */\n" +
                        "                            __RV_push(tstack, __RV_at[s][event][i][1]);\n" +
                        "                            __RV_add(stacks1, tstack);\n" +
                        "                        } else if (__RV_at[s][event][i][0] == 2) { /* Reduce */\n" +
                        "                            __RV_pop_n(tstack, __RV_at[s][event][i][2]);\n" +
                        "                            old = __RV_peek(tstack);\n" +
                        "                            __RV_push(tstack, __RV_gt[old][__RV_at[s][event][i][1]]);\n" +
                        "                            __RV_add_i(stacks1, j, tstack);\n" +
                        "                        } else if (__RV_at[s][event][i][0] == 3) {/*Accept*/\n" +
                        "                            CleanStacks(stacks1);\n" +
                        "                            matched = 1;\n" +
                        "                            break;\n" +
                        "                        }\n" +
                        "                    }\n" +
                        "                }\n" +
                        "                stack = __RV_get(stacks1, j);\n" +
                        "                __RV_remove(stacks1, j);\n" +
                        "            }\n" +
                        "        }\n" +
                        "        CleanStacks(stacks1);\n" +
                        "        if (isempty(stacks1)&&!matched) {\n" +
                        "            isreturn=1;\n" +
                        "            return count;\n" +
                        "        }\n" +
                        "        for (int z = 1; z <= Cnum; z++) {\n" +
                        "            __RV_stacks * stacks2 = clone(s[t]);\n" +
                        "            for (int j = stacks2->current_index - 1; j >= 0; j--) {\n" +
                        "                __RV_stack *stack = __RV_get(stacks2, j);\n" +
                        "                __RV_remove(stacks2, j);\n" +
                        "                int s, old, event = z;\n" +
                        "                while (stack != NULL) {\n" +
                        "                    s = __RV_peek(stack);\n" +
                        "                    if (s >= 0) {\n" +
                        "                        for (int i = 0; i < Len; i++) {\n" +
                        "                            __RV_stack *tstack = __RV_clone(stack);\n" +
                        "                            if (__RV_at[s][event][i][0] == 1) {/* Shift */\n" +
                        "                                __RV_push(tstack, __RV_at[s][event][i][1]);\n" +
                        "                                __RV_add(stacks2, tstack);\n" +
                        "                            } else if (__RV_at[s][event][i][0] == 2) { /* Reduce */\n" +
                        "                                __RV_pop_n(tstack, __RV_at[s][event][i][2]);\n" +
                        "                                old = __RV_peek(tstack);\n" +
                        "                                __RV_push(tstack, __RV_gt[old][__RV_at[s][event][i][1]]);\n" +
                        "                                __RV_add_i(stacks2, j, tstack);\n" +
                        "                            } else if (__RV_at[s][event][i][0] == 3) {/*Accept*/\n" +
                        "                                CleanStacks(stacks2);\n" +
                        "                            }\n" +
                        "                        }\n" +
                        "                    }\n" +
                        "                    stack = __RV_get(stacks2, j);\n" +
                        "                    __RV_remove(stacks2, j);\n" +
                        "                }\n" +
                        "            }\n" +
                        "            CleanStacks(stacks2);\n" +
                        "            if (isempty(stacks2)) {\n" +
                        "                isreturn = 1;\n" +
                        "                return count+1;\n" +
                        "            }\n" +
                        "            else{\n" +
                        "                s2.push_back(clone(stacks2));\n" +
                        "            }\n" +
                        "        }\n" +
                        "\n" +
                        "    }\n" +
                        "    return BfsFail(s2,count+1);\n" +
                        "\n" +
                        "\n" +
                        "}\n" +
                        "\n" +
                        "int BfsAccept(std::vector<__RV_stacks*> s,int count){\n" +
                        "    if(isreturn){\n" +
                        "        return count;\n" +
                        "    }\n" +
                        "    endt = time(NULL);\n" +
                        "    if(s.size()>=130||count>=8||difftime(endt, start) >= 180){\n" +
                        "        isreturn = 1;\n" +
                        "        return count+1;\n" +
                        "    }\n" +
                        "    std::vector<__RV_stacks*> s2;\n" +
                        "    for(int t=0;t<s.size();t++) {\n" +
                        "        __RV_stacks *stacks1 = clone(s[t]);\n" +
                        "        int matched = 0;\n" +
                        "        for (int j = stacks1->current_index - 1; j >= 0; j--) {\n" +
                        "            __RV_stack *stack = __RV_get(stacks1, j);\n" +
                        "            __RV_remove(stacks1, j);\n" +
                        "            int s, old, event = 0;\n" +
                        "            while (stack != NULL&&!matched) {\n" +
                        "                s = __RV_peek(stack);\n" +
                        "                if (s >= 0) {\n" +
                        "                    for (int i = 0; i < Len; i++) {\n" +
                        "                        __RV_stack *tstack = __RV_clone(stack);\n" +
                        "                        if (__RV_at[s][event][i][0] == 1) {/* Shift */\n" +
                        "                            __RV_push(tstack, __RV_at[s][event][i][1]);\n" +
                        "                            __RV_add(stacks1, tstack);\n" +
                        "                        } else if (__RV_at[s][event][i][0] == 2) { /* Reduce */\n" +
                        "                            __RV_pop_n(tstack, __RV_at[s][event][i][2]);\n" +
                        "                            old = __RV_peek(tstack);\n" +
                        "                            __RV_push(tstack, __RV_gt[old][__RV_at[s][event][i][1]]);\n" +
                        "                            __RV_add_i(stacks1, j, tstack);\n" +
                        "                        } else if (__RV_at[s][event][i][0] == 3) {/*Accept*/\n" +
                        "                            CleanStacks(stacks1);\n" +
                        "                            isreturn=1;\n" +
                        "                            return count;\n" +
                        "                        }\n" +
                        "                    }\n" +
                        "                }\n" +
                        "                stack = __RV_get(stacks1, j);\n" +
                        "                __RV_remove(stacks1, j);\n" +
                        "            }\n" +
                        "        }\n" +
                        "        CleanStacks(stacks1);\n" +
                        "        for (int z = 1; z <= Cnum; z++) {\n" +
                        "            __RV_stacks * stacks2 = clone(s[t]);\n" +
                        "            for (int j = stacks2->current_index - 1; j >= 0; j--) {\n" +
                        "                __RV_stack *stack = __RV_get(stacks2, j);\n" +
                        "                __RV_remove(stacks2, j);\n" +
                        "                int s, old, event = z;\n" +
                        "                while (stack != NULL) {\n" +
                        "                    s = __RV_peek(stack);\n" +
                        "                    if (s >= 0) {\n" +
                        "                        for (int i = 0; i < Len; i++) {\n" +
                        "                            __RV_stack *tstack = __RV_clone(stack);\n" +
                        "                            if (__RV_at[s][event][i][0] == 1) {/* Shift */\n" +
                        "                                __RV_push(tstack, __RV_at[s][event][i][1]);\n" +
                        "                                __RV_add(stacks2, tstack);\n" +
                        "                                if(__RV_acc[__RV_at[s][event][i][1]]==1){\n" +
                        "                                    isreturn=1;\n" +
                        "                                    return count+1;\n" +
                        "                                }\n" +
                        "                            } else if (__RV_at[s][event][i][0] == 2) { /* Reduce */\n" +
                        "                                __RV_pop_n(tstack, __RV_at[s][event][i][2]);\n" +
                        "                                old = __RV_peek(tstack);\n" +
                        "                                __RV_push(tstack, __RV_gt[old][__RV_at[s][event][i][1]]);\n" +
                        "                                __RV_add_i(stacks2, j, tstack);\n" +
                        "                            } else if (__RV_at[s][event][i][0] == 3) {/*Accept*/\n" +
                        "                                CleanStacks(stacks2);\n" +
                        "                            }\n" +
                        "                        }\n" +
                        "                    }\n" +
                        "                    stack = __RV_get(stacks2, j);\n" +
                        "                    __RV_remove(stacks2, j);\n" +
                        "                }\n" +
                        "            }\n" +
                        "            CleanStacks(stacks2);\n" +
                        "            if (!isempty(stacks2)) {\n" +
                        "                s2.push_back(clone(stacks2));\n" +
                        "            }\n" +
                        "        }\n" +
                        "\n" +
                        "    }\n" +
                        "    return BfsAccept(s2,count+1);\n" +
                        "\n" +
                        "}\n" +
                        "int getDis(__RV_stacks *stacks,int flag) {\n" +
                        "    int count = 0;\n" +
                        "    std::vector<__RV_stacks*> s ;\n" +
                        "    s.push_back(stacks);\n" +
                        "    start = time(NULL);\n" +
                        "    endt = time(NULL);\n" +
                        "    isreturn=0;\n"+
                        "    if(!flag){\n" +
                        "        return BfsAccept(s,count);\n" +
                        "    }\n" +
                        "    else{\n" +
                        "        return BfsFail(s,count);\n" +
                        "    }\n" +
                        "}");

                stateDecl.append(
                        "cdInfo *shmaddr;\n" +
                                "int * intshmaddr;\n");
                stateDecl.append("int initShmFlag=0;\n");
                eventFuncs.append("void getRVCSwitchCondInfo(int blockId,int64_t condVar)\n" +
                        "{\n" +
                        "\tswitchBlockId=blockId;\n" +
                        "\tswitchVar=condVar;\n" +
                        "}\n");
               /* eventFuncs.append("void getRVCSwitchCaseInfo(int blockId,int64_t caseVar,int32_t event)\n" +
                        "{\n" +
                        *//*"printf(\"jinliale    Case!!\\n\");\n" +
                        "std::cout << event << std::endl;\n" +*//*
                        "    if(__RV_stacks_inst == NULL){\n" +
                        "        __RV_stacks_inst = __RV_new_RV_stacks(5);\n" +
                        "        __RV_init();\n" +
                        "    }\n" +
                        "    __RV_stacks* stacks1 = clone(__RV_stacks_inst);\n" +
                        "    int before = getDis(stacks1,flag);\n" +
                        "    __RV_delete_RV_stacks(stacks1);\n" +
                        "    __RV_stacks* stacks2 = clone(__RV_stacks_inst);\n" +
                        "    if(event!=-1){\n" +
                        //"        std::cout << event <<\"!=-1\"<< std::endl;\n" +
                        "        monitor2(event,stacks2);\n" +
                       // "        std::cout << event << std::endl;\n" +
                        "    }\n" +
                        "    int after=getDis(stacks2,flag);\n" +
                        "    if(after>=before)\n" +
                        "        infos[currentIndex].disflag=0;\n" +
                        "    infos[currentIndex].monitorStates[0]=after;\n" +
                        "    std::cout <<(int) infos[currentIndex].monitorStates[0] << std::endl;\n" +
                        "\tif(blockId==switchBlockId)\n" +
                        "\t{\n" +
                        "\t\tinfos[currentIndex].blockId=blockId;\n" +
                        "\t\tinfos[currentIndex].taken=0;\n" +
                        "\t\tinfos[currentIndex].op=0;\n" +
                        "\t\tinfos[currentIndex].difOp=switchVar-caseVar;\n" +
                        "\t\tif(infos[currentIndex].difOp==0)\n" +
                        "\t\t\tinfos[currentIndex].taken=1;\n" +
                        "\t\t}\n" +
                        "\tcurrentIndex=currentIndex==1024?0:currentIndex+1;\n" +
                        "}\n");*/
                eventFuncs.append("void getRVCSwitchCaseInfo(int blockId,int64_t caseVar,int32_t event)\n" +
                        "{\n" +
                        /*"printf(\"jinliale    Case!!\\n\");\n" +
                        "std::cout << event << std::endl;\n" +*/
                        "    if(__RV_stacks_inst == NULL){\n" +
                        "        __RV_stacks_inst = __RV_new_RV_stacks(5);\n" +
                        "        __RV_init();\n" +
                        "    }\n" +
                        "    __RV_stacks* stacks1 = clone(__RV_stacks_inst);\n" +
                        "    int before = getDis(stacks1,flag);\n" +
                        "    __RV_delete_RV_stacks(stacks1);\n" +
                        "    __RV_stacks* stacks2 = clone(__RV_stacks_inst);\n" +
                        "    if(event!=-1){\n" +
                        //"        std::cout << event <<\"!=-1\"<< std::endl;\n" +
                        "        monitor2(event,stacks2);\n" +
                        // "        std::cout << event << std::endl;\n" +
                        "    }\n" +
                        "    int after=getDis(stacks2,flag);\n" +
                        "    if(after>=before)\n" +
                        "        infos[currentIndex].disflag=0;\n" +
                        "    infos[currentIndex].monitorStates[0]=after;\n" +
                        "    std::cout <<(int) infos[currentIndex].monitorStates[0] << std::endl;\n" +
                        "\tif(blockId==switchBlockId)\n" +
                        "\t{\n" +
                        "\t\tinfos[currentIndex].blockId=blockId;\n" +
                        "\t\tinfos[currentIndex].taken=0;\n" +
                        "\t\tinfos[currentIndex].op=0;\n" +
                        "\t\tinfos[currentIndex].difOp=switchVar-caseVar;\n" +
                        "\t\tif(infos[currentIndex].difOp==0)\n" +
                        "\t\t\tinfos[currentIndex].taken=1;\n" +
                        "\t\t}\n" +
                        "\tcurrentIndex=currentIndex==1024?0:currentIndex+1;\n" +
                        "}\n");
               /* eventFuncs.append("void getRVCSwitchCaseInfo(int blockId,int64_t caseVar,int32_t event)\n" +
                        "{\n");
                        eventFuncs.append("printf(\"jinliale    Case!!\\n\");\n");
                        eventFuncs.append("std::cout << event << std::endl;\n");
                        eventFuncs.append( "\tif(blockId==switchBlockId)\n" +
                        "\t{\n" +
                        "\t\tinfos[currentIndex].blockId=blockId;\n" +
                        "\t\tinfos[currentIndex].taken=0;\n" +
                        "\t\tinfos[currentIndex].op=0;\n" +
                        "\t\tinfos[currentIndex].difOp=switchVar-caseVar;\n" +
                        "\t\tif(infos[currentIndex].difOp==0)\n"+
                        "\t\t\tinfos[currentIndex].taken=1;\n");
                eventFuncs.append("\t\t}\n");
                eventFuncs.append("\t\tif(__RV_stacks_inst==NULL)\n\t\treturn;\n");
                eventFuncs.append("\t\t\t for (int i = __RV_stacks_inst->current_index - 1; i >= 0; i--) {\n\t\t__RV_stack *stack = __RV_get(__RV_stacks_inst, i);\n\t\tif(stack==NULL)\n\t\tcontinue;\n\t\tint state = __RV_peek(stack);\n");
                eventFuncs.append("\tinfos[currentIndex].monitorStates[0]=state;\n");
                //eventFuncs.append("\tinfos[currentIndex].monitorStates[0]=__RVC_state;\n");
                //eventFuncs.append("\tcurrentIndex=currentIndex==1024?0:currentIndex+1;\n");
                eventFuncs.append("}\n");
                eventFuncs.append("\tcurrentIndex=currentIndex==1024?0:currentIndex+1;\n");
                eventFuncs.append("}\n");*/


         /*       eventFuncs.append("void \n" +
                        "getRVCConidtionInfo(int blockId,uint8_t taken,uint32_t op,int64_t lop,int64_t rop,int32_t event){\n");
//            eventFuncs.append("\tif(!initShmFlag)");
//            eventFuncs.append("\t\t initShm()");
                eventFuncs.append("printf(\"jinliale     Condition!!\\n\");\n");
                eventFuncs.append("std::cout << event << std::endl;\n");
                eventFuncs.append("  if(__RV_stacks_inst == NULL){\n" +
                        "        __RV_stacks_inst = __RV_new_RV_stacks(5);\n" +
                        "        __RV_init();\n" +
                        "    }\n");
                eventFuncs.append(" __RV_stacks* stacks = clone(__RV_stacks_inst);\n" +
                        "    if(event!=-1){\n" +
                        "         std::cout << event <<\"!=-1\"<< std::endl;\n"+
                        "        monitor2(event,stacks);\n" +
                        "        std::cout << event << std::endl;\n"+
                        "    }\n" +
                        "    infos[currentIndex].monitorStates[0]=getDis(stacks,flag);\n" +
                        "    std::cout <<(int)infos[currentIndex].monitorStates[0] << std::endl;\n"+
                        "    __RV_delete_RV_stacks(stacks);\n");
//                eventFuncs.append("if(event!=NULL){ \n" +
//                        "int i = 0;\n" +
//                        "        std::cout << \"Element \" << i << \": \" << *event << std::endl;\n"+
//                        "    while (event[i] != 0) {  // 假设 0 是结束标志\n" +
//                        "        std::cout << \"Element \" << i << \": \" << event[i] << std::endl;\n" +
//                        "        ++i;\n" +
//                        "    }\n" +
//                        "       }\n");
                eventFuncs.append("" +
                        "\tinfos[currentIndex].blockId=blockId;\n" +
                        "\tinfos[currentIndex].taken=taken;\n" +
                        "\tinfos[currentIndex].op=op;\n" +
                        "\tinfos[currentIndex].difOp=lop-rop;\n" );
                *//*eventFuncs.append("\t\tif(__RV_stacks_inst==NULL)\n\t\treturn;\n");
                eventFuncs.append("\t\t\t for (int i = __RV_stacks_inst->current_index - 1; i >= 0; i--) {\n\t\t__RV_stack *stack = __RV_get(__RV_stacks_inst, i);\n\t\tif(stack==NULL)\n\t\tcontinue;\n\t\t int state = __RV_peek(stack); \n");
                eventFuncs.append("\tinfos[currentIndex].monitorStates[0]= state;\n");
                eventFuncs.append("}\n");*//*
                eventFuncs.append("\tcurrentIndex=currentIndex==1024?0:currentIndex+1;\n");
                eventFuncs.append("}\n");*/
               /* eventFuncs.append("void getRVCConidtionInfo(int blockId,uint8_t taken,uint32_t op,int64_t lop,int64_t rop,int32_t event){\n" +
                        *//*"printf(\"jinliale     Condition!!\\n\");\n" +
                        "std::cout << event << std::endl;\n" +*//*
                        "    if(__RV_stacks_inst == NULL){\n" +
                        "        __RV_stacks_inst = __RV_new_RV_stacks(5);\n" +
                        "        __RV_init();\n" +
                        "    }\n" +
                        " __RV_stacks* stacks1 = clone(__RV_stacks_inst);\n" +
                        "    int before = getDis(stacks1,flag);\n" +
                        "    __RV_delete_RV_stacks(stacks1);\n" +
                        "    __RV_stacks* stacks2 = clone(__RV_stacks_inst);\n" +
                        "    if(event!=-1){\n" +
                       // "         std::cout << event <<\"!=-1\"<< std::endl;\n" +
                        "        monitor2(event,stacks2);\n" +
                        //"        std::cout << event << std::endl;\n" +
                        "    }\n" +
                        "    int after=getDis(stacks2,flag);\n" +
                        "    if(after>=before)\n" +
                        "    infos[currentIndex].disflag=0;\n"+
                        "        infos[currentIndex].monitorStates[0]=after;\n" +
                        "    std::cout <<(int) infos[currentIndex].monitorStates[0] << std::endl;\n" +
                        "    __RV_delete_RV_stacks(stacks2);\n" +
                        "\tinfos[currentIndex].blockId=blockId;\n" +
                        "\tinfos[currentIndex].taken=taken;\n" +
                        "\tinfos[currentIndex].op=op;\n" +
                        "\tinfos[currentIndex].difOp=lop-rop;\n" +
                        "\tcurrentIndex=currentIndex==1024?0:currentIndex+1;\n" +
                        "}\n");*/
                eventFuncs.append("void getRVCConidtionInfo(int blockId,uint8_t taken,uint32_t op,int64_t lop,int64_t rop,int32_t event){\n" +
                        /*"printf(\"jinliale     Condition!!\\n\");\n" +
                        "std::cout << event << std::endl;\n" +*/
                        "    if(__RV_stacks_inst == NULL){\n" +
                        "        __RV_stacks_inst = __RV_new_RV_stacks(5);\n" +
                        "        __RV_init();\n" +
                        "    }\n" +
                        /*" __RV_stacks* stacks1 = clone(__RV_stacks_inst);\n" +
                        "    int before = getDis(stacks1,flag);\n" +
                        "    __RV_delete_RV_stacks(stacks1);\n" +
                        "    __RV_stacks* stacks2 = clone(__RV_stacks_inst);\n" +
                        "    if(event!=-1){\n" +
                        // "         std::cout << event <<\"!=-1\"<< std::endl;\n" +
                        "        monitor2(event,stacks2);\n" +
                        //"        std::cout << event << std::endl;\n" +
                        "    }\n" +
                        "    int after=getDis(stacks2,flag);\n" +
                        "    if(after>=before)\n" +
                        "    infos[currentIndex].disflag=0;\n"+
                        "        infos[currentIndex].monitorStates[0]=after;\n" +
                        "    std::cout <<(int) infos[currentIndex].monitorStates[0] << std::endl;\n" +
                        "    __RV_delete_RV_stacks(stacks2);\n" +*/
                        "\tinfos[currentIndex].blockId=blockId;\n" +
                        "\tinfos[currentIndex].taken=taken;\n" +
                        "\tinfos[currentIndex].op=op;\n" +
                        "\tinfos[currentIndex].difOp=lop-rop;\n" +
                        "\tcurrentIndex=currentIndex==1024?0:currentIndex+1;\n" +
                        "}\n");



                eventFuncs.append("void \nRVC_dump(){\n");
                eventFuncs.append("if(__RV_stacks_inst == NULL){\n" +
                        "__RV_stacks_inst = __RV_new_RV_stacks(5);\n" +
                        " __RV_init();\n" +
                        "}\n" +
                        "__RV_stacks* stacks = clone(__RV_stacks_inst);\n"+
                        "monitor(0);\n");
                eventFuncs.append(condString);
                for (String category : cSpec.getHandlers().keySet()) {
                    if(flag==1) {
                        eventFuncs.append("if(" + rvcPrefix + specName + category
                                + "|| (!"+rvcPrefix + specName + "match"+"&&exitFlag))\n{\n");
                    }
//                    if(flag==1) {
//                        eventFuncs.append("if(" + rvcPrefix + specName + category
//                                +")\n{\n");
//                    }
                    else{
                        eventFuncs.append("if(" + rvcPrefix + specName + category
                                + ")\n{\n");
                    }
//                    else{
//                        eventFuncs.append("if(" + rvcPrefix + specName + category
//                               + "|| !"+rvcPrefix + specName + "fail"+")\n{\n");
//                   }
                    eventFuncs.append(cSpec.getHandlers().get(category)
                            .replaceAll("__RESET", resetName + "()\n"));
                    if (isAfl)
                        eventFuncs.append("\n\tisMatch=1;\n");
                    eventFuncs.append("\n}\n");
                }
                eventFuncs.append("\tint temp[5]={0};\n");
                eventFuncs.append("\ttemp[0]=isMatch;\n");
                eventFuncs.append("\ttemp[1]=1;\n");
                eventFuncs.append("\ttemp[2]=monitorSteps;\n");
                eventFuncs.append("\ttemp[4]=currentIndex;\n");
                eventFuncs.append("\ttemp[3]=2147483647;\n" +
                        "    \tif(isMatch){\n" +
                        "        \t\ttemp[3] = 0;\n" +
                        "    \t}\n" +
                        "\telse{\n"+
                        "\t\ttemp[3]=getDis(stacks,flag);\n"+
                        "\t}\n");

                       /* "    \telse {\n" +
                        "            \t\t\tprintf(\"__RV_stacks_inst->current_index:%d\\n\",__RV_stacks_inst->current_index);\n"+
                        "\t\tif(__RV_stacks_inst!=NULL)"+"{\n"+
                        "        \t\tfor (int i = __RV_stacks_inst->current_index - 1; i >= 0; i--) {\n" +
                        "               \t\tprintf(\"i:%d\\n\",i);\n "+
                        "            \t\t\t__RV_stack *stack = __RV_get(__RV_stacks_inst, i);\n" +
                        "            \t\t\t if(stack==NULL){ \n" +
                       // "                      printf(\" stack is NULL\\n\");                \n"+
                        "                      continue;}\n"+
                        "            \t\t\tint state = __RV_peek(stack);\n" +
                        "            \t\t\tprintf(\"state:%d\\n\",state);\n"+
                        "           \t\t\t if (state < 0)\n" +
                        "               \t\t\t continue;\n" +
                        "                \t\t\tprintf(\"__RV_dis[state]:%d\\n\",__RV_dis[state]);\n"+
                        "               \t\t\t if(__RV_dis[state] < temp[3])\n"+
                        "            \t\t\ttemp[3] = __RV_dis[state];\n" +
                        "        \t\t}\n" +
                        "    \t}\n}\n");*/
                eventFuncs.append("__RV_delete_RV_stacks(stacks);\n");
                eventFuncs.append("__RV_delete_RV_stacks(__RV_stacks_inst);\n");
                eventFuncs.append("printf(\"monitorSteps:%d\\n\",monitorSteps);\n");
                eventFuncs.append("printf(\"currentIndex:%d\\n\",currentIndex);\n");
                eventFuncs.append("printf(\"temp[0]:%d\\n\",temp[0]);\n");
                eventFuncs.append("printf(\"temp[2]:%d\\n\",temp[2]);\n");
                eventFuncs.append("printf(\"temp[4]:%d\\n\",temp[4]);\n");
                eventFuncs.append("printf(\"temp[3]:%d\\n\",temp[3]);\n");

                //eventFuncs.append("\t__RV_stack *stack = __RV_get(__RV_stacks_inst, 0);\n\tint state = __RV_peek(stack);\n\tif(state<0) \n\ttemp[3]=0;\n\ttemp[3]=__RV_dis[state];\n");
                //eventFuncs.append("\t\ttemp[3]+="+String.valueOf(finalState)+"-"+"(__RVC_state>0?__RVC_state:0);\n");

//        eventFuncs.append("\twrite(AFL_SERVER,temp,16);\n");
//        eventFuncs.append("\tclose(AFL_SERVER);\n");
//                eventFuncs.append(
//                        "    int shmid;\n" +
//                                "    key_t key;\n" +
//                                "    cdInfo *shmaddr;\n" +
//                                "    key = ftok(\".\", 'V');\n" +
//                                "    shmid = shmget(key, sizeof(cdInfo)*1024+sizeof(int)*5, 0666);\n" +
//                                "    if (shmid == -1) {\n" +
//                                "        return;\n" +
//                                "    }\n" +
//                                "     shmaddr =(cdInfo *)(&((int *)shmat(shmid, NULL, 0))[5]);\n" +
//                                "    if (shmaddr == (cdInfo *)-1) {\n" +
//                                "        perror(\"shmat\");\n" +
//                                "        exit(1);\n" +
//                                "    }\n" +
//                                "\n" +
//                                "    memcpy(shmaddr,infos , sizeof(cdInfo)*1024);\n" +
//                                "    int * intshmaddr = (int *)shmat(shmid, NULL, 0);\n" +
//                                "    memcpy(intshmaddr,temp , sizeof(int)*5);\n" +
//                                "    if (shmdt(shmaddr) == -1) {\n" +
//                                "        perror(\"shmdt\");\n" +
//                                "        exit(1);\n" +
//                                "    }\n");
//                eventFuncs.append("\ttemp[2]=monitorSteps+100;\n");
//                eventFuncs.append("\ttemp[4]=currentIndex+101;\n");

                eventFuncs.append("int shmid;\n" +
                        "key_t key;\n" +
                        "cdInfo *shmaddr;\n" +
                        "int *intshmaddr;\n" +
                        "\n" +
                        "key = ftok(\".\", 'V');\n" +
                        "shmid = shmget(key, sizeof(cdInfo) * 1024 + sizeof(int) * 5, IPC_CREAT|0666);\n" +
                        "if (shmid == -1) {\n" +
                        "    perror(\"shmget\");\n" +
                        "    return;\n" +
                        "}\n" +
                        "\n" +
                        "intshmaddr = (int *)shmat(shmid, NULL, 0);\n" +
                        "if (intshmaddr == (void *)-1) {\n" +
                        "    perror(\"shmat\");\n" +
                        "    exit(1);\n" +
                        "}\n" +
                        "\n" +
                        "memcpy(intshmaddr, temp, sizeof(int) * 5);\n" +
                        "shmaddr = (cdInfo *)(&intshmaddr[5]);\n" +
                        "memcpy(shmaddr, infos, sizeof(cdInfo) * 1024);\n" +
                        "\n" +
                        "if (shmdt(intshmaddr) == -1) {\n" +
                        "    perror(\"shmdt\");\n" +
                        "    exit(1);\n" +
                        "}\n");
                eventFuncs.append("}\n");
            }
            //eventFuncs.append("");
            addStateDeclaration(result,stateDecl);
            result.setProperty("header declarations", headerDecs.toString());
            result.setProperty("event functions", eventFuncs.toString());

            return result;
        }
        static private void addStateDeclaration(Properties p,StringBuilder stateDecl) {
            //stateDecl.append("static int __RVC_state = 0;\n");
            p.setProperty("state declaration", p.get("state declaration").toString()+stateDecl.toString());
        }

        private Properties getParametricMonitorCode(LogicRepositoryType logicOutput, boolean isSync,boolean isAfl)
                throws RVMException {

            String rvcPrefix = "__RVC_";
            Properties result = new Properties();

            String monitor = logicOutput.getProperty().getFormula();
            String specName = logicOutput.getSpecName() + "_";
            String constSpecName = specName.toUpperCase();

            result.setProperty("rvcPrefix", rvcPrefix);
            result.setProperty("specName", specName);
            result.setProperty("constSpecName", constSpecName);

            CFG g = null;
            try {
                g = CFGParser.parse(new ByteArrayInputStream(monitor.getBytes()))
                        .getCFG();
            } catch (Exception e) {
                System.out.println(e.getMessage());
                throw new RVMException("CCFG Shell cannot parse CFG formula");
            }

            if (g == null)
                throw new RVMException("CCFG Shell cannot parse CFG formula");
            g.simplify();

            List<String> monitoredEvents;
            monitoredEvents = allEvents;
            Map<String, String> constEventNames = new HashMap<String, String>();

            for (String event : monitoredEvents) {
                String constEventName = rvcPrefix + constSpecName
                        + event.toUpperCase();
                constEventNames.put(event, constEventName);
            }

            // NB EOF will always be 0
            Map<String, Integer> tsmap = new HashMap<String, Integer>();
            int tnum = 1;

            for (String event : monitoredEvents) {
                tsmap.put(event, new Integer(tnum));

                tnum++;
            }

            HashMap<Terminal, Integer> tmap = new HashMap<Terminal, Integer>();
            for (String event : monitoredEvents) {
                tmap.put(new Terminal(event), tsmap.get(event));
            }

            LR lr = new LR(g, tmap);

            if (!(tmap.keySet().containsAll(g.terminals())))
                throw new RVMException(
                        "Terminals in CFG differ from declared events");

            // result.put("monitored events", monitoredEventsStr);
            HashSet<String> cats = new HashSet<String>();
            for (String category : logicOutput.getCategories().split("\\s+")) {
                cats.add(category);
            }
            String lp = this.cSpec.getlParameter();
            String lpn = lp.substring(1, lp.length() - 1);
            String[] maxparameters = lpn.split(", ");
            int par_num = maxparameters.length;
            //String lp = "(void* key)";
            String s=addParametricStateDeclaration(result, cats, lp, isSync,isAfl);
            //addParametricStateDeclaration(result, cats, lp, isSync);
            int flag=0;
            for (String category : cSpec.getHandlers().keySet()){
                if(category.equals("fail")){
                    flag=1;
                }
            }
                result.setProperty("state declaration", FileUtils.extractFileFromJar(this, "int_stackp.h")
                    + GLRGen.cstate(lr,2,flag) + "\n"+s);

            String resetName = rvcPrefix + specName + "reset";

            result.setProperty("reset", "void\n" + resetName + "(__RV_monitor* pM,__RV_stacks *__RV_stacks_inst){\n" + GLRGen.creset(lr) + "if(pM != NULL)\n{\npM -> RVC_state = 0;\npM -> Trace.clear();\npM ->__RV_cat = 1;\n}\n"+"}\n"
                    + "void\n __RV_init(__RV_stacks *__RV_stacks_inst){\n" + GLRGen.cinit(lr)
                    + "}\n");

            if(parametric){
                result.setProperty("monitoring body", FileUtils.extractFileFromJar(this, "monitorp.h"));
            }
            else{
                result.setProperty("monitoring body", FileUtils.extractFileFromJar(this, "monitor.h"));
            }

            String catString = "int " + rvcPrefix + specName + "match = 0;\n"
                    + "int " + rvcPrefix + specName + "fail = 0;\n";

            String condString = "\tmonitor->"+rvcPrefix + specName + "match = monitor->__RV_cat == 0;\n"
                    + "\tmonitor->"+rvcPrefix + specName + "fail = monitor->__RV_cat == 2;\n";

            //result.setProperty("categories", catString);

            // result.put("match condition", "__RV_cat == 0\n");
            // result.put("fail condition", "__RV_cat == 2\n");

            // result.put("nonfail condition", "__RV_cat != 2\n");
            Gson gson = new Gson();
            LinkedHashMap<String,String> configArray=new LinkedHashMap<String,String>();
            int indexEvent=1;
            for (String event : cSpec.getEvents().keySet()) {
                configArray.put(rvcPrefix + specName + event,String.valueOf(indexEvent));
                indexEvent++;
            }
            StringBuilder configString = new StringBuilder();
            configString.append("{\n");
            configString.append("\"iscfg\":"+gson.toJson(1)+",\n");
            configString.append("\"event list\":"+gson.toJson(configArray)+",\n");
            configArray.clear();
            String value=lr.disString(flag);
            value =value .substring(value.indexOf('{'),value .indexOf('}')+1);
            configArray.put("Distance",value);
            configString.append("\"Distance\":"+gson.toJson(configArray)+"\n");


           /* for (String event : cSpec.getEvents().keySet()) {
                String value=eventArrays.get(event);
                value=value.substring(value.indexOf('{'),value.indexOf('}')+1);
                configArray.put(rvcPrefix + specName + event,value);
            }
            configString.append("\"state list\":"+gson.toJson(configArray)+",\n");*/
            configString.append("}");
            configArray.clear();
           /* configString.append("{\n");//config.json
            configString.append("\"event list\":{");
            for (String eventName : monitoredEvents) {
                String funcDecl = rvcPrefix + specName + eventName;
                configString.append("\""+funcDecl+"\":");
                configString.append("\""+tsmap.get(eventName)+"\",");

            }
            configString.append("},\n");
            configString.append("}\n");*/
            result.setProperty("config",configString.toString());

            StringBuilder headerDecs = new StringBuilder();
            StringBuilder eventFuncs = new StringBuilder();
            if(isAfl)
            {
                eventFuncs.append("" +
                        "void signal_handler(int signum) {\n" +
                        "    if (signum == SIGTERM) {\n" +
                        "        printf(\"Terminal fault occurred\\n\");\n" +
                        "        RVC_dump();\n" +
                        "        exit(signum); \n" +
                        "    }\n" +
                        "}\n" +
                        "int exitFlag=0;\n");
            }

            headerDecs.append("void\n");
            headerDecs.append(resetName + "(void);\n");
            if(!isAfl) {
                headerDecs.append("void\n");
                headerDecs.append(resetName + "(void);\n");

                headerDecs.append("void\n" +
                        " RVC_dump();");
                eventFuncs.append("void\nRVC_dump(){\n");
                eventFuncs.append("if(key_map==NULL)\n\treturn;\n");
                eventFuncs.append("\tfor (auto it = key_map->begin(); it != key_map->end(); ++it) {\n" +
                        "        \tvoid* key = it->first;\ngetMonitors(key,&results,false);\n");
                eventFuncs.append("\tif(results.empty()){\n");
                eventFuncs.append("\t\tcontinue;\n}\n");

                eventFuncs.append("\tfor(auto monitor:results){\n");
                eventFuncs.append("\t\t\tmonitorSteps++;\n");

                eventFuncs.append("\tif(monitor->__RV_stacks_inst == NULL){\n");
                eventFuncs.append("\tmonitor->__RV_stacks_inst = __RV_new_RV_stacks(5);\n\t __RV_init(monitor->__RV_stacks_inst);\n}\n");
                eventFuncs.append("\tint old_state2 = monitor->__RV_cat;\n");
                eventFuncs.append("\tMonitor(" + "0" +", monitor"+");\n");
                // eventFuncs.append("\t\t\tif(old_state2!=monitor->__RV_cat) {\n");
                // eventFuncs.append("\t\t\t}\n");
                eventFuncs.append(condString);
                for (String category : cSpec.getHandlers().keySet()) {
                    if(flag==1){
                        eventFuncs.append("if(monitor->" + rvcPrefix + specName + category
                                + "|| !monitor->" + rvcPrefix + specName + "match)\n{\n");
                    }
                    else {
                        eventFuncs.append("if(monitor->" + rvcPrefix + specName + category
                                + ")\n{\n");
                    }
                    eventFuncs.append(cSpec.getHandlers().get(category)
                            .replaceAll("__RESET", "\tprintOut(monitor);\n\t"+resetName + "(monitor,monitor->__RV_stacks_inst)\n"));
                    eventFuncs.append("}\n");
                }
                eventFuncs.append("}\n}\n}\n\n");
            }

            for (String eventName : monitoredEvents) {
                boolean isCreationEvent = false;
                String[] create_event = logicOutput.getCreationEvents().split(" ");
                for (int i = 0; i < create_event.length; i++) {
                    if (create_event[i].equals(eventName))//create event
                    {
                        isCreationEvent = true;
                        break;
                    }
                }

                headerDecs.append("void\n");
                eventFuncs.append("void\n");
               /* String funcDecl = rvcPrefix + specName + eventName
                        + cSpec.getParameters().get(eventName);*/
                String funcDecl = rvcPrefix + specName + eventName
                        + cSpec.getParameters().get(eventName).substring(0, cSpec.getParameters().get(eventName).length() - 1) + ",char* loc)";
                headerDecs.append(funcDecl + ";\n");
                eventFuncs.append(funcDecl + "\n");
                eventFuncs.append("{\n");
                eventFuncs.append(cSpec.getEvents().get(eventName).getAction() + "\n");

                //eventFuncs.append("if(loc==NULL||key==NULL)\n { \nreturn;\n}");
                eventFuncs.append("\tif(loc==NULL");
                String par = cSpec.getParameters().get(eventName);
                par = par.substring(1, par.length() - 1);
                String[] pars = par.split(", ");
                int num = pars.length;// parameter number
                for (int i = 0; i < num; i++) {
                    String[] par2 = pars[i].split(" ");
                    String symbol2 = par2[0].substring(par2[0].length() - 1);
                    if (symbol2.equals("&")) {
                        continue;
                    } else
                        eventFuncs.append("||" + par2[1] + "==NULL");
                }
                eventFuncs.append(")\n\t{\n\t\treturn;\n\t}\n");

                //getMonitors(key,&results,false);
                int hasnum;
                hasnum = 0;
                // one par no do
                if (!isCreationEvent) {
                    if(isAfl) {
                        eventFuncs.append("" +
                                "\tif(!exitFlag)\n" +
                                "\t{\n" +
                                "\tsignal(SIGTERM, signal_handler);\n" +
                                "\texitFlag=1;\n" +
                                "\t}\n");
                    }
                    if (par_num > 1) {
                        eventFuncs.append("\tgetMonitors(");
                        for (int i = 0; i < par_num; i++) {
                            String[] par2 = maxparameters[i].split(" ");
                            String symbol2 = par2[0].substring(par2[0].length() - 1);
                            if (hasnum >= num) {
                                eventFuncs.append("NULL,");
                                continue;
                            }
                            for (int j = hasnum; j < num; j++) {
                                if (pars[j].split(" ")[1].equals(par2[1])) {

                                    if (symbol2.equals("&")) {
                                        eventFuncs.append("&" + par2[1] + ",");
                                    } else {
                                        eventFuncs.append(par2[1] + ",");
                                    }
                                    hasnum++;
                                    break;
                                } else {
                                    eventFuncs.append("NULL,");
                                    break;
                                }
                            }
                        }
                        eventFuncs.append("&results,true);\n");
                        eventFuncs.append("\tif(!results.empty()){\n");
                        eventFuncs.append("\t\ttry_to_clone(");
                        hasnum = 0;
                        for (int i = 0; i < par_num; i++) {
                            String[] par2 = maxparameters[i].split(" ");
                            String symbol2 = par2[0].substring(par2[0].length() - 1);
                            if (hasnum >= num) {
                                eventFuncs.append("NULL,");
                                continue;
                            }
                            for (int j = hasnum; j < num; j++) {
                                if (pars[j].split(" ")[1].equals(par2[1])) {

                                    if (symbol2.equals("&")) {
                                        eventFuncs.append("&" + par2[1] + ",");
                                    } else {
                                        eventFuncs.append(par2[1] + ",");
                                    }
                                    hasnum++;
                                    break;
                                } else {
                                    eventFuncs.append("NULL,");
                                    break;
                                }
                            }
                        }
                        eventFuncs.append("&results);\n\t}\n");
                        eventFuncs.append("\tresults.clear();\n");
                    }
                    eventFuncs.append("\tgetMonitors(");
                    hasnum = 0;
                    for (int i = 0; i < par_num; i++) {//ALL PAR
                        String[] par2 = maxparameters[i].split(" ");
                        String symbol2 = par2[0].substring(par2[0].length() - 1);
                        if (hasnum >= num) {
                            eventFuncs.append("NULL,");
                            continue;
                        }
                        for (int j = hasnum; j < num; j++) {//EVENT PAR
                            if (pars[j].split(" ")[1].equals(par2[1])) {

                                if (symbol2.equals("&")) {
                                    eventFuncs.append("&" + par2[1] + ",");
                                } else {
                                    eventFuncs.append(par2[1] + ",");
                                }
                                hasnum++;
                                break;
                            } else {
                                eventFuncs.append("NULL,");
                                break;
                            }
                        }
                    }
                    eventFuncs.append("&results,false);\n");
                    //eventFuncs.append("std::cout<<\"get monitors cc!\"<<std::endl;\n");
                }
                else//createevent
                {
                    if(isAfl) {
                        eventFuncs.append("" +
                                "\tif(!exitFlag)\n" +
                                "\t{\n" +
                                "\tsignal(SIGTERM, signal_handler);\n" +
                                "\texitFlag=1;\n" +
                                "\t}\n");
                    }
                    eventFuncs.append("\tgetMonitors(");
                    hasnum = 0;
                    for (int i = 0; i < par_num; i++) {
                        String[] par2 = maxparameters[i].split(" ");
                        String symbol2 = par2[0].substring(par2[0].length() - 1);
                        if (hasnum >= num) {
                            eventFuncs.append("NULL,");
                            continue;
                        }
                        for (int j = hasnum; j < num; j++) {
                            if (pars[j].split(" ")[1].equals(par2[1])) {

                                if (symbol2.equals("&")) {
                                    eventFuncs.append("&" + par2[1] + ",");
                                } else {
                                    eventFuncs.append(par2[1] + ",");
                                }
                                hasnum++;
                                break;
                            } else {
                                eventFuncs.append("NULL,");
                                break;
                            }
                        }
                    }
                    eventFuncs.append("&results,false);\n");
                    eventFuncs.append("\tif(results.empty()){\n");
                    eventFuncs.append("\t\tdefineNew(");
                    hasnum = 0;
                    for (int i = 0; i < par_num - 1; i++) {
                        String[] par2 = maxparameters[i].split(" ");
                        String symbol2 = par2[0].substring(par2[0].length() - 1);
                        if (hasnum >= num) {
                            eventFuncs.append("NULL,");
                            continue;
                        }
                        for (int j = hasnum; j < num; j++) {
                            if (pars[j].split(" ")[1].equals(par2[1])) {

                                if (symbol2.equals("&")) {
                                    eventFuncs.append("&" + par2[1] + ",");
                                } else {
                                    eventFuncs.append(par2[1] + ",");
                                }
                                hasnum++;
                                break;
                            } else {
                                eventFuncs.append("NULL,");
                                break;
                            }
                        }
                    }
                    String[] par3 = maxparameters[par_num - 1].split(" ");
                    String symbol3 = par3[0].substring(par3[0].length() - 1);
                    if (hasnum >= num)
                        eventFuncs.append("NULL);\n");
                    else {
                        for (int j = hasnum; j < num; j++) {
                            if (par3[1].equals(pars[j].split(" ")[1])) {
                                if (symbol3.equals("&")) {
                                    eventFuncs.append("&" + par3[1] + ");\n");
                                } else {
                                    eventFuncs.append(par3[1] + ");\n");
                                }
                                hasnum++;
                                break;

                            } else {
                                eventFuncs.append("NULL);\n");
                                break;
                            }
                        }

                    }

                    eventFuncs.append("\t\tgetMonitors(");
                    hasnum = 0;
                    for (int i = 0; i < par_num; i++) {
                        String[] par2 = maxparameters[i].split(" ");
                        String symbol2 = par2[0].substring(par2[0].length() - 1);
                        if (hasnum >= num) {
                            eventFuncs.append("NULL,");
                            continue;
                        }
                        for (int j = hasnum; j < num; j++) {
                            if (pars[j].split(" ")[1].equals(par2[1])) {

                                if (symbol2.equals("&")) {
                                    eventFuncs.append("&" + par2[1] + ",");
                                } else {
                                    eventFuncs.append(par2[1] + ",");
                                }
                                hasnum++;
                                break;
                            } else {
                                eventFuncs.append("NULL,");
                                break;
                            }
                        }
                    }
                    eventFuncs.append("&results,false);\n\t}\n");
                }
/*                eventFuncs.append(" if(results.empty()){\n" +
                        "        defineNew(key);\n" +
                        "        getMonitors(key,&results,false);\n" +
                        "    }");*/
                eventFuncs.append("\tif(results.empty()){\n");
                eventFuncs.append("\t\treturn;\n}\n");

                eventFuncs.append("\tfor(auto monitor:results){\n");
                eventFuncs.append("\t\t\tmonitorSteps++;\n");

                eventFuncs.append("\tif(monitor->__RV_stacks_inst == NULL){\n");
                eventFuncs.append("\tmonitor->__RV_stacks_inst = __RV_new_RV_stacks(5);\n\t __RV_init(monitor->__RV_stacks_inst);\n}\n");
                eventFuncs.append("\tint old_state2 = monitor->__RV_cat;\n");
                eventFuncs.append("\tMonitor(" + tsmap.get(eventName) +", monitor"+");\n");
               // eventFuncs.append("\t\t\tif(old_state2!=monitor->__RV_cat) {\n");
                eventFuncs.append("\tstd::string eventname=\"" + eventName + "\";\n");
                eventFuncs.append("\tmonitor->Trace.push_back(std::move(std::pair<std::string ,char*>(eventname,loc)));\n");
               // eventFuncs.append("\t\t\t}\n");
                eventFuncs.append(condString);
                for (String category : cSpec.getHandlers().keySet()) {
                    eventFuncs.append("if(monitor->" + rvcPrefix + specName + category
                            + ")\n{\n");
                    eventFuncs.append(cSpec.getHandlers().get(category)
                            .replaceAll("__RESET", "\tprintOut(monitor);\n\t"+resetName + "(monitor,monitor->__RV_stacks_inst)\n"));
                    eventFuncs.append("}\n");
                }
                eventFuncs.append("}\n}\n\n");
            }
            if(isAfl) {
                eventFuncs.append("typedef struct conditionInfo\n" +
                        "{\n" +
                        "int blockId=0;\n" +
                        "uint8_t taken=0;\n" +
                        "uint8_t currentMonitors=0;\n"+
                        "uint8_t monitorStates[64]={0};\n"+
                        "uint32_t op=0;\n" +
                        "double difOp=0;\n" +
                        "} cdInfo;\n");

                eventFuncs.append("static cdInfo infos[1024];\n");
                eventFuncs.append("static int currentIndex=0;\n");
                eventFuncs.append("static int switchBlockId=0;\n");
                eventFuncs.append("static int switchVar=0;\n");
                eventFuncs.append(
                        "cdInfo *shmaddr;\n" +
                                "int * intshmaddr;\n");
                eventFuncs.append("int initShmFlag=0;\n");
                eventFuncs.append("void getRVCSwitchCondInfo(int blockId,int64_t condVar)\n" +
                        "{\n" +
                        "\tswitchBlockId=blockId;\n" +
                        "\tswitchVar=condVar;\n" +
                        "}\n");
                eventFuncs.append("void getRVCSwitchCaseInfo(int blockId,int64_t caseVar,int32_t event)\n" +
                        "{\n" +
                        "\tif(blockId==switchBlockId)\n" +
                        "\t{\n" +
                        "\t\tinfos[currentIndex].blockId=blockId;\n" +
                        "\t\tinfos[currentIndex].taken=0;\n" +
                        "\t\tinfos[currentIndex].op=0;\n" +
                        "\t\tinfos[currentIndex].difOp=switchVar-caseVar;\n" +
                        "\t\tif(infos[currentIndex].difOp==0)\n"+
                        "\t\t\tinfos[currentIndex].taken=1;\n");
                eventFuncs.append("\tif("+maxparameters[0].split(" ")[1]+"_map==NULL)\n");
                eventFuncs.append("\t\treturn;\n");
                eventFuncs.append("\tfor(auto node:*" + maxparameters[0].split(" ")[1] + "_map){\n"+
                        "\t\tfor(auto monitor:*(node.second)){\n" +
                       // "\t\t\tinfos[currentIndex].monitorStates[infos[currentIndex].currentMonitors]=monitor->RVC_state;\n" +
                                " for (int i = monitor->__RV_stacks_inst->current_index - 1; i >= 0; i--) {\n"+
                        "\t\t\t__RV_stack *stack = __RV_get(monitor->__RV_stacks_inst, i);\n"+
                        "\t\t\tif(stack==NULL)\ncontinue;\n int state = __RV_peek(stack);\n"+
                                "\t\t\tinfos[currentIndex].monitorStates[infos[currentIndex].currentMonitors]=state;\n"+
                        "\t\t\tinfos[currentIndex].currentMonitors=infos[currentIndex].currentMonitors==63?0:infos[currentIndex].currentMonitors+1;\n" +
                        "\t\t}}\n" +
                        "\t}\n" +
                        "}\n"+
                        "\t\tcurrentIndex=currentIndex==1024?0:currentIndex+1;\n" +
                        "}\n");


                eventFuncs.append("void getRVCConidtionInfo(int blockId,uint8_t taken,uint32_t op,int64_t lop,int64_t rop,int32_t event){\n");
//            eventFuncs.append("\tif(!initShmFlag)");
//            eventFuncs.append("\t\t initShm()");
                eventFuncs.append("\tif("+maxparameters[0].split(" ")[1]+"_map==NULL)\n");
                eventFuncs.append("\t\treturn;\n");
                eventFuncs.append("" +
                        "\tinfos[currentIndex].blockId=blockId;\n" +
                        "\tinfos[currentIndex].taken=taken;\n" +
                        "\tinfos[currentIndex].op=op;\n" +
                        "\tinfos[currentIndex].difOp=lop-rop;\n" );
                eventFuncs.append("\tfor(auto node:*" + maxparameters[0].split(" ")[1] + "_map){\n"+
                        "\tfor(auto monitor:*(node.second)){\n" +
                        //"\t\tinfos[currentIndex].monitorStates[infos[currentIndex].currentMonitors]=monitor->RVC_state;\n" +
                        " for (int i = monitor->__RV_stacks_inst->current_index - 1; i >= 0; i--) {\n"+
                        "\t\t\t__RV_stack *stack = __RV_get(monitor->__RV_stacks_inst, i);\n"+
                        "            \t\t\t if(stack==NULL) \ncontinue;\n"+
                        "\t\t\t int state = __RV_peek(stack);\n"+
                        "\t\t\tinfos[currentIndex].monitorStates[infos[currentIndex].currentMonitors]=state;\n"+
                        "\t\tinfos[currentIndex].currentMonitors=infos[currentIndex].currentMonitors==63?0:infos[currentIndex].currentMonitors+1;\n" +
                        "\t\t}\n}\n");
                eventFuncs.append(" }\ncurrentIndex=currentIndex==1024?0:currentIndex+1;\n}\n");
                eventFuncs.append("void \nRVC_dump(){\n");
                eventFuncs.append("if(key_map==NULL)\n\treturn;\n");
                eventFuncs.append("\tfor (auto it = key_map->begin(); it != key_map->end(); ++it) {\n" +
                        "        \tvoid* key = it->first;\ngetMonitors(key,&results,false);\n");
                eventFuncs.append("\tif(results.empty()){\n");
                eventFuncs.append("\t\tcontinue;\n}\n");

                eventFuncs.append("\tfor(auto monitor:results){\n");
                eventFuncs.append("\t\t\tmonitorSteps++;\n");

                eventFuncs.append("\tif(monitor->__RV_stacks_inst == NULL){\n");
                eventFuncs.append("\tmonitor->__RV_stacks_inst = __RV_new_RV_stacks(5);\n\t __RV_init(monitor->__RV_stacks_inst);\n}\n");
                eventFuncs.append("\tint old_state2 = monitor->__RV_cat;\n");
                eventFuncs.append("\tMonitor(" + "0" +", monitor"+");\n");
                // eventFuncs.append("\t\t\tif(old_state2!=monitor->__RV_cat) {\n");
                // eventFuncs.append("\t\t\t}\n");
                eventFuncs.append(condString);
                for (String category : cSpec.getHandlers().keySet()) {
                    if(flag==1){
                        eventFuncs.append("if(monitor->" + rvcPrefix + specName + category
                                + "|| !monitor->" + rvcPrefix + specName + "match)\n{\n");
                    }
                    else {
                        eventFuncs.append("if(monitor->" + rvcPrefix + specName + category
                                + ")\n{\n");
                    }
                    eventFuncs.append(cSpec.getHandlers().get(category)
                            .replaceAll("__RESET", "\tprintOut(monitor);\n\t"+resetName + "(monitor,monitor->__RV_stacks_inst)\n"));
                    eventFuncs.append("}\n");
                }
                eventFuncs.append("}\n}\n");
                eventFuncs.append("\tint temp[5]={0};\n");
                eventFuncs.append("\ttemp[0]=isMatch;\n");
                eventFuncs.append("\ttemp[1]=monitorNums;\n");
                eventFuncs.append("\ttemp[2]=monitorSteps;\n");
                eventFuncs.append("\ttemp[4]=currentIndex;\n");
                eventFuncs.append("\tif("+maxparameters[0].split(" ")[1]+"_map==NULL)\n");
                eventFuncs.append("\t\treturn;\n");
              //  eventFuncs.append("\tfor(auto node:*" + maxparameters[0].split(" ")[1] + "_map){\n");
             //   eventFuncs.append("\tfor(auto monitor:*(node.second)){\n");
              //  eventFuncs.append("\t__RV_stack *stack = __RV_get(monitor->__RV_stacks_inst, 0);\n\tint state = __RV_peek(stack);\n\tif(state<0)\n \ttemp[3]=0; \n\ttemp[3]=__RV_dis[state];\n");
                //eventFuncs.append("\ttemp[3]=5;");
                // eventFuncs.append("\t\ttemp[3]+="+String.valueOf(finalState)+"-"+"(monitor->RVC_state>0?monitor->RVC_state:0);\n");/// todo finalStae-RVC_state
                //eventFuncs.append("\t\tstd::cout<<temp[currentIndex]<<\" \";\n");
               // eventFuncs.append("\t\t}}\n");
//        eventFuncs.append("\twrite(AFL_SERVER,temp,16);\n");
//        eventFuncs.append("\tclose(AFL_SERVER);\n");
                eventFuncs.append("  temp[3]=2147483647;\n" +
                        "            for (auto node: *key_map) {\n" +
                        "                for (auto monitor: *(node.second)) {\n" +
                        "                    for (int i = monitor->__RV_stacks_inst->current_index - 1; i >= 0; i--) {\n" +
                        "                    if (monitor->__RV_cat != 1) {\n" +
                        "                        temp[3] = 0;\n" +
                        "                    } else {\n" +
                        "                        __RV_stack *stack = __RV_get(monitor->__RV_stacks_inst, i);\n" +
                        "                        if(stack==NULL) \n\t\t\tcontinue;\n"+
                        "                        int state = __RV_peek(stack);\n" +
                        "                        if (state < 0)\n" +
                        "                           continue;\n" +
                        "                       if(__RV_dis[state]<temp[3])\n"+
                        "                        temp[3] = __RV_dis[state];\n" +
                        "                    }\n" +
                        "                }\n" +
                        "            }\n" +
                        "        }\n");
//                eventFuncs.append(
//                        "    int shmid;\n" +
//                                "    key_t key;\n" +
//                                "    cdInfo *shmaddr;\n" +
//                                "    key = ftok(\".\", 'V');\n" +
//                                "    shmid = shmget(key, sizeof(cdInfo)*1024+sizeof(int)*5, 0666);\n" +
//                                "    if (shmid == -1) {\n" +
//                                "        return;\n" +
//                                "    }\n" +
//                                "     shmaddr =(cdInfo *)(&((int *)shmat(shmid, NULL, 0))[5]);\n" +
//                                "    if (shmaddr == (cdInfo *)-1) {\n" +
//                                "        perror(\"shmat\");\n" +
//                                "        exit(1);\n" +
//                                "    }\n" +
//                                "\n" +
//                                "    memcpy(shmaddr,infos , sizeof(cdInfo)*1024);\n" +
//                                "    int * intshmaddr = (int *)shmat(shmid, NULL, 0);\n" +
//                                "    memcpy(intshmaddr,temp , sizeof(int)*5);\n" +
//                                "    if (shmdt(shmaddr) == -1) {\n" +
//                                "        perror(\"shmdt\");\n" +
//                                "        exit(1);\n" +
//                                "    }");
                eventFuncs.append("int shmid;\n" +
                        "key_t key;\n" +
                        "cdInfo *shmaddr;\n" +
                        "int *intshmaddr;\n" +
                        "\n" +
                        "key = ftok(\".\", 'V');\n" +
                        "shmid = shmget(key, sizeof(cdInfo) * 1024 + sizeof(int) * 5, IPC_CREAT|0666);\n" +
                        "if (shmid == -1) {\n" +
                        "    perror(\"shmget\");\n" +
                        "    return;\n" +
                        "}\n" +
                        "\n" +
                        "intshmaddr = (int *)shmat(shmid, NULL, 0);\n" +
                        "if (intshmaddr == (void *)-1) {\n" +
                        "    perror(\"shmat\");\n" +
                        "    exit(1);\n" +
                        "}\n" +
                        "\n" +
                        "shmaddr = (cdInfo *)(&intshmaddr[5]);\n" +
                        "memcpy(shmaddr, infos, sizeof(cdInfo) * 1024);\n" +
                        "memcpy(intshmaddr, temp, sizeof(int) * 5);\n" +
                        "\n" +
                        "if (shmdt(intshmaddr) == -1) {\n" +
                        "    perror(\"shmdt\");\n" +
                        "    exit(1);\n" +
                        "}\n");
                eventFuncs.append("}\n");
            }

            result.setProperty("header declarations", headerDecs.toString());
            result.setProperty("event functions", eventFuncs.toString());

            return result;
        }
        private String addParametricStateDeclaration(Properties p,
                                                   HashSet<String> cats, String lp, boolean isSync,boolean isAfl) {
            String specName = (String) p.getProperty("specName");
            String rvcPrefix = (String) p.getProperty("rvcPrefix");

            //monitor
            String ret = "";
           /* ret+="#include<stdbool.h>\n";*/
            ret+="#define AFL_SERVER 19\n";
            ret += "typedef struct monitor{\n\tint RVC_state=0;\n\tstd::vector<std::pair<std::string,char*>> Trace;\n\tbool isComplete=false;" +
                    "\n";
            for (String cat : cats) {
                ret += "\tint __RVC_" + specName + cat + "=0;\n";
                if(cats.size()==1){
                    if(cat.equals("fail")){
                        ret += "\tint __RVC_" + specName + "match" + "=0;\n";
                    }
                    else if(cat.equals("match")){
                        ret += "\tint __RVC_" + specName + "fail" + "=0;\n";
                    }
                    else{
                        ret += "\tint __RVC_" + specName + "match" + "=0;\n";
                        ret += "\tint __RVC_" + specName + "fail" + "=0;\n";
                    }
                }
            }
            lp = lp.substring(1, lp.length() - 1);
            String[] par = lp.split(", ");
            int num = par.length;// parameter number
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                String symbol = par2[0].substring(par2[0].length() - 1);
                if (symbol.equals("*")) {
                    ret += "\t" + par2[0] + " " + par2[1] + "=NULL;\n";

                } else if (symbol.equals("&"))
                    ret += "\t" + par2[0].substring(0, par2[0].length() - 1) + "* " + par2[1] + "=NULL;\n";
            }
            ret+="\t__RV_stacks *__RV_stacks_inst = NULL;\n";
            ret+="\tint __RV_cat=1;\n";
            if (this.cSpec.getDeclarations().length() > 0)
                ret += this.cSpec.getDeclarations();
            ret += "} __RV_monitor;\n" + "\n";
            //ret+="std::ofstream out(\"report.txt\",std::ios::app);\n";
            ret+="int isMatch=0;\n";
            ret+="int monitorNums=0;\n";
            ret+="int monitorSteps=0;\n";
            ret+="bool printFirst=true;\n";
            //keyhash and equal
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += "struct " + par2[1] + "_KeyHash {\n\tstd::size_t operator()(const ";
                String symbol = par2[0].substring(par2[0].length() - 1);
                if (symbol.equals("*"))
                    ret += par2[0] + " ptr) const {\n\t\treturn reinterpret_cast<size_t>(ptr);\n\t}\n};\n";
                else if (symbol.equals("&"))
                    ret += par2[0].substring(0, par2[0].length() - 1) + "* ptr) const {\n\t\treturn reinterpret_cast<size_t>(ptr);\n\t}\n};\n";
                ret += "struct " + par2[1] + "_Equal {\n\tbool operator()(const ";
                if (symbol.equals("*"))
                    ret += par2[0] + " lhs, const " + par2[0] + " rhs) const {\n\t\treturn lhs==rhs;\n\t}\n};\n";
                else if (symbol.equals("&"))
                    ret += par2[0].substring(0, par2[0].length() - 1) + "* lhs, const " + par2[0].substring(0, par2[0].length() - 1) + "* rhs) const {\n\t\treturn lhs==rhs;\n\t}\n};\n";
            }
            //tree
            String[] mapString = new String[par.length];
            for (int i = 0; i < par.length; i++) {
                mapString[i] = "std::unordered_map<";
                String[] par2 = par[i].split(" ");
                String symbol = par2[0].substring(par2[0].length() - 1);
                ret += "static std::unordered_map<";
                if (symbol.equals("*")) {
                    ret += par2[0] + ", std::vector<__RV_monitor*>*, " + par2[1] + "_KeyHash, " + par2[1] + "_Equal> *" + par2[1] + "_map;\n";
                    mapString[i] += par2[0] + ", std::vector<__RV_monitor*>*, " + par2[1] + "_KeyHash, " + par2[1] + "_Equal> ";
                } else if (symbol.equals("&")) {
                    ret += par2[0].substring(0, par2[0].length() - 1) + "*, std::vector<__RV_monitor*>*, " + par2[1] + "_KeyHash, " + par2[1] + "_Equal> *" + par2[1] + "_map;\n";
                    mapString[i] += par2[0].substring(0, par2[0].length() - 1) + "*, std::vector<__RV_monitor*>*, " + par2[1] + "_KeyHash, " + par2[1] + "_Equal>";
                }
            }
            //isCombine
            ret += "bool isCombine(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                String symbol = par2[0].substring(par2[0].length() - 1);
                if (symbol.equals("*"))
                    ret += par2[0] + " " + par2[1] + ", ";
                else if (symbol.equals("&"))
                    ret += par2[0].substring(0, par2[0].length() - 1) + "* " + par2[1] + ", ";
            }
            ret += "__RV_monitor* pM)\n";
            ret += "{\n";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += "\tif(pM->" + par2[1] + "!=" + par2[1] + "&&pM->" + par2[1] + "!=NULL&&" + par2[1] + "!=NULL)";
                ret += "\n\t\treturn false;\n";
            }
            ret += "\tif(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                if (i > 0)
                    ret += "&&";
                ret += "(pM->" + par2[1] + "==NULL||" + par2[1] + "==NULL)";
            }
            ret += ")\n\t\treturn false;\n";
            ret += "\tif(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                if (i > 0)
                    ret += "||";
                ret += "(" + par2[1] + "!=NULL&&pM->" + par2[1] + "!=" + par2[1] + ")";
            }
            ret += ")\n\t\treturn true;\n\treturn false;\n}\n";

            //isInclusion
            ret += "bool isInclusion(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                String symbol = par2[0].substring(par2[0].length() - 1);
                if (symbol.equals("*"))
                    ret += par2[0] + " " + par2[1] + ", ";
                else if (symbol.equals("&"))
                    ret += par2[0].substring(0, par2[0].length() - 1) + "* " + par2[1] + ", ";
            }
            ret += "__RV_monitor* pM)\n";
            ret += "{\n";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += "\tif(pM->" + par2[1] + "!=" + par2[1] + "&&" + par2[1] + "!=NULL)";
                ret += "\n\t\treturn false;\n";
            }
            ret += "\treturn true;\n}\n";

            //isUseful
            ret += "bool isUseful(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                String symbol = par2[0].substring(par2[0].length() - 1);
                if (symbol.equals("*"))
                    ret += par2[0] + " " + par2[1] + ", ";
                else if (symbol.equals("&"))
                    ret += par2[0].substring(0, par2[0].length() - 1) + "* " + par2[1] + ", ";
            }
            ret += "__RV_monitor* pM, bool inclusion)\n";
            ret += "{\n\tif(inclusion)\n\t\treturn isCombine(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += par2[1] + ", ";
            }
            ret += "pM);\n\telse\n\t\treturn isInclusion(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += par2[1] + ", ";
            }
            ret += "pM);\n}\n";
            ret+="std::vector<__RV_monitor*> results;\n";
            ret+="void* lastKey=NULL;\n";
            //getMonitors
            ret += "void getMonitors(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                String symbol = par2[0].substring(par2[0].length() - 1);
                if (symbol.equals("*"))
                    ret += par2[0] + " " + par2[1] + ", ";
                else if (symbol.equals("&"))
                    ret += par2[0].substring(0, par2[0].length() - 1) + "* " + par2[1] + ", ";
            }
            ret += "std::vector<__RV_monitor*>* results, bool inclusion)\n{\n";

            String[] par2_temp = par[0].split(" ");
            ret += "\tif(" + par2_temp[1] + "_map==NULL)\n\t{\n\t\t";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += "\t\t" + par2[1] + "_map=new " + mapString[i] + ";\n";
            }
            ret += "\t}\n";

            ret += "\tif(" + par2_temp[1] + "==lastKey"+")\n";
            ret+="\t\t return;\n";
            ret+="\tresults->clear();\n";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                if (i == 0)
                    ret += "\tif(" + par2[1] + "!=NULL)\n\t{\n\t\t";
                else
                    ret += "\telse if(" + par2[1] + "!=NULL)\n\t{\n\t\t";
                ret += "auto iter=" + par[i].split(" ")[1] + "_map->find(" + par[i].split(" ")[1] + ");";
                ret += "\n\t\tif(iter!=" + par[i].split(" ")[1] + "_map->end())\n\t\t{\n";
                ret += "\t\t\tauto " + par[i].split(" ")[1] + "_vec=(*iter).second;\n";
                ret += "\t\t\tfor(auto monitor:*" + par[i].split(" ")[1] + "_vec)\n";
                ret += "\t\t\t{\n\t\t\t\tif(isUseful(";
                for (int j = 0; j < par.length; j++) {
                    String[] par3 = par[j].split(" ");
                    ret += par3[1] + ", ";
                }
                ret += "monitor, inclusion))\n";
                ret += "\t\t\t\t{\n\t\t\t\t\tresults->push_back(monitor);\n";
                ret += "\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n";
            }
            ret+="\tlastKey="+par2_temp[1]+";\n";
            ret += "}\n";
            //combineMonitor
            ret += "void combineMonitor(__RV_monitor* cloneMonitor,__RV_monitor* targetMonitor)\n";
            ret += "{\n";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += "\tif(cloneMonitor->" + par2[1] + "!=NULL)\n";
                ret += "\t\ttargetMonitor->" + par2[1] + "=cloneMonitor->" + par2[1] + ";\n";
            }
            ret += "}\n";

            //updateMap
            ret += "void updateMap(__RV_monitor* pM)\n{\n";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += "\tif(pM->" + par2[1] + "!=NULL)\n";
                ret += "\t{\n\t\tauto iter=" + par2[1] + "_map->find(pM->" + par2[1] + ");\n";
                ret += "\tif(pM->" + par2[1] + "==lastKey)\n";
                ret+= "\t\tlastKey=NULL;\n";
                ret+="\t\tmonitorNums++;\n";
                ret += "\t\tif(iter!=" + par2[1] + "_map->end())\n";
                ret += "\t\t{\n\t\t\titer->second->push_back(pM);\n\t\t}\n";
                ret += "\t\telse\n\t\t{\n\t\t\t" + "auto temp=new std::vector<__RV_monitor*>;\n";
                ret += "\t\t\t" + "temp->push_back(pM);\n";
                ret += "\t\t\t(*" + par2[1] + "_map)[pM->" + par2[1] + "]=temp;\n\t\t}\n\t}\n";
            }
            ret += "}\n";

            //try_to_clone
            ret += "void try_to_clone(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                String symbol = par2[0].substring(par2[0].length() - 1);
                if (symbol.equals("*"))
                    ret += par2[0] + " " + par2[1] + ", ";
                else if (symbol.equals("&"))
                    ret += par2[0].substring(0, par2[0].length() - 1) + "* " + par2[1] + ", ";
            }
            ret += "std::vector<__RV_monitor*>* res)\n{\n";
            ret += "\tfor(auto monitor:*res)\n";
            ret += "\t{\n\t\tif(isCombine(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += par2[1] + ", ";
            }
            ret += "monitor))\n\t\t{\n";
            ret += "\t\t\tauto pM=new __RV_monitor;\n";
            ret += "\t\t\tpM->Trace=monitor->Trace;\n";
            ret += "\t\t\tpM->RVC_state=monitor->RVC_state;\n";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += "\t\t\tpM->" + par2[1] + "=" + par2[1] + ";\n";
            }
            for (String cat : cats) {
                ret += "\t\t\tpM->__RVC_" + specName + cat + "=monitor->__RVC_" + specName + cat + ";\n";
            }
            ret += "\t\t\tcombineMonitor(monitor,pM);\n";
            ret += "\t\t\tif(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                if (i > 0)
                    ret += "&&";
                ret += "pM->" + par2[1] + "!=NULL";
            }
            ret += ")\n\t\t\t\tpM->isComplete=true;\n";
            ret += "\t\t\tupdateMap(pM);\n\t\t}\n\t}\n}\n";

            //printOut
            ret += "void printOut(__RV_monitor* monitor)\n{\n";
            if(isAfl)
            ret+="isMatch=1;\n";
            ret+="if(printFirst){\n";
            ret+="printFirst=false;\n";
            ret+="std::cout<<\"======================================\"<<std::endl;}\n";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += "\tif(monitor->" + par2[1] + "!=NULL)\n";
                ret += "\t\tstd::cout<<\"" + par2[1] + " address:\"<<monitor->" + par2[1] + "<<std::endl;\n";
            }
            ret += "\tfor(auto path:monitor->Trace)\n\t{\n";
            ret += "\t\tstd::cout<<path.first<<\" \"<<path.second<<std::endl;\n";
            ret += "\t\tstd::cout<<\"|\"<<std::endl;\n\t}\n}\n";

            //defineNew
            ret += "void defineNew(";
            for (int i = 0; i < par.length - 1; i++) {
                String[] par2 = par[i].split(" ");
                String symbol = par2[0].substring(par2[0].length() - 1);
                if (symbol.equals("*"))
                    ret += par2[0] + " " + par2[1] + ", ";
                else if (symbol.equals("&"))
                    ret += par2[0].substring(0, par2[0].length() - 1) + "* " + par2[1] + ", ";
            }
            String[] par4 = par[par.length - 1].split(" ");
            String symbol = par4[0].substring(par4[0].length() - 1);
            if (symbol.equals("*"))
                ret += par4[0] + " " + par4[1] + ")\n{\n";
            else if (symbol.equals("&"))
                ret += par4[0].substring(0, par4[0].length() - 1) + "* " + par4[1] + ")\n{\n";
            ret += "\tauto pM=new __RV_monitor;\n";
            ret += "\tpM->RVC_state=0;\n";
            ret += "\tpM->__RV_cat=1;\n";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += "\tpM->" + par2[1] + "=" + par2[1] + ";\n";
            }
            for (String cat : cats) {
                ret += "\tpM->__RVC_" + specName + cat + "=0;\n";
            }
            ret += "\tif(";
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                if (i > 0)
                    ret += "&&";
                ret += "pM->" + par2[1] + "!=NULL";
            }
            ret += ")\n\t\tpM->isComplete=true;\n";

            ret += "\tupdateMap(pM);\n}\n";

            //p.setProperty("state declaration", ret);
            return ret;
        }

        @Override
        public LogicPluginShellResult process(LogicRepositoryType logicOutputXML,
                                              String events, boolean isSync, boolean isAfl)throws RVMException {
            if (logicOutputXML.getProperty().getLogic().toLowerCase()
                    .compareTo(monitorType.toLowerCase()) != 0)
                throw new RVMException(
                        "Wrong type of monitor is given to CFG Monitor.");
            allEvents = getEvents(events);

            LogicPluginShellResult logicShellResult = new LogicPluginShellResult();
            logicShellResult.startEvents = getEvents(logicOutputXML
                    .getCreationEvents());
            // logicShellResult.startEvents = allEvents;
            logicShellResult.properties = getMonitorCode(logicOutputXML,isSync,isAfl);//核心函数
            logicShellResult.properties = addEnableSets(
                    logicShellResult.properties, logicOutputXML);


            return logicShellResult;
        }
    }

