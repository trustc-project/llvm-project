package com.runtimeverification.rvmonitor.logicrepository.plugins.pattern;

import java.io.ByteArrayOutputStream;
import java.util.ArrayList;
import java.util.LinkedHashSet;

import com.runtimeverification.rvmonitor.logicrepository.LogicException;
import com.runtimeverification.rvmonitor.logicrepository.LogicRepositoryData;
import com.runtimeverification.rvmonitor.logicrepository.parser.logicrepositorysyntax.LogicRepositoryType;
import com.runtimeverification.rvmonitor.logicrepository.plugins.LogicPlugin;

/**
 * Pattern logic plugin for predictive monitoring of concurrent programs.
 * Parses Pattern specifications of the form "e1 e2 ... ek" representing
 * the pattern language Σ* e1 Σ* e2 Σ* ... Σ* ek Σ*.
 * Computes enable sets and creation events for the PATTERNTRACK algorithm.
 */
public class PatternPlugin extends LogicPlugin {

    public LogicRepositoryType process(LogicRepositoryType logicInputXML) throws LogicException {
        String logic = logicInputXML.getProperty().getLogic();
        logic = logic.toUpperCase();

        if (!logic.equals("PATTERN")) {
            throw new LogicException("incorrect logic type: " + logic);
        }

        // Parse events from the specification
        ArrayList<String> events = new ArrayList<String>();
        for (String event : (logicInputXML.getEvents().trim()).split("\\s+")) {
            if (event.trim().length() > 0)
                events.add(event.trim());
        }

        // Parse categories
        ArrayList<String> categories = new ArrayList<String>();
        for (String category : (logicInputXML.getCategories().trim()).split("\\s+")) {
            if (category.trim().length() > 0)
                categories.add(category.trim());
        }

        // Parse the pattern formula: "e1 e2 ... ek"
        String formula = logicInputXML.getProperty().getFormula().trim();
        ArrayList<String> patternEvents = PatternParser.parse(formula);

        // Verify all pattern events are defined
        LinkedHashSet<String> definedEvents = new LinkedHashSet<String>(events);

        // Built-in events always available without declaration
        String[] builtinEvents = {"lock", "unlock", "read", "write",
                                  "signal", "wait", "thread_create", "thread_join"};
        for (String b : builtinEvents) definedEvents.add(b);

        for (String pe : patternEvents) {
            if (!definedEvents.contains(pe)) {
                throw new LogicException("Pattern event '" + pe + "' is not defined in the event list.");
            }
        }

        // Compute enable sets
        PatternEnables enables = new PatternEnables(patternEvents, events, categories);

        // Compute creation events (first event in the pattern)
        String creationEvents = enables.creationEvents();

        // Build output
        LogicRepositoryType logicOutputXML = logicInputXML;
        logicOutputXML.getMessage().add("done");

        // Keep the formula as-is (the ordered event list)
        logicOutputXML.getProperty().setFormula(formula);
        logicOutputXML.setCreationEvents(creationEvents);
        logicOutputXML.setEnableSets(enables.toString());

        return logicOutputXML;
    }

    static protected PatternPlugin plugin = new PatternPlugin();

    public static void main(String[] args) {
        try {
            LogicRepositoryData logicInputData = new LogicRepositoryData(System.in);
            if (plugin == null) {
                throw new LogicException("Each plugin should initiate plugin field.");
            }
            LogicRepositoryType logicOutputXML = plugin.process(logicInputData.getXML());
            if (logicOutputXML == null) {
                throw new LogicException("no output from the plugin.");
            }
            ByteArrayOutputStream logicOutput = new LogicRepositoryData(logicOutputXML).getOutputStream();
            System.out.println(logicOutput);
        } catch (LogicException e) {
            System.out.println(e);
        }
    }
}
