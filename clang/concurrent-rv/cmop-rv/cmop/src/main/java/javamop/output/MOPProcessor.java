// Copyright (c) 2002-2014 JavaMOP Team. All Rights Reserved.
/**
 * @author Feng Chen, Dongyun Jin
 * The class handling the mop specification tree
 */

package javamop.output;

import java.io.IOException;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

import javamop.parser.ast.IncludeDeclaration;
import javamop.parser.ast.MOPSpecFile;
import javamop.parser.ast.UsingDeclaration;
import javamop.parser.ast.body.BodyDeclaration;
import javamop.parser.ast.mopspec.EventDefinition;
import javamop.parser.ast.mopspec.Formula;
import javamop.parser.ast.mopspec.JavaMOPSpec;
import javamop.parser.ast.mopspec.MOPParameter;
import javamop.parser.ast.mopspec.MOPParameters;
import javamop.parser.ast.mopspec.PropertyAndHandlers;
import javamop.parser.ast.visitor.CollectUserVarVisitor;
import javamop.util.MOPException;
import javamop.util.MOPNameSpace;
import javamop.util.Tool;

/**
 * A class for taking in specification file objects and producing the JavaMOP additions to
 * RV-Monitor code.
 */
public class MOPProcessor {
    public static boolean verbose = false;

    private final String name;

    /** Built-in events available without declaration in pattern formulas. */
    private static final Set<String> BUILTIN_EVENTS = new HashSet<String>(Arrays.asList(
            "lock", "unlock", "read", "write",
            "signal", "wait", "thread_create", "thread_join"));

    /**
     * Extract built-in event names referenced in the pattern formula
     * that are not already in the declared event list.
     */
    private Set<String> getMissingBuiltinEvents(JavaMOPSpec mopSpec) {
        Set<String> declared = new HashSet<String>();
        for (EventDefinition e : mopSpec.getEvents()) {
            declared.add(e.getId());
        }

        Set<String> missing = new HashSet<String>();
        for (PropertyAndHandlers prop : mopSpec.getPropertiesAndHandlers()) {
            if (prop.getProperty() instanceof Formula) {
                String formula = ((Formula) prop.getProperty()).getFormula();
                if (formula != null) {
                    for (String token : formula.trim().split("\\s+")) {
                        token = token.trim();
                        if (BUILTIN_EVENTS.contains(token) && !declared.contains(token)) {
                            missing.add(token);
                        }
                    }
                }
            }
        }
        return missing;
    }

    /**
     * Construct a MOPProcessor.
     * @param name The name of the processor.
     */
    public MOPProcessor(String name) {
        this.name = name;
    }

    /**
     * Register user variables into the MOPNameSpace so that generated code does not clash with
     * them.
     * @param mopSpec The specification to extract variables from.
     * @throws javamop.util.MOPException If something goes wrong reading or registering the variables.
     */
    private void registerUserVar(JavaMOPSpec mopSpec) throws MOPException {
        for (EventDefinition event : mopSpec.getEvents()) {
            MOPNameSpace.addUserVariable(event.getId());
            for(MOPParameter param : event.getMOPParameters()){
                MOPNameSpace.addUserVariable(param.getName());
            }
        }
        for (MOPParameter param : mopSpec.getParameters()) {
            MOPNameSpace.addUserVariable(param.getName());
        }
        MOPNameSpace.addUserVariable(mopSpec.getName());
        /*for (BodyDeclaration bd : mopSpec.getDeclarations()) {
            List<String> vars = bd.accept(new CollectUserVarVisitor(), null);
            
            if (vars != null)
                MOPNameSpace.addUserVariables(vars);
        }*/
    }
    
    /**
     * Convert a MOPSpecFile into .rvm file and remove all the aspectJ related parts
     * @param mopSpecFile The parameter to convert.
     * @return The generated .rvm file string
     * @throws MOPException If there is a logic error in conversion.
     */
    public String generateRVFile(MOPSpecFile mopSpecFile) throws MOPException {

        String rvresult = "";
        if (mopSpecFile.getPakage() != null) {
            rvresult += mopSpecFile.getPakage().toString();
        }

        if (mopSpecFile.getImports() != null) {
            for (IncludeDeclaration id : mopSpecFile.getImports()) {
                rvresult += id.toString();

            }
        }

        if (mopSpecFile.getUses() != null) {
            for (UsingDeclaration use : mopSpecFile.getUses()) {
                rvresult += use.toString();

            }
        }
        for(JavaMOPSpec mopSpec : mopSpecFile.getSpecs()){
            String curSpecStr = mopSpec.toRVString();
//             System.out.println(mopSpec.getPropertiesAndHandlers().toString());
//              System.out.println(mopSpec.toString());
//              System.out.println("curSpecStr:"+curSpecStr);
            if (mopSpec.getRawLogic() != null) {
                int index = curSpecStr.lastIndexOf("}");
                curSpecStr = curSpecStr.substring(0, index);
                curSpecStr += "\nraw: \n" + mopSpec.getRawLogic().trim() + "\n}\n";
                System.out.println("not in if!!!");
            }
            rvresult += curSpecStr;
        }
//         System.out.println(rvresult);
        rvresult = Tool.changeIndentation(rvresult, "", "\t");

        return rvresult;
    }

    public String generateRVFile2(MOPSpecFile mopSpecFile,String Decl) throws MOPException {

        String rvresult = "";
        if (mopSpecFile.getPakage() != null) {
            rvresult += mopSpecFile.getPakage().toString();
        }

        if (mopSpecFile.getImports() != null) {
            for (IncludeDeclaration id : mopSpecFile.getImports()) {
                rvresult += id.toString();

            }
        }

        if (mopSpecFile.getUses() != null) {
            for (UsingDeclaration use : mopSpecFile.getUses()) {
                rvresult += use.toString();

            }
        }
        for(JavaMOPSpec mopSpec : mopSpecFile.getSpecs()){
            String curSpecStr = mopSpec.toRVString();
//             System.out.println(mopSpec.getPropertiesAndHandlers().toString());
//              System.out.println(mopSpec.toString());
//              System.out.println("curSpecStr:"+curSpecStr);
            if (mopSpec.getRawLogic() != null) {
                int index = curSpecStr.lastIndexOf("}");
                curSpecStr = curSpecStr.substring(0, index);
                curSpecStr += "\nraw: \n" + mopSpec.getRawLogic().trim() + "\n}\n";
                 System.out.println("not in if!!!");
            }

            // Add built-in events referenced in pattern formula but not declared
            Set<String> missing = getMissingBuiltinEvents(mopSpec);
            if (!missing.isEmpty()) {
                int insertPos = curSpecStr.indexOf('{');
                if (insertPos >= 0) {
                    insertPos++; // after the opening brace
                    StringBuilder builtinStr = new StringBuilder();
                    for (String evt : missing) {
                        builtinStr.append("\tevent ").append(evt).append("(void* key){}\n");
                    }
                    curSpecStr = curSpecStr.substring(0, insertPos) + "\n" + builtinStr.toString() + curSpecStr.substring(insertPos);
                }
            }

            rvresult += curSpecStr;
        }
        if(!Decl.isEmpty()){
            int index = rvresult.indexOf('{');
            rvresult = rvresult.substring(0, index + 1) + "\n" + Decl + rvresult.substring(index + 1);
        }
//         System.out.println(rvresult);
        rvresult = Tool.changeIndentation(rvresult, "", "\t");

        return rvresult;
    }
    
    /**
     * Convert a MOPSpecFile into aspectJ file.
     * @param mopSpecFile The parameter to convert.
     * @return The generated aspectJ file.
     * @throws MOPException If there is a logic error in conversion.
     */
    public String generateAJFile(MOPSpecFile mopSpecFile) throws MOPException, IOException {
        String result = "";
        
        // register all user variables to MOPNameSpace to avoid conflicts
        for(JavaMOPSpec mopSpec : mopSpecFile.getSpecs())
            registerUserVar(mopSpec);
        
        // Error Checker
        for(JavaMOPSpec mopSpec : mopSpecFile.getSpecs()){
            MOPErrorChecker.verify(mopSpec);
        }
        
        // Generate output code

        result = (new AspectCCode(name, mopSpecFile)).toString();

        // Do indentation
        result = Tool.changeIndentation(result, "", "\t");
        
        return result;
    }
}
