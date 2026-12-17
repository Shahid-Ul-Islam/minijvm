package java.io;

/** Writes text to a file descriptor as UTF-8. Only stdout (1) and stderr (2) are used. */
public class PrintStream {
    private final int fd;

    public PrintStream(int fd) {
        this.fd = fd;
    }

    private static native void write(int fd, String s);

    public native void flush();

    public void print(String s) { write(fd, s == null ? "null" : s); }
    public void print(Object obj) { write(fd, String.valueOf(obj)); }
    public void print(int i) { write(fd, String.valueOf(i)); }
    public void print(long l) { write(fd, String.valueOf(l)); }
    public void print(char c) { write(fd, String.valueOf(c)); }
    public void print(boolean b) { write(fd, String.valueOf(b)); }
    public void print(char[] s) { write(fd, new String(s)); }

    public void println() { write(fd, "\n"); }
    public void println(String s) { print(s); println(); }
    public void println(Object obj) { print(String.valueOf(obj)); println(); }
    public void println(int i) { print(i); println(); }
    public void println(long l) { print(l); println(); }
    public void println(char c) { print(c); println(); }
    public void println(boolean b) { print(b); println(); }
    public void println(char[] s) { print(s); println(); }
}
