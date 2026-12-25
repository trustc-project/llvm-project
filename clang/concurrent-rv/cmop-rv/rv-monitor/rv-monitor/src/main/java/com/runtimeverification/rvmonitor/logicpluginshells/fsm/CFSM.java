package com.runtimeverification.rvmonitor.logicpluginshells.fsm;

import java.io.*;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.*;

import com.runtimeverification.rvmonitor.c.rvc.CSpecification;
import com.runtimeverification.rvmonitor.core.ast.Event;
import com.runtimeverification.rvmonitor.logicpluginshells.LogicPluginShell;
import com.runtimeverification.rvmonitor.logicpluginshells.LogicPluginShellResult;
import com.runtimeverification.rvmonitor.logicpluginshells.fsm.ast.FSMAlias;
import com.runtimeverification.rvmonitor.logicpluginshells.fsm.ast.FSMInput;
import com.runtimeverification.rvmonitor.logicpluginshells.fsm.ast.FSMItem;
import com.runtimeverification.rvmonitor.logicpluginshells.fsm.ast.FSMTransition;
import com.runtimeverification.rvmonitor.logicpluginshells.fsm.parser.FSMParser;
import com.runtimeverification.rvmonitor.logicrepository.parser.logicrepositorysyntax.LogicRepositoryType;
import com.runtimeverification.rvmonitor.util.RVMException;
import com.google.gson.Gson;
public class CFSM extends LogicPluginShell {
    private CSpecification cSpec;
    private boolean parametric;

    public CFSM() {
        super();
        monitorType = "FSM";
        outputLanguage = "C";
        this.cSpec = null;
    }

    public CFSM(CSpecification cSpec, boolean parametric) {
        super();
        monitorType = "FSM";
        outputLanguage = "C";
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
            throws RVMException, IOException {
        if (parametric) {
            return getParametricMonitorCode(logicOutput, isSync,isAfl);
        } else {
            return getNonParametricMonitorCode(logicOutput, isSync,isAfl);
        }
    }

    private Properties getNonParametricMonitorCode(
            LogicRepositoryType logicOutput, boolean isSync,boolean isAfl) throws RVMException {
        String rvcPrefix = "__RVC_";
        Properties result = new Properties();

        String monitor = logicOutput.getProperty().getFormula();
        String specName = logicOutput.getSpecName() + "_";
        String constSpecName = specName.toUpperCase();

        result.setProperty("rvcPrefix", rvcPrefix);
        result.setProperty("specName", specName);
        result.setProperty("constSpecName", constSpecName);

        FSMInput fsmInput = null;
        try {
            fsmInput = FSMParser.parse(new ByteArrayInputStream(monitor
                    .getBytes()));
        } catch (Exception e) {
            System.out.println(e.getMessage());
            throw new RVMException(
                    "FSM to C LogicPluginShell cannot parse FSM formula");
        }

        if (fsmInput == null)
            throw new RVMException(
                    "FSM to C LogicPluginShell cannot parse FSM formula");
        fsmInput.sortItems();
        List<String> monitoredEvents;
        Map<String, String> eventArrays = new HashMap<String, String>(
                allEvents.size());
        monitoredEvents = allEvents;
        LinkedHashMap<String,String> configArray=new LinkedHashMap<String,String>();
        Gson gson = new Gson();
        Map<String, Integer> EventNum = new HashMap<String, Integer>();
        int countEvent = 1;

        Map<String, String> constEventNames = new HashMap<String, String>(
                allEvents.size());

        for (String event : monitoredEvents) {
            EventNum.put(event, new Integer(countEvent));
            String constEventName = rvcPrefix + constSpecName
                    + event.toUpperCase();
            eventArrays.put(event, "static int " + constEventName + "[] = {");
            constEventNames.put(event, constEventName);
        }

        Map<String, Integer> stateNum = new HashMap<String, Integer>();
        int countState = 0;

        if (fsmInput.getItems() != null) {
            for (FSMItem i : fsmInput.getItems()) {
                String stateName = i.getState();
                stateNum.put(stateName, new Integer(countState));
                countState++;
            }
        }

        result.setProperty("reset", "void\n" + rvcPrefix + specName
                + "reset(void)\n{\n  __RVC_state = 0;\n }\n");

        for (FSMItem i : fsmInput.getItems()) {
            Set<String> unseenEvents = new HashSet<String>(monitoredEvents);
            int defaultState = -1;
            for (FSMTransition t : i.getTransitions()) {
                if (t.isDefaultFlag()) {
                    defaultState = stateNum.get(t.getStateName());
                } else {
                    String eventName = t.getEventName();
                    unseenEvents.remove(eventName);
                    String arrayString = eventArrays.get(eventName);
                    eventArrays
                            .put(eventName,
                                    arrayString
                                            + stateNum.get(t.getStateName())
                                            + ", ");
                }
            }
            for (String event : unseenEvents) {
                String arrayString = eventArrays.get(event);
                eventArrays.put(event, arrayString + defaultState + ",");
            }
        }

        for (String event : monitoredEvents) {
            String arrayString = eventArrays.get(event);
            eventArrays.put(event, arrayString + "};\n");
        }

        int indexEvent=1;
        for (String event : cSpec.getEvents().keySet()) {
            configArray.put(rvcPrefix + specName + event,String.valueOf(indexEvent));
            indexEvent++;
        }
        StringBuilder configString = new StringBuilder();
        configString.append("{\n");
        configString.append("\"event list\":"+gson.toJson(configArray)+",\n");
        configArray.clear();
        for (String event : cSpec.getEvents().keySet()) {
            String value=eventArrays.get(event);
            value=value.substring(value.indexOf('{'),value.indexOf('}')+1);
            configArray.put(rvcPrefix + specName + event,value);
        }
        configString.append("\"state list\":"+gson.toJson(configArray)+",\n");
        configArray.clear();


        String monitoringbodyString = "";

        for (String eventArray : eventArrays.values()) {
            monitoringbodyString += eventArray;
        }



        // figure out which categories we actually care about
        HashSet<String> cats = new HashSet<String>();
        for (String category : logicOutput.getCategories().split("\\s+")) {
            cats.add(category);
        }
        String catString = "";

        String condString = "";
        // add fail if necessary
        if (cats.contains("fail")) {
            catString = "int " + rvcPrefix + specName + "fail = 0;\n";
            condString += "  " + rvcPrefix + specName
                    + "fail = __RVC_state == -1;\n";
        }

        int finalState=-1;
        for (String stateName : stateNum.keySet()) {
            if (!cats.contains(stateName))
                continue;
            String catName = rvcPrefix + specName + stateName;
            condString += "  " + catName + " = __RVC_state == "
                    + stateNum.get(stateName) + ";\n";
            catString += "int " + catName + " = 0;\n";
            finalState=stateNum.get(stateName);
        }

        if (fsmInput.getAliases() != null) {
            for (FSMAlias a : fsmInput.getAliases()) {
                String stateName = a.getGroupName();
                if (!cats.contains(stateName))
                    continue;
                String conditionStr = "";
                boolean firstFlag = true;
                for (String state : a.getStates()) {
                    if (firstFlag) {
                        conditionStr += "__RVC_state == " + stateNum.get(state);
                        firstFlag = false;
                        finalState=stateNum.get(state);
                    } else {
                        conditionStr += " || __RVC_state == "
                                + stateNum.get(state);
                        finalState=stateNum.get(state);
                    }
                }
                String catName = rvcPrefix + specName + stateName;
                condString += "  " + catName + " = " + conditionStr + ";\n";
                catString += "int " + catName + " = 0;\n";
            }
        }
        configArray.put("final state",String.valueOf(finalState));
        configString.append("\"final state\":"+gson.toJson(configArray)+"\n");
        configString.append("}");
        //System.out.println(configString);
        result.setProperty("config",configString.toString());


        // TODO: fixme
        if (catString.equals("")) {
            throw new RuntimeException(
                    "Invalid handlers specified.  Make sure your logic supports your specified handlers");
        }

        StringBuilder headerDecs = new StringBuilder();
        StringBuilder eventFuncs = new StringBuilder();
        StringBuilder stateDecl=new StringBuilder();
        if(isAfl)
            stateDecl.append("#include<signal.h>\n");
        stateDecl.append("//#include<stdbool.h>\n");
        String resetName = rvcPrefix + specName + "reset";

        headerDecs.append("void\n");
        headerDecs.append(resetName + "(void);\n");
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
                    "int exitFlag=0;");
        }

        if(!isAfl) {
            headerDecs.append("void\n" +
                    " RVC_dump();\n");
            eventFuncs.append("void\nRVC_dump(){\nreturn;\n}\n");
        }


        for (String eventName : monitoredEvents) {
            headerDecs.append("void\n");
            eventFuncs.append("void\n");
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
                String funcDecl;
                if(parameters.length>0) {
                funcDecl = rvcPrefix + specName + eventName
                        + par_point.substring(0, par_point.length() - 1) + ",char* loc)";
                }
                else
                funcDecl = rvcPrefix + specName + eventName
                        + par_point.substring(0, par_point.length() - 1) + ")";
                headerDecs.append(funcDecl + ";\n");
                eventFuncs.append(funcDecl + "\n");
            }
            eventFuncs.append("{\n");

            if(isAfl)
                eventFuncs.append("monitorSteps++;\n");
            if(isAfl) {
                eventFuncs.append("" +
                        "\tif(!exitFlag)\n" +
                        "\t{\n" +
                        "\tsignal(SIGTERM, signal_handler);\n" +
                        "\texitFlag=1;\n" +
                        "\t}");
            }
            eventFuncs.append(cSpec.getEvents().get(eventName).getAction() + "\n");
            eventFuncs.append("if(__RVC_state>=0)\n");
            eventFuncs.append("__RVC_state = " + constEventNames.get(eventName)
                    + "[__RVC_state];\n");
            eventFuncs.append(condString);
           // eventFuncs.append("printf(\""+eventName+" at %s\\n\",loc);\n");
            for (String category : cSpec.getHandlers().keySet()) {
                eventFuncs.append("if(" + rvcPrefix + specName + category
                        + ")\n{\n");
                if(isAfl)
                    eventFuncs.append("isMatch=1;\n");
                eventFuncs.append(cSpec.getHandlers().get(category)
                        .replaceAll("__RESET", resetName + "()\n"));
                eventFuncs.append("}\n");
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
                    "} cdInfo;\n");
            stateDecl.append("int isMatch=0;\n");
            stateDecl.append("int monitorNums=0;\n");
            stateDecl.append("int monitorSteps=0;\n");
            stateDecl.append("bool printFirst=true;\n");
            stateDecl.append("static cdInfo infos[1024];\n");
            stateDecl.append("static int currentIndex=0;\n");
            stateDecl.append("static int switchBlockId=0;\n");
            stateDecl.append("static int switchVar=0;\n");
            stateDecl.append(
                    "cdInfo *shmaddr;\n" +
                            "int * intshmaddr;\n");
            stateDecl.append("int initShmFlag=0;\n");
            eventFuncs.append("void getRVCSwitchCondInfo(int blockId,int64_t condVar)\n" +
                    "{\n" +
                    "\tswitchBlockId=blockId;\n" +
                    "\tswitchVar=condVar;\n" +
                    "}\n");
            eventFuncs.append("void getRVCSwitchCaseInfo(int blockId,int64_t caseVar)\n" +
                    "{\n" +
                    "\tif(blockId==switchBlockId)\n" +
                    "\t{\n" +
                    "\t\tinfos[currentIndex].blockId=blockId;\n" +
                    "\t\tinfos[currentIndex].taken=0;\n" +
                    "\t\tinfos[currentIndex].op=0;\n" +
                    "\t\tinfos[currentIndex].difOp=switchVar-caseVar;\n" +
                    "\t\tif(infos[currentIndex].difOp==0)\n"+
                    "\t\t\tinfos[currentIndex].taken=1;\n");
            eventFuncs.append("\t\t}\n");
            eventFuncs.append("\tinfos[currentIndex].monitorStates[0]=__RVC_state;\n");
            eventFuncs.append("\tcurrentIndex=currentIndex==1024?0:currentIndex+1;\n");
            eventFuncs.append("}\n");


            eventFuncs.append("void \n" +
                    "getRVCConidtionInfo(int blockId,uint8_t taken,uint32_t op,int64_t lop,int64_t rop){\n");
//            eventFuncs.append("\tif(!initShmFlag)");
//            eventFuncs.append("\t\t initShm()");

            eventFuncs.append("" +
                    "\tinfos[currentIndex].blockId=blockId;\n" +
                    "\tinfos[currentIndex].taken=taken;\n" +
                    "\tinfos[currentIndex].op=op;\n" +
                    "\tinfos[currentIndex].difOp=lop-rop;\n" );
            eventFuncs.append("\tinfos[currentIndex].monitorStates[0]=__RVC_state;\n");
            eventFuncs.append("\tcurrentIndex=currentIndex==1024?0:currentIndex+1;\n");
            eventFuncs.append("}\n");

            eventFuncs.append("void \nRVC_dump(){\n");
            eventFuncs.append("\tint temp[5]={0};\n");
            eventFuncs.append("\ttemp[0]=isMatch;\n");
            eventFuncs.append("\ttemp[1]=1;\n");
            eventFuncs.append("\ttemp[2]=monitorSteps;\n");
            eventFuncs.append("\ttemp[4]=currentIndex;\n");


          eventFuncs.append("\t\ttemp[3]+="+String.valueOf(finalState)+"-"+"(__RVC_state>0?__RVC_state:0);\n");


//        eventFuncs.append("\twrite(AFL_SERVER,temp,16);\n");
//        eventFuncs.append("\tclose(AFL_SERVER);\n");
          /*  eventFuncs.append(
                    "    int shmid;\n" +
                            "    key_t key;\n" +
                            "    cdInfo *shmaddr;\n" +
                            "    key = ftok(\".\", 'V');\n" +
                            "    shmid = shmget(key, sizeof(cdInfo)*1024+sizeof(int)*5, 0666);\n" +
                            "    if (shmid == -1) {\n" +
                            "        return;\n" +
                            "    }\n" +
                            "     shmaddr =(cdInfo *)(&((int *)shmat(shmid, NULL, 0))[5]);\n" +
                            "    if (shmaddr == (cdInfo *)-1) {\n" +
                            "        perror(\"shmat\");\n" +
                            "        exit(1);\n" +
                            "    }\n" +
                            "\n" +
                            "    memcpy(shmaddr,infos , sizeof(cdInfo)*1024);\n" +
                            "    int * intshmaddr = (int *)shmat(shmid, NULL, 0);\n" +
                            "    memcpy(intshmaddr,temp , sizeof(int)*5);\n" +
                            "    if (shmdt(shmaddr) == -1) {\n" +
                            "        perror(\"shmdt\");\n" +
                            "        exit(1);\n" +
                            "    }\n");*/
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
        addStateDeclaration(result,stateDecl);
        result.setProperty("header declarations", headerDecs.toString());
        result.setProperty("event functions", eventFuncs.toString());
        result.setProperty("monitoring body", monitoringbodyString);
        //result.setProperty("state declaration",stateDecl.toString());
        result.setProperty("categories", catString);

        return result;
    }

    private Properties getParametricMonitorCode(LogicRepositoryType logicOutput, boolean isSync,boolean isAfl)
            throws RVMException, IOException {
        String rvcPrefix = "__RVC_";
        Properties result = new Properties();

        String monitor = logicOutput.getProperty().getFormula();//guize
        String specName = logicOutput.getSpecName() + "_";
        String constSpecName = specName.toUpperCase();//mingmingzide
        LinkedHashMap<String,String> configArray=new LinkedHashMap<String,String>();
        Gson gson = new Gson();
        result.setProperty("rvcPrefix", rvcPrefix);
        result.setProperty("specName", specName);
        result.setProperty("constSpecName", constSpecName);

        FSMInput fsmInput = null;
        try {
            fsmInput = FSMParser.parse(new ByteArrayInputStream(monitor
                    .getBytes()));
        } catch (Exception e) {
            System.out.println(e.getMessage());
            throw new RVMException(
                    "FSM to C LogicPluginShell cannot parse FSM formula");
        }

        if (fsmInput == null)
            throw new RVMException(
                    "FSM to C LogicPluginShell cannot parse FSM formula");

        fsmInput.sortItems();
        List<String> monitoredEvents;
        Map<String, String> eventArrays = new HashMap<String, String>(
                allEvents.size());
        monitoredEvents = allEvents;

        Map<String, Integer> EventNum = new HashMap<String, Integer>();
        int countEvent = 1;

        Map<String, String> constEventNames = new HashMap<String, String>(
                allEvents.size());

        for (String event : monitoredEvents) {
            EventNum.put(event, new Integer(countEvent));
            String constEventName = rvcPrefix + constSpecName
                    + event.toUpperCase();
            eventArrays.put(event, "static int " + constEventName + "[] = {");//guizebiao
            constEventNames.put(event, constEventName);
        }

        Map<String, Integer> stateNum = new HashMap<String, Integer>();
        int countState = 0;
        if (fsmInput.getItems() != null) {
            for (FSMItem i : fsmInput.getItems()) {
                String stateName = i.getState();
                //countState=i.getState().charAt(1)-'0';
                stateNum.put(stateName, new Integer(countState));
                countState++;
            }
        }
        String reset_body = "void\n"
                + rvcPrefix
                + specName
                + "reset(__RV_monitor *pM)\n{";
        reset_body += "\n\tif(pM != NULL){\n" +
                "\t\tpM->RVC_state = 0;\n" +
                "\t\tpM->Trace.clear();\n";

        reset_body += "\t}\n}\n";
        result.setProperty("reset", reset_body);//reset monitor
        // figure out which categories we actually care about
        HashSet<String> cats = new HashSet<String>();
        for (String category : logicOutput.getCategories().split("\\s+")) {
            cats.add(category);
        }
        for (FSMItem i : fsmInput.getItems()) {
            Set<String> unseenEvents = new HashSet<String>(monitoredEvents);
            int defaultState = -1;
            for (FSMTransition t : i.getTransitions()) {
                if (t.isDefaultFlag()) {
                    defaultState = stateNum.get(t.getStateName());
                } else {
                    String eventName = t.getEventName();
                    unseenEvents.remove(eventName);
                    String arrayString = eventArrays.get(eventName);
                    eventArrays
                            .put(eventName,
                                    arrayString
                                            + stateNum.get(t.getStateName())
                                            + ", ");
                }
            }
            for (String event : unseenEvents) {
                String arrayString = eventArrays.get(event);
                eventArrays.put(event, arrayString + defaultState + ",");
            }
        }


        for (String event : monitoredEvents) {
            String arrayString = eventArrays.get(event);
            eventArrays.put(event, arrayString + "};\n");
        }

        int indexEvent=1;
        for (String event : cSpec.getEvents().keySet()) {
            configArray.put(rvcPrefix + specName + event,String.valueOf(indexEvent));
            indexEvent++;
        }
        StringBuilder configString = new StringBuilder();
        configString.append("{\n");
        configString.append("\"event list\":"+gson.toJson(configArray)+",\n");
        configArray.clear();
        for (String event : cSpec.getEvents().keySet()) {
            String value=eventArrays.get(event);
            value=value.substring(value.indexOf('{'),value.indexOf('}')+1);
            configArray.put(rvcPrefix + specName + event,value);
        }
        configString.append("\"state list\":"+gson.toJson(configArray)+",\n");
        configArray.clear();


        String monitoringbodyString = "";

        for (String eventArray : eventArrays.values()) {
            monitoringbodyString += eventArray;
        }


        String lp = this.cSpec.getlParameter();
        String lpn = lp.substring(1, lp.length() - 1);
        String[] maxparameters = lpn.split(", ");
        int par_num = maxparameters.length;
        addParametricStateDeclaration(result, cats, lp, isSync,isAfl);

        String catString = "";
        int finalState=-1;
        String condString = "";//has match information
        String condString2 = "";
        // add fail if necessary


        for (String stateName : stateNum.keySet()) {
            if (!cats.contains(stateName)&&!(stateName.contains("violation")&&cats.contains("fail")))
                continue;
            String catName = "RVC_" + specName+ stateName;
//            condString = "  monitor->" + catName + " = monitor->RVC_state == "
//                    + stateNum.get(stateName) + ";\n";
//            condString2 = "  monitor2->" + catName + " = monitor2->RVC_state == "
//                    + stateNum.get(stateName) + ";\n";
            finalState=stateNum.get(stateName);
        }
        if (cats.contains("fail")||cats.contains("violation")) {
            String catName="fail";
            if(cats.contains("violation"))
                catName="violation";
            condString += "\t\tmonitor->RVC_" + specName
                    + catName+" = monitor->RVC_state =="+String.valueOf(finalState) +";\n";
            condString2 += "\t\tmonitor2->RVC_" + specName
                    + catName+" = monitor2->RVC_state == "+String.valueOf(finalState) +";\n";
        }
        if (fsmInput.getAliases() != null) {
            for (FSMAlias a : fsmInput.getAliases()) {
                String stateName = a.getGroupName();
                if (!cats.contains(stateName))
                    continue;
                String conditionStr = "";
                String conditionStr2 = "";
                boolean firstFlag = true;
                for (String state : a.getStates()) {
                    if (firstFlag) {
                        conditionStr += "monitor->RVC_state == "
                                + stateNum.get(state);
                        conditionStr2 += "monitor->RVC_state == "
                                + stateNum.get(state);
                        firstFlag = false;
                        finalState=stateNum.get(state);
                    } else {
                        conditionStr += " || monitor->RVC_state == "
                                + stateNum.get(state);
                        conditionStr2 += " || monitor2->RVC_state == "
                                + stateNum.get(state);
                        finalState=stateNum.get(state);
                    }
                }
                String catName = "RVC_" + specName + stateName;
                condString += "  monitor->" + catName + " = " + conditionStr
                        + ";\n";
                condString2 += "  monitor2->" + catName + " = " + conditionStr2
                        + ";\n";
            }
        }
        configArray.put("final state",String.valueOf(finalState));
        configString.append("\"final state\":"+gson.toJson(configArray)+"\n");
        configString.append("}");
        result.setProperty("config",configString.toString());

        StringBuilder headerDecs = new StringBuilder();//.h
        StringBuilder eventFuncs = new StringBuilder();//.c
        String resetName = rvcPrefix + specName + "reset";
//        headerDecs.append("void\n");
//        headerDecs.append(resetName + "(void *key,char* loc);\n");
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
                    "int exitFlag=0;");
        }
        if(!isAfl) {
            headerDecs.append("void\n" +
                    " RVC_dump();\n");
            eventFuncs.append("void\nRVC_dump(){\nreturn;\n}\n");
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
            if (Objects.equals(eventName, "endProg")) {//endprog event
                headerDecs.append("void\n");
                eventFuncs.append("void\n");
                String funcDecl = rvcPrefix + specName + eventName + "(char *loc)";
                headerDecs.append(funcDecl + ";\n");
                eventFuncs.append(funcDecl + "\n");
                //function head
                eventFuncs.append("{\n");
//                if(isSync)
//                    eventFuncs.append("\nstd::lock_guard<std::mutex> lock(rv_mutex);\n");
                eventFuncs.append("\tif(" + maxparameters[0].split(" ")[1] + "_map==NULL)\n");
                eventFuncs.append("\t return;\n");
                eventFuncs.append("\tfor(auto pairs:*" + maxparameters[0].split(" ")[1] + "_map)\n\t{\n");
                eventFuncs.append("\t\tfor(auto monitor:*pairs.second)\n\t\t{\n");
                eventFuncs.append("\t\t\tif(monitor->isComplete)\n\t\t\t{\n");
                eventFuncs.append("\t\t\t\tif (monitor->RVC_state >= 0) {\n");
                eventFuncs.append("\t\t\t\t\tmonitorSteps++;\n");
                String handle3 = cSpec.getEvents().get(eventName).getAction().replaceAll("__RESET", resetName + "(monitor)");
                handle3 = handle3.replaceAll("LOC", "loc");
                handle3 = handle3.replaceAll("TARGET", "monitor");
                eventFuncs.append("\t\t\t\t\t" + handle3 + "\n");//has this do reset
                eventFuncs.append("\t\t\t\t\tint old_state2 = monitor->RVC_state;\n");
                eventFuncs.append("\t\t\t\t\tmonitor->RVC_state = "
                        + constEventNames.get(eventName) + "[monitor->RVC_state];\n");
                eventFuncs.append("\t\t\t\t\tif(old_state2!=monitor->RVC_state) {\n");
                eventFuncs.append("\t\t\t\t\t\tstd::string eventname=\"" + eventName + "\";\n");
                eventFuncs.append("\t\t\t\t\t\tmonitor->Trace.push_back(std::move(std::pair<std::string ,char*>(eventname,loc)));\n");
                eventFuncs.append("\t\t\t\t\t}\n");
                eventFuncs.append("\t\t\t\t\t" + condString);
                for (String category : cSpec.getHandlers().keySet()) {
                    eventFuncs.append("\t\t\t\t\tif(monitor->RVC_" + specName + category
                            + ") {\n");
                    eventFuncs.append("\t\t\t\t\t\tprintOut(monitor);\n");
                    eventFuncs.append("\t\t\t\t\t\tstd::cout<<\"V\"<<std::endl;\n");
                    String handle2 = cSpec.getHandlers().get(category).replaceAll("__RESET", resetName + "(monitor)");
                    handle2 = handle2.replaceAll("LOC", "loc");
                    handle2 = handle2.replaceAll("TARGET", "monitor");
                    //handle2=handle2.replaceAll("std::cout","out");
                    eventFuncs.append("\t\t\t\t\t\t" + handle2 + "\n");//has this do reset
                    eventFuncs.append("\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n");

                }
            } else {//other event
                headerDecs.append("void\n");
                eventFuncs.append("void\n");
                String parameter = cSpec.getParameters().get(eventName);
                String[] parameters = parameter.split(", ");
                String par_point = "";
                for (int i = 0; i < parameters.length - 1; i++) {
                    String[] parameter2 = parameters[i].split(" ");
                    if (parameter2[0].substring(parameter2[0].length() - 1).equals("*")) {
                        par_point += parameter2[0] + " " + parameter2[1] + ", ";

                    } else if (parameter2[0].substring(parameter2[0].length() - 1).equals("&")) {
                        parameter2[0] = parameter2[0].substring(0, parameter2[0].length() - 1);
                        par_point += parameter2[0] + " " + parameter2[1] + ", ";

                    } else
                        par_point += parameter2[0] + " " + parameter2[1] + ", ";
                }
                String[] parameter2 = parameters[parameters.length - 1].split(" ");
                String symbol = parameter2[0].substring(parameter2[0].length() - 1);
                if (symbol.equals("*")) {
                    par_point += parameter2[0] + " " + parameter2[1];

                } else if (symbol.equals(("&"))) {
                    parameter2[0] = parameter2[0].substring(0, parameter2[0].length() - 1);
                    par_point += parameter2[0] + " " + parameter2[1];

                } else
                    par_point += parameter2[0] + " " + parameter2[1];


                String funcDecl = rvcPrefix + specName + eventName
                        + par_point.substring(0, par_point.length() - 1) + ",char* loc)";
                headerDecs.append(funcDecl + ";\n");
                eventFuncs.append(funcDecl + "\n");
                //function head
                eventFuncs.append("{\n");
                String par = cSpec.getParameters().get(eventName);
                par = par.substring(1, par.length() - 1);
                String[] pars = par.split(", ");
                int num = pars.length;// parameter number
                eventFuncs.append("\tif(loc==NULL");
                for (int i = 0; i < num; i++) {
                    String[] par2 = pars[i].split(" ");
                    String symbol2 = par2[0].substring(par2[0].length() - 1);
                    if (symbol2.equals("&")) {
                        continue;
                    } else if(symbol2.equals("*")) {
                        eventFuncs.append("||" + par2[1] + "==NULL");
                    }else
                        continue;
                }
                eventFuncs.append(")\n\t{\n\t\treturn;\n\t}\n");
//                eventFuncs.append("std::cout<<\""+eventName+":\";\n");
//                eventFuncs.append("std::cout<<loc<<std::endl;\n");
//                if(isSync)
//                    eventFuncs.append("\nstd::lock_guard<std::mutex> lock(rv_mutex);\n");
                String handle4 = cSpec.getEvents().get(eventName).getAction().replaceAll("__RESET", resetName + "(monitor)");
                handle4 = handle4.replaceAll("LOC", "loc");
                handle4 = handle4.replaceAll("TARGET", "monitor");
                eventFuncs.append("\t\t\t\t\t" + handle4 + "\n");
                int hasnum;
                hasnum = 0;
                // one par no do
                if (!isCreationEvent) {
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
                    String handle3 = cSpec.getEvents().get(eventName).getAction().replaceAll("__RESET", resetName + "(monitor)");
                    handle3 = handle3.replaceAll("LOC", "loc");
                    handle3 = handle3.replaceAll("TARGET", "monitor");
                    //eventFuncs.append("\t\t\t" + handle3 + "\n");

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
                eventFuncs.append("\tif(results.empty()){\n");
                eventFuncs.append("\t\treturn;\n}\n");
                //eventFuncs.append("std::cout<<\"monitors not null!\"<<std::endl;\n");
                eventFuncs.append("\tfor(auto monitor:results){\n");

                eventFuncs.append("\t\tif(monitor->RVC_state>=0){\n");
                eventFuncs.append("\t\t\tmonitorSteps++;\n");
               /* String handle3 = cSpec.getEvents().get(eventName).getAction().replaceAll("__RESET", resetName + "(monitor)");
                handle3 = handle3.replaceAll("LOC", "loc");
                handle3 = handle3.replaceAll("TARGET", "monitor");
                eventFuncs.append("\t\t\t" + handle3 + "\n");*///has this do reset
                eventFuncs.append("\t\t\tint old_state2=monitor->RVC_state;\n");
                eventFuncs.append("\t\t\tmonitor->RVC_state = "
                        + constEventNames.get(eventName) + "[monitor->RVC_state];\n");
                eventFuncs.append("\t\t\tif(old_state2!=monitor->RVC_state) {\n");
                eventFuncs.append("\t\t\t\tstd::string eventname=\"" + eventName + "\";\n");
                eventFuncs.append("\t\t\t\tmonitor->Trace.push_back(std::move(std::pair<std::string ,char*>(eventname,loc)));\n");
                eventFuncs.append("\t\t\t}\n");
                eventFuncs.append("\t\t\t" + condString);
                for (String category : cSpec.getHandlers().keySet()) {
                    eventFuncs.append("\t\t\tif(monitor->RVC_" + specName + category
                            + ") {\n");
                    eventFuncs.append("\t\t\t\tprintOut(monitor);\n");
                    eventFuncs.append("\t\t\t\tstd::cout<<\"V\"<<std::endl;\n");
                    String handle2 = cSpec.getHandlers().get(category).replaceAll("__RESET", resetName + "(monitor)");
                    handle2 = handle2.replaceAll("LOC", "loc");
                    handle2 = handle2.replaceAll("TARGET", "monitor");
                    //handle2=handle2.replaceAll("std::cout","out");
                    eventFuncs.append("\t\t\t\t" + handle2 + "\n");//has this do reset
                    eventFuncs.append("\t\t\t}\n\t\t}\n\t}\n");
                    //eventFuncs.append("\t"+cSpec.getEvents().get(eventName).getAction().replaceAll("__RESET", resetName + "(tag)\n"));//user dingyi
                }

            }
            //eventFuncs.append("std::cout<<\"event handle complete!\"<<std::endl;\n");
            eventFuncs.append("}\n");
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
            eventFuncs.append("void getRVCSwitchCaseInfo(int blockId,int64_t caseVar)\n" +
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
                    "\t\t\tinfos[currentIndex].monitorStates[infos[currentIndex].currentMonitors]=monitor->RVC_state;\n" +
                    "\t\t\tinfos[currentIndex].currentMonitors=infos[currentIndex].currentMonitors==63?0:infos[currentIndex].currentMonitors+1;\n" +
                    "\t\t}}\n" +
                    "\t}\n" +
                    "\t\tcurrentIndex=currentIndex==1024?0:currentIndex+1;\n" +
                    "}");


            eventFuncs.append("void \n" +
                    "getRVCConidtionInfo(int blockId,uint8_t taken,uint32_t op,int64_t lop,int64_t rop){\n");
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
                    "\t\tinfos[currentIndex].monitorStates[infos[currentIndex].currentMonitors]=monitor->RVC_state;\n" +
                    "\t\tinfos[currentIndex].currentMonitors=infos[currentIndex].currentMonitors==63?0:infos[currentIndex].currentMonitors+1;\n" +
                    "\t\t}}\n");
            eventFuncs.append("currentIndex=currentIndex==1024?0:currentIndex+1;\n }\n");
            eventFuncs.append("void \nRVC_dump(){\n");
            eventFuncs.append("\tint temp[5]={0};\n");
            eventFuncs.append("\ttemp[0]=isMatch;\n");
            eventFuncs.append("\ttemp[1]=monitorNums;\n");
            eventFuncs.append("\ttemp[2]=monitorSteps;\n");
            eventFuncs.append("\ttemp[4]=currentIndex;\n");
            eventFuncs.append("\tif("+maxparameters[0].split(" ")[1]+"_map==NULL)\n");
            eventFuncs.append("\t\treturn;\n");
            eventFuncs.append("\tfor(auto node:*" + maxparameters[0].split(" ")[1] + "_map){\n");
            eventFuncs.append("\tfor(auto monitor:*(node.second)){\n");
            eventFuncs.append("\t\ttemp[3]+="+String.valueOf(finalState)+"-"+"(monitor->RVC_state>0?monitor->RVC_state:0);\n");/// todo finalStae-RVC_state
            //eventFuncs.append("\t\tstd::cout<<temp[currentIndex]<<\" \";\n");
            eventFuncs.append("\t\t}}\n");
//        eventFuncs.append("\twrite(AFL_SERVER,temp,16);\n");
//        eventFuncs.append("\tclose(AFL_SERVER);\n");
//            eventFuncs.append(
//                    "    int shmid;\n" +
//                            "    key_t key;\n" +
//                            "    cdInfo *shmaddr;\n" +
//                            "    key = ftok(\".\", 'V');\n" +
//                            "    shmid = shmget(key, sizeof(cdInfo)*1024+sizeof(int)*5, 0666);\n" +
//                            "    if (shmid == -1) {\n" +
//                            "        return;\n" +
//                            "    }\n" +
//                            "     shmaddr =(cdInfo *)(&((int *)shmat(shmid, NULL, 0))[5]);\n" +
//                            "    if (shmaddr == (cdInfo *)-1) {\n" +
//                            "        perror(\"shmat\");\n" +
//                            "        exit(1);\n" +
//                            "    }\n" +
//                            "\n" +
//                            "    memcpy(shmaddr,infos , sizeof(cdInfo)*1024);\n" +
//                            "    int * intshmaddr = (int *)shmat(shmid, NULL, 0);\n" +
//                            "    memcpy(intshmaddr,temp , sizeof(int)*5);\n" +
//                            "    if (shmdt(shmaddr) == -1) {\n" +
//                            "        perror(\"shmdt\");\n" +
//                            "        exit(1);\n" +
//                            "    }");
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

        StringBuilder headerSyncDecls = new StringBuilder();//.h
        if (isSync) {
            headerSyncDecls.append("void\n__RVC_mutex_lock();\n");
            headerSyncDecls.append("void\n__RVC_mutex_unlock();\n");
        }
        StringBuilder sourceSyncFuncs = new StringBuilder();//.h
        if (isSync) {
            sourceSyncFuncs.append("void __RVC_mutex_lock()\n{rv_mutex.lock();}\n");
            sourceSyncFuncs.append("void __RVC_mutex_unlock()\n{rv_mutex.unlock();}\n");
            StringBuilder rv_mutex = new StringBuilder();
            rv_mutex.append("#include<pthread.h>\n");
            rv_mutex.append("std::unordered_map<void*,unsigned long int > mtxTabel;\n");
            rv_mutex.append("std::mutex holdmtxMtx;\n");
            rv_mutex.append("#ifdef __cplusplus\n");
            rv_mutex.append("__RVC_mutex::__RVC_mutex(void* mtxIn):rvc_mtx(mtxIn){\n");
            rv_mutex.append("__RVC_update(mtxIn,1);\n}\n");
            rv_mutex.append("__RVC_mutex::~__RVC_mutex(){\n");
            rv_mutex.append("__RVC_update(rvc_mtx,0);\n}\n");
            rv_mutex.append("#endif\n");
            rv_mutex.append("void __RVC_update(void* mtx,int lock)\n");
            rv_mutex.append("{\n");
            rv_mutex.append("std::lock_guard<std::mutex> lk(holdmtxMtx);\n");
            rv_mutex.append("if(lock)\n");
            rv_mutex.append("\t\tmtxTabel[mtx]=static_cast<unsigned long int>(pthread_self());\n");
            rv_mutex.append("else\n");
            rv_mutex.append("\t\t mtxTabel[mtx]=0;\n");
            //rv_mutex.append("std::cout<<mtx<<\"::\"<<mtxTabel[mtx]<<std::endl;\n");
            rv_mutex.append("}\n");
            rv_mutex.append("void __RVC_update_UniqueLock(std::unique_lock<std::mutex>* mtx,int lock)\n");
            rv_mutex.append("{\n");
            rv_mutex.append("__RVC_update(mtx->mutex(),lock);\n");
            rv_mutex.append("}\n");
            rv_mutex.append("bool __RVC_holdLock(void* mtx)\n");
            rv_mutex.append("{\n");
            rv_mutex.append("std::lock_guard<std::mutex> lk(holdmtxMtx);\n");
            rv_mutex.append("return mtx==NULL?false:mtxTabel[mtx]==static_cast<unsigned long int>(pthread_self());\n}\n");

            result.setProperty("mtx Sync", rv_mutex.toString());

        }

        result.setProperty("header Sync", headerSyncDecls.toString());
        result.setProperty("source Sync", sourceSyncFuncs.toString());
        result.setProperty("header declarations", headerDecs.toString());
        result.setProperty("event functions", eventFuncs.toString());
        result.setProperty("monitoring body", monitoringbodyString);

        result.setProperty("categories", catString);
        return result;
    }

    static private void addStateDeclaration(Properties p,StringBuilder stateDecl) {
        stateDecl.append("static int __RVC_state = 0;\n");
        p.setProperty("state declaration", stateDecl.toString());
    }

    private void addParametricStateDeclaration(Properties p,
                                               HashSet<String> cats, String lp, boolean isSync,boolean isAfl) {
        String specName = (String) p.getProperty("specName");
        String rvcPrefix = (String) p.getProperty("rvcPrefix");

        //monitor
        String ret = "";
        if(isAfl)
            ret+="#include<signal.h>\n";
        ret+="//#include<stdbool.h>\n";
        ret+="#define AFL_SERVER 19\n";
        ret += "typedef struct monitor{\n\tint RVC_state=0;\n\tstd::vector<std::pair<std::string,char*>> Trace;\n\tbool isComplete=false;" +
                "\n";
        for (String cat : cats) {
            ret += "\tint RVC_" + specName + cat + "=0;\n";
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

        ret += "} __RV_monitor;\n" + "\n";
        //ret+="std::ofstream out(\"report.txt\",std::ios::app);\n";
        if (this.cSpec.getDeclarations().length() > 0)
            ret += this.cSpec.getDeclarations();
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


        for (int i = 0; i < par.length; i++) {
            String[] par2 = par[i].split(" ");
            if (i == 0)
                ret += "\tif(" + par2[1] + "!=NULL)\n\t{\n\t\t";
            else
                ret += "\telse if(" + par2[1] + "!=NULL)\n\t{\n\t\t";
            if(par.length==1) {
                ret += "\tif(" + par2[1] + "==lastKey" + ")\n";
                ret += "\t\t return;\n";
            }
            ret+="\tresults->clear();\n";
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
        if(par.length==1) {
            ret+="\tif(!results->empty())";
            ret += "\t\tlastKey=" + par2_temp[1] + ";\n";
        }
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
            ret += "\t\t\tpM->RVC_" + specName + cat + "=monitor->RVC_" + specName + cat + ";\n";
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
       // if(par.length<=1) {
            for (int i = 0; i < par.length; i++) {
                String[] par2 = par[i].split(" ");
                ret += "\tif(monitor->" + par2[1] + "!=NULL)\n";
                ret += "\t\tstd::cout<<\"" + par2[1] + " address:\"<<monitor->" + par2[1] + "<<std::endl;\n";
            }
     //   }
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
        for (int i = 0; i < par.length; i++) {
            String[] par2 = par[i].split(" ");
            ret += "\tpM->" + par2[1] + "=" + par2[1] + ";\n";
        }
        for (String cat : cats) {
            ret += "\tpM->RVC_" + specName + cat + "=0;\n";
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

        p.setProperty("state declaration", ret);
    }

    @Override
    public LogicPluginShellResult process(LogicRepositoryType logicOutputXML,
                                          String events, boolean isSync,boolean isAfl) throws RVMException, IOException {
        if (logicOutputXML.getProperty().getLogic().toLowerCase()
                .compareTo(monitorType.toLowerCase()) != 0)
            throw new RVMException(
                    "Wrong type of monitor is given to FSM Monitor.");
        allEvents = getEvents(events);
        LogicPluginShellResult logicShellResult = new LogicPluginShellResult();
        logicShellResult.startEvents = getEvents(logicOutputXML
                .getCreationEvents());
        // logicShellResult.startEvents = allEvents;
        logicShellResult.properties = getMonitorCode(logicOutputXML, isSync,isAfl);
        logicShellResult.properties = addEnableSets(
                logicShellResult.properties, logicOutputXML);

        return logicShellResult;
    }
}
