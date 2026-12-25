// Copyright (c) 2002-2014 JavaMOP Team. All Rights Reserved.
package javamop.output;

import java.util.ArrayList;

import javamop.parser.ast.IncludeDeclaration;
import javamop.parser.ast.MOPSpecFile;
import javamop.parser.ast.expr.NameExpr;

/**
 * A list of import declarations.
 */
public class Includes {
    //private final ArrayList<String> imports;
    //private final String[] required = {"java.util.concurrent.*", "java.util.concurrent.locks.*",
     //       "java.util.*", "javamoprt.*", "java.lang.ref.*", "org.aspectj.lang.*" };
    private final ArrayList<IncludeDeclaration> includes;
    /**
     * Extract the imports from a specification file.
     * @param mopSpecFile The specification to pull the imports from.
     */
    public Includes(MOPSpecFile mopSpecFile) {
        includes = new ArrayList<IncludeDeclaration>();

        for (IncludeDeclaration imp : mopSpecFile.getImports()) {
            if(!includes.contains(imp))
                includes.add(imp);
        }

    }

    /**
     * The imports as Java source code.
     * @return A string with Java import statements.
     */
    @Override
    public String toString() {
        String ret = "";

        for (IncludeDeclaration id : includes) {
            if(id.getType()==1){
                ret += "#include <" + id.getName() + ">\n";
            }else if(id.getType()==2){
                ret += "#include \"" + id.getName() + "\"\n";
            }
        }
        return ret;
    }

}
