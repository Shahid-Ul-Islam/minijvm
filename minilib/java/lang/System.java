package java.lang;

import java.io.PrintStream;

/** Standard streams, array copying, time and exit, all backed by VM natives. */
public final class System {
    private System() {}

    public static final PrintStream out = new PrintStream(1);
    public static final PrintStream err = new PrintStream(2);

    public static native void arraycopy(Object src, int srcPos, Object dest, int destPos, int length);

    public static native long currentTimeMillis();

    public static native long nanoTime();

    public static native void exit(int status);

    public static native int identityHashCode(Object x);

    public static String lineSeparator() {
        return "\n";
    }

    /**
     * Raises a Java exception of the given class (internal name) with a
     * message. v1 has no exception handling, so the VM reports it as uncaught
     * and exits with status 1, as java does. Never returns.
     */
    static native void raise(String className, String message);
}
