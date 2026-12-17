import java.io.File;
import java.io.PrintWriter;
import java.io.StringWriter;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import javax.tools.JavaCompiler;
import javax.tools.JavaFileObject;
import javax.tools.StandardJavaFileManager;
import javax.tools.ToolProvider;

/**
 * Test helper run on the real JDK: compiles many independent Java programs in
 * one JVM, each into its own output directory, so the differential runner
 * does not pay javac's startup cost per program.
 *
 * Usage: BatchCompile <out-root> <file.java>...
 * Writes <out-root>/<stem>/ for each file and prints "FAIL <file>" followed by
 * the diagnostics for each file that does not compile.
 */
public class BatchCompile {
    public static void main(String[] args) throws Exception {
        JavaCompiler javac = ToolProvider.getSystemJavaCompiler();
        File root = new File(args[0]);
        int failures = 0;
        try (StandardJavaFileManager fm = javac.getStandardFileManager(null, null, StandardCharsets.UTF_8)) {
            for (int i = 1; i < args.length; i++) {
                File src = new File(args[i]);
                String stem = src.getName().replaceFirst("\\.java$", "");
                File out = new File(root, stem);
                out.mkdirs();
                List<String> options = new ArrayList<>();
                options.add("--release");
                options.add("21");
                options.add("-XDstringConcat=inline");
                options.add("-nowarn");
                options.add("-d");
                options.add(out.getPath());
                Iterable<? extends JavaFileObject> units = fm.getJavaFileObjects(src);
                StringWriter diag = new StringWriter();
                boolean ok = javac.getTask(new PrintWriter(diag), fm, null, options, null, units).call();
                if (!ok) {
                    failures++;
                    System.out.println("FAIL " + src.getPath());
                    System.out.println(diag);
                }
            }
        }
        System.exit(failures == 0 ? 0 : 1);
    }
}
