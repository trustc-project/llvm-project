// Copyright (c) 2002-2014 JavaMOP Team. All Rights Reserved.
package javamop.parser;

import java.io.File;
import java.util.ArrayList;
import java.util.List;

import javamop.parser.ast.MOPSpecFile;
import javamop.parser.astex.MOPSpecFileExt;
import javamop.parser.astex.mopspec.EventDefinitionExt;
import javamop.parser.astex.mopspec.HandlerExt;
import javamop.parser.astex.mopspec.JavaMOPSpecExt;
import javamop.parser.astex.mopspec.PropertyAndHandlersExt;
import javamop.util.MOPException;
import javamop.util.Tool;

/**
 * Class for retrieving specifications from files.
 */
public final class SpecExtractor {

    /**
     * Produce a MOP Specification File object from text input.
     *
     * @param file The specification file.
     * @return The specifications parsed into an object.
     * @throws MOPException If something goes wrong reading or parsing the specification.
     */
    static public MOPSpecFile parse(final File file) throws MOPException {
        String input = "";
        try {
            if (Tool.isSpecFile(file.getName())) {
                input = Tool.convertFileToString(file.getAbsolutePath());
            }
            //System.out.println(input);
                   final MOPSpecFileExt mopSpecFileExt = JavaParserAdapter.parse(input);//parse
/*                    for (JavaMOPSpecExt spec : mopSpecFileExt.getSpecs()) {
                        for(PropertyAndHandlersExt sp : spec.getPropertiesAndHandlers()){
                            System.out.println(sp.getProperty().toString());
                            List<HandlerExt> hes=sp.getHandlerList();
                            for(HandlerExt he:hes){
                                System.out.println(he.getText());
                            }
                        }

                    }*/
            //System.out.println(mopSpecFileExt.getImports().toString());
            return JavaMOPExtender.translateMopSpecFile(mopSpecFileExt);
        } catch (final Exception e) {
            e.printStackTrace();
            throw new MOPException("Error when parsing a specification file:\n" + e.getMessage());
        }
    }

    static public String parse2(final File file) throws MOPException {
        String input = "";
        try {
            if (Tool.isSpecFile(file.getName())) {
                input = Tool.convertFileToString(file.getAbsolutePath());
            }
           return JavaParserAdapter.parse2(input);
        } catch (final Exception e) {
            e.printStackTrace();
            throw new MOPException("Error when parsing a specification file:\n" + e.getMessage());
        }
    }

}
