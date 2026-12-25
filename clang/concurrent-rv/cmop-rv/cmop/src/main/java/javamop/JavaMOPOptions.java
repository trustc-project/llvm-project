// Copyright (c) 2002-2014 JavaMOP Team. All Rights Reserved.
package javamop;

import com.beust.jcommander.IStringConverter;
import com.beust.jcommander.Parameter;

import java.io.File;
import java.util.ArrayList;
import java.util.List;

/**
 * Command-line options available for controlling JavaMOP, and through it RV-Monitor.
 */
public class JavaMOPOptions {
    // Any stand-alone command line argument which is not required for a '-x' option 
    // Examples: in `javamop a.mop`, files = [a.mop]
    //           in ` javamop -n test rvm a.mop, files = [rvm, a.mop]
    @Parameter(description = "Files")
    public List<String> files = new ArrayList<String>();

    @Parameter(names="-d",description = "Directory in which to store the output.",
            converter = FileConverter.class)
    public File outputDir;

    @Parameter(names="-debug",description = "Print verbose error messages.")
    public boolean debug = false;

    public boolean statistics = false;

    @Parameter(names={"-v","-verbose"}, description = "Enable verbose output.")
    public boolean verbose = false;

    public boolean statistics2 = false;

    public String aspectname;

    public boolean dacapo = false;

    public boolean noadvicebody = false;

    public boolean merge = false;

    public boolean inline = false;

    public File baseAspect;

    @Parameter(names={"-h","-help"}, description = "Show this help message.", help = true)
    private boolean help = false;

    public static class FileConverter implements IStringConverter<File> {
        @Override
        public File convert(String value) {
            return new File(value);
        }
    }
}
