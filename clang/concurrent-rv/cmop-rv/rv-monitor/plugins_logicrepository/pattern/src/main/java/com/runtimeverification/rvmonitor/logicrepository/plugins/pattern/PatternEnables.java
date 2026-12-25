package com.runtimeverification.rvmonitor.logicrepository.plugins.pattern;

import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.TreeMap;

/**
 * Computes enable sets for Pattern language specifications.
 *
 * For a pattern "e1 e2 ... ek" (representing Σ* e1 Σ* e2 Σ* ... Σ* ek Σ*):
 * - State 0 (nothing matched): only e1 is enabled
 * - State i (matched e1..ei): only e_{i+1} is enabled
 * - State k (fully matched): no events enabled (violation detected)
 *
 * Creation events = {e1} (monitor created when first pattern event occurs)
 */
public class PatternEnables {

    private ArrayList<String> patternEvents;  // ordered events in the pattern
    private ArrayList<String> allEvents;      // all defined events
    private ArrayList<String> categories;     // handler categories (e.g., "violation")

    public PatternEnables(ArrayList<String> patternEvents, ArrayList<String> allEvents,
                          ArrayList<String> categories) {
        this.patternEvents = patternEvents;
        this.allEvents = allEvents;
        this.categories = categories;
    }

    /**
     * Return the creation events as a space-separated string.
     * For Pattern language, the creation event is the first event in the pattern.
     */
    public String creationEvents() {
        if (patternEvents.isEmpty()) return "";
        return patternEvents.get(0);
    }

    /**
     * Generate enable sets string in the format expected by the code generation shell.
     * Format per category:
     *   category_name Enables
     *   {event: {enable_set}, ...}
     *
     * For Pattern language with states 0..k:
     *   State 0: enables = {e1}
     *   State 1: enables = {e2}
     *   ...
     *   State k-1: enables = {ek}
     *   State k: enables = {} (violation)
     */
    @Override
    public String toString() {
        StringBuilder sb = new StringBuilder();
        int patternLen = patternEvents.size();

        for (String category : categories) {
            sb.append(category).append(" Enables\n");

            // For each state i (0..patternLen), compute enable set
            for (int state = 0; state <= patternLen; state++) {
                LinkedHashSet<String> enableSet = new LinkedHashSet<String>();

                if (state < patternLen) {
                    // At state i, only event e_{i+1} is enabled
                    enableSet.add(patternEvents.get(state));
                }
                // At state patternLen (fully matched), enable set is empty

                // Format: state : {enabled_events}
                sb.append(state).append(" : {");
                boolean first = true;
                for (String e : enableSet) {
                    if (!first) sb.append(", ");
                    sb.append(e);
                    first = false;
                }
                sb.append("}\n");
            }
            sb.append("\n");
        }

        return sb.toString();
    }
}
