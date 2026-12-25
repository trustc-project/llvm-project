package com.runtimeverification.rvmonitor.logicrepository.plugins.pattern;

import java.util.ArrayList;
import java.util.regex.Pattern;

import com.runtimeverification.rvmonitor.logicrepository.LogicException;

/**
 * Parser for Pattern language formulas.
 * Parses "e1 e2 ... ek" into an ordered list of event names.
 * Each space-separated token represents an event in the pattern.
 * The pattern language is: Σ* e1 Σ* e2 Σ* ... Σ* ek Σ*
 */
public class PatternParser {

    /**
     * Parse a pattern formula string into an ordered list of event names.
     * @param formula The pattern formula, e.g., "unlock write use"
     * @return Ordered list of event names
     * @throws LogicException if the formula is invalid
     */
    public static ArrayList<String> parse(String formula) throws LogicException {
        if (formula == null || formula.trim().isEmpty()) {
            throw new LogicException("Pattern formula cannot be empty.");
        }

        ArrayList<String> patternEvents = new ArrayList<String>();
        String[] tokens = formula.trim().split("\\s+");

        for (String token : tokens) {
            if (token.length() == 0) continue;
            // Validate: event names should be alphanumeric + underscore
            if (!Pattern.matches("[a-zA-Z_][a-zA-Z0-9_]*", token)) {
                throw new LogicException("Invalid event name in pattern: '" + token +
                    "'. Event names must start with a letter or underscore.");
            }
            patternEvents.add(token);
        }

        if (patternEvents.isEmpty()) {
            throw new LogicException("Pattern formula must contain at least one event.");
        }

        return patternEvents;
    }
}
