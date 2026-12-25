package com.runtimeverification.rvmonitor.c.rvc;

import com.runtimeverification.rvmonitor.core.ast.Event;
import com.runtimeverification.rvmonitor.core.ast.MonitorFile;
import com.runtimeverification.rvmonitor.core.ast.PropertyHandler;
import com.runtimeverification.rvmonitor.core.ast.Specification;
import com.runtimeverification.rvmonitor.java.rvj.parser.main_parser.RVMonitorParser;

import java.util.HashMap;
import java.util.LinkedHashMap;

/**
 * Wrap the language-neutral specification in a way to easily make accessible
 * the data the C code generators need.
 */
public class RVParserAdapter implements CSpecification {

    private final MonitorFile file;
    private final Specification wrapped;

    /**
     * Wrap the given specification.
     * 
     *  wrapped
     *            The specification to wrap.
     */
    public RVParserAdapter(final MonitorFile file) {
        this.file = file;
        wrapped = file.getSpecifications().get(0);
        for (Event event : wrapped.getEvents()) {
            String params = event.getDefinition().trim();
            if (params.charAt(0) != '('
                    || params.charAt(params.length() - 1) != ')') {
                throw new RuntimeException(
                        "C event parameters must begin and end with ( and )");
            }
        }
    }

    @Override
    public String getIncludes() {
        return file.getPreamble();
    }

    @Override
    public String getSpecName() {
        return wrapped.getName();
    }

    @Override
    public HashMap<String, Event> getEvents() {
        LinkedHashMap<String, Event> events = new LinkedHashMap<String, Event>();
        for (Event event : wrapped.getEvents()) {
            events.put(event.getName(), event);
        }
        return events;
    }

    @Override
    public HashMap<String, String> getParameters() {
        HashMap<String, String> parameters = new HashMap<String, String>();
        for (Event event : wrapped.getEvents()) {
            parameters.put(event.getName(), event.getDefinition());
        }
        return parameters;
    }

    @Override
    public HashMap<String, String> getPParameters() {

        HashMap<String, String> parameters = new HashMap<String, String>();
        for (Event event : wrapped.getEvents()) {
            String params = event.getDefinition().trim();
            // Use a comma if there is at least one parameter.
            String separator = params.matches(".*[a-zA-Z]+.*") ? ", " : "";
            params = params.substring(0, params.length() - 1) + separator
                    + "char* loc)";
            parameters.put(event.getName(), params);
        }
        return parameters;
    }

    @Override
    public HashMap<String, String> getHandlers() {
        HashMap<String, String> handlers = new HashMap<String, String>();
        for (PropertyHandler handler : wrapped.getProperties().get(0)
                .getHandlers()) {
            handlers.put(handler.getState(), handler.getAction());
        }
        return handlers;
    }

    @Override
    public String getDeclarations() {
        return wrapped.getLanguageDeclarations();
    }

    @Override
    public String getFormalism() {
        return wrapped.getProperties().get(0).getName();
    }

    @Override
    public String getFormula() {
        return wrapped.getProperties().get(0).getSyntax();
    }

    public String getlParameter(){return wrapped.getLanguageParameters();}

    public String getFirstModifier(){
        if(file.getSpecifications().get(0).getLanguageModifiers().size()!=0)
            return file.getSpecifications().get(0).getLanguageModifiers().get(0);
        else
            return "empty";
    }
    public void convertParamter()
    {
        int lindex=0;
        int rindex=0;
        for(Specification spec: file.getSpecifications())
        {
            String str=spec.getLanguageParameters();
            if(str.length()==0)
                return;
            String[] params=str.split(", ");

            for(int j=0;j< params.length;j++) {
                String param=params[j];
                int blankIndex = param.indexOf(" ");
                if (param.charAt(blankIndex-1) != '&'&&param.charAt(blankIndex-1) != '*') {
                    String[] types = param.split(" ");
                    types[0]=types[0]+"& ";
                    params[j]=types[0].concat(types[1]);
                }
            }
            if(params.length==1)
                str=params[0];
            else{
                str="";
                for(int i=0;i< params.length-1;i++)
                    str+=(params[i]+", ");
                str+=params[params.length-1];
            }
            if(str!=spec.getLanguageParameters().trim())
                spec.setLanguageParameters(str);
        }
        String specParam=file.getSpecifications().get(0).getLanguageParameters().trim();
        for(Event event:wrapped.getEvents())
        {
            String str=event.getDefinition().trim();
            String[] params=str.split(", ");
            for(int j=0;j< params.length;j++) {
                String param=params[j];
                String id=param.split(" ")[1];
                if(id.charAt(id.length()-1)==')')
                    id=id.substring(0,id.length()-1);
                if(specParam.indexOf(id)==-1)
                    continue;
                int blankIndex = param.indexOf(" ");
                if (param.charAt(blankIndex-1) != '&'&&param.charAt(blankIndex-1) != '*') {
                    String[] types = param.split(" ");
                    types[0]=types[0]+"& ";
                    params[j]=types[0].concat(types[1]);
                }
            }
            if(params.length==1)
                str=params[0];
            else{
                str="";
                for(int i=0;i< params.length-1;i++)
                    str+=(params[i]+", ");
                str+=params[params.length-1];
            }
            if(str!=event.getDefinition().trim())
                event.setDefinition(str);
        }

    }
}
