package java.lang;

/** Integer and long arithmetic helpers. Floating point is not supported in v1. */
public final class Math {
    private Math() {}

    public static int abs(int a) { return a < 0 ? -a : a; }
    public static long abs(long a) { return a < 0 ? -a : a; }
    public static int max(int a, int b) { return a >= b ? a : b; }
    public static long max(long a, long b) { return a >= b ? a : b; }
    public static int min(int a, int b) { return a <= b ? a : b; }
    public static long min(long a, long b) { return a <= b ? a : b; }

    public static int floorDiv(int x, int y) {
        int q = x / y;
        if ((x ^ y) < 0 && q * y != x) q--;
        return q;
    }

    public static long floorDiv(long x, long y) {
        long q = x / y;
        if ((x ^ y) < 0 && q * y != x) q--;
        return q;
    }

    public static long floorDiv(long x, int y) { return floorDiv(x, (long) y); }

    public static int floorMod(int x, int y) {
        int m = x % y;
        if ((m ^ y) < 0 && m != 0) m += y;
        return m;
    }

    public static long floorMod(long x, long y) {
        long m = x % y;
        if ((m ^ y) < 0 && m != 0) m += y;
        return m;
    }

    public static int floorMod(long x, int y) { return (int) floorMod(x, (long) y); }

    public static int addExact(int x, int y) {
        int r = x + y;
        if (((x ^ r) & (y ^ r)) < 0) overflow("integer overflow");
        return r;
    }

    public static long addExact(long x, long y) {
        long r = x + y;
        if (((x ^ r) & (y ^ r)) < 0) overflow("long overflow");
        return r;
    }

    public static int subtractExact(int x, int y) {
        int r = x - y;
        if (((x ^ y) & (x ^ r)) < 0) overflow("integer overflow");
        return r;
    }

    public static long subtractExact(long x, long y) {
        long r = x - y;
        if (((x ^ y) & (x ^ r)) < 0) overflow("long overflow");
        return r;
    }

    public static int multiplyExact(int x, int y) {
        long r = (long) x * (long) y;
        if ((int) r != r) overflow("integer overflow");
        return (int) r;
    }

    public static long multiplyExact(long x, long y) {
        long r = x * y;
        long ax = abs(x), ay = abs(y);
        if (((ax | ay) >>> 31 != 0)) {
            if (((y != 0) && (r / y != x)) || (x == Long.MIN_VALUE && y == -1)) overflow("long overflow");
        }
        return r;
    }

    public static int negateExact(int a) {
        if (a == Integer.MIN_VALUE) overflow("integer overflow");
        return -a;
    }

    public static long negateExact(long a) {
        if (a == Long.MIN_VALUE) overflow("long overflow");
        return -a;
    }

    public static int incrementExact(int a) {
        if (a == Integer.MAX_VALUE) overflow("integer overflow");
        return a + 1;
    }

    public static int decrementExact(int a) {
        if (a == Integer.MIN_VALUE) overflow("integer overflow");
        return a - 1;
    }

    public static int toIntExact(long value) {
        if ((int) value != value) overflow("integer overflow");
        return (int) value;
    }

    public static int absExact(int a) {
        if (a == Integer.MIN_VALUE) overflow("Overflow to represent absolute value of Integer.MIN_VALUE");
        return abs(a);
    }

    public static int clamp(long value, int min, int max) {
        return (int) min(max, max(value, min));
    }

    private static void overflow(String message) {
        System.raise("java/lang/ArithmeticException", message);
    }
}
